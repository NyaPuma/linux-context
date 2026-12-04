# Design — Phase 3.1: reliable window restore

- Date: 2026-11-27
- Status: accepted (the user delegated the decisions in this session)
- Related: ADR-0004, ADR-0005, `docs/capability-matrix.md`, `docs/SECURITY_AUDIT.md`

## Goal

Today a layout stores only `windowId` (`KWin::Window::internalId`), which is valid only for the live window instance. After closing and relaunching the app, restore cannot find the new window. The goal is to identify windows by stable attributes, wait for apps to start without blocking the UI, and fail clearly when a match is ambiguous or impossible.

## Goals

- Persistent identity based on documented KWin 6 attributes, never only `internalId`/PID.
- A deterministic matching engine, independent of KWin, with confidence levels.
- Handle multiple windows from the same app, dynamic titles, window roles, and reused processes.
- A limited wait for expected windows after launch, with progress and cancellation.
- Compatibility with old layouts and exports, through migration and explicit versions.
- Prepare for multi-monitor with stable output identity (`output.name` + `serialNumber`).

## Non-goals

- Visual layout editor (Phase 4).
- GNOME, Sway, or Hyprland backends.
- Claiming multi-monitor support without validation in a real two-screen session.
- Unrelated UI or other subsystem changes.

## Approaches

| Option | Advantage | Rejection / choice |
|---|---|---|
| Stable attributes + deterministic scoring | Works after restart; testable without a compositor; rejects ambiguity | **Chosen** |
| Custom UUID stored on the window | Perfect identity | The documented KWin API does not offer a persistent arbitrary window property |
| PID + executable | Simple | PID changes; a process can be reused; forbidden as the only key |
| `desktopFileName` + order | Very simple | Cannot tell multiple windows apart and breaks on dynamic titles |

## Architecture decisions

### 1. Identity model (`src/domain/window_identity.h`)

`WindowSelector`: `desktopFileName`, `resourceClass`, `resourceName`, `windowRole`, `normalizedTitle`, `normalWindow`, `transient`, `ordinal`, `outputName`, `outputSerial`, `legacyWindowId`, and `userRuleId` (reserved, no logic in this phase, for future user rules). `internalId`/PID stay only in `WindowInfo` as session identity/telemetry, never as the primary persisted key.

`MatchConfidence { None, Weak, Probable, High, Exact }`. Only `High`/`Exact` allow a window to be moved. `Weak`/`Probable` are reported as ambiguous and block the operation.

Author decision (builder-check Q3 — normalization): `normalizedTitle` = `QString::normalized(NormalizationForm_KC)` → `toCaseFolded()` → `trimmed()` → collapse whitespace runs into a single space. No text is removed: a dynamic title suffix can still lower confidence. We also store `titleKey`, the segment before `" — "` or `" - "` (when present), used only as a `Probable` signal for dynamic titles.

Author decision (builder-check Q5 — ordinal): at capture time, `ordinal` is the window's position inside the group with the same `desktopFileName` in `workspace.stackingOrder`. It is stored as a weak hint; after restart it never moves a window by itself. If several candidates have the same ordinal, or the ordinal is out of range, the result is `Ambiguous`.

### 2. Matching engine (`src/application/window_matcher.h/.cpp`)

Pure function: `match(const QList<WindowSelector>&, const QList<WindowInfo>&) -> QList<WindowMatch>`. Deterministic rules, in this order:

1. `legacyWindowId` equals `WindowInfo.id` → `Exact` (current session, keeps existing behavior).
2. `desktopFileName` + `windowRole` + `resourceClass`/`resourceName` are equal → `High`.
3. Same `desktopFileName` and same normalized title → `High` when the pair is unique.
4. Same `desktopFileName` and `windowRole`, with a stable ordinal inside the group → `Probable`.
5. Only normalized title is equal → `Weak`.

If more than one candidate reaches the same best score, the result is `Ambiguous` and none is moved. `transient`, `!normalWindow`, deleted, or special window types are excluded. After a successful match, `matchedWindowId` gets the current `WindowInfo.id` for the KWin operation.

Author decision (builder-check Q4 — scope): restore is **all-or-nothing**. If any selector is missing, `Weak`, `Probable`, or ambiguous at the end of the wait, no window is moved and the result lists the unresolved selectors explicitly. This satisfies "do not report partial success" and "never move an unrelated window".

### 3. Capture and protocol

The KWin 6 script now includes the documented fields in each `WindowInfo`: `desktopFileName`, `resourceClass`, `resourceName`, `windowRole`, `caption`, `normalWindow`, `transient`, `pid`, `output.name`, `output.serialNumber`. It uses only the documented API verified at `develop.kde.org/docs/plasma/kwin/api/`. The protocol moves to `org.linuxcontext.kwin.v2` (`kVersion = 2`); a different version is refused on both sides.

Lifecycle events: `workspace.windowAdded`/`windowRemoved` publish `PushState` with `{"kind":"windowAdded"|"windowRemoved","window":{...}}`. The agent forwards `PushState` to a state handler, **never** to request completion (this fixes the risk found in the Task 6 review).

Author decision (builder-check Q2 — multi-monitor): v2 adds `outputName` and `outputSerial` to `WindowTarget`. The script resolves the monitor by `serialNumber` or `name` when available, with a fallback to the legacy index; if the target does not exist, it returns `unavailable` with the missing name/serial and does not move the window. No multi-monitor support claim is made without a real two-screen session.

### 4. Startup tracking (`src/application/window_startup_tracker.h/.cpp`)

Async service: it receives expected selectors, uses `listWindows` plus `windowAdded` events, applies the matcher on every update, emits progress (`matched/total`), accepts `cancel()`, and finishes successfully only when all selectors have a `High`/`Exact` match. A central timeout (configurable by constructor, 20 s by default) produces `Failed` with the missing IDs/titles. It never blocks the GUI thread.

### 5. Persistence and versions

- SQLite migration 4: adds `identity_version INTEGER NOT NULL DEFAULT 0` to `window_layouts`, rewrites old JSON to include a `selector` with `legacyWindowId`, and marks `identity_version=1`. Transactional, with rollback.
- Export moves to `schemaVersion: 2` with a `selector` per window; import accepts 1 (migrating) and 2; future versions are rejected with a clear, actionable message. Nothing is silently dropped.

### 6. Multi-monitor

`WindowSelector` stores `outputName` and `outputSerial`. Restore prefers a match by name/serial; it uses the index only as a last fallback and reports explicitly when the target monitor does not exist. No multi-monitor support claim without a real two-screen session.

## Security

- No shell commands, root, remote service, or executed plugins.
- D-Bus protocol is validated in both directions; `PushState` is separate from results.
- Every imported JSON and every state received from the compositor is validated by size/type/characters.
- No window is moved when confidence is `None`/`Weak`/`Probable` or ambiguous.

## Verification

The 14 required acceptance cases (from the Phase 3.1 request) are:

1. Restore a window after the previous instance was closed.
2. Restore after the app was relaunched.
3. Restore several windows from the same app.
4. Handle dynamic titles.
5. Resolve deterministic matches.
6. Refuse ambiguous matches safely.
7. Report a missing app.
8. Report a missing window.
9. Handle late app startup.
10. Cancel restore while waiting for windows.
11. Handle a monitor that no longer exists.
12. Import old schema 1 exports.
13. Validate SQLite migration and rollback.
14. Keep existing behavior when the original instance still exists.

Plus real integration in a Plasma Wayland session with KWin 6, light/dark and 100%/150% screenshots, dev/release builds, clang-format/tidy/clazy, and metadata validators. Real results go into the final report; simulated success is not allowed.
