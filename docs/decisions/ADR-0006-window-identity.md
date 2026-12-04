# ADR-0006 — Persistent window identity and all-or-nothing restore

- Status: accepted
- Date: 2026-11-27
- Related: ADR-0004, ADR-0005,
  `docs/superpowers/specs/2026-11-27-persistent-window-restoration-design.md`,
  `docs/capability-matrix.md`, `docs/SECURITY_AUDIT.md`

## Context

Saved layouts stored only `windowId` (`KWin::Window::internalId`), which is valid only for the live instance of that window. After closing and relaunching the app, restore could not find the new window. PID and launch order are not stable identifiers either: the PID changes, can be reused, and order does not tell apart multiple windows from the same app.

We needed to identify windows using documented KWin 6 attributes, wait for startup without blocking the UI, and fail clearly instead of reporting partial success or moving an unrelated window. The user delegated the design decisions in this session; the choices below follow the accepted design.

## Decision

### 1. Stable attributes and deterministic scoring

`WindowSelector` (`src/domain/window_identity.h`) persists `desktopFileName`, `resourceClass`, `resourceName`, `windowRole`, `normalizedTitle`, `titleKey`, `normalWindow`, `transient`, `ordinal`, `outputName`, `outputSerial`, and `legacyWindowId`. `userRuleId` is reserved, with no logic in this phase, for future user rules. `internalId`/PID remain only in `WindowInfo` as session identity/telemetry, never as the primary persisted key.

Normalization: NFKC → `toCaseFolded()` → `trimmed()` → collapse whitespace to a single space, without removing text (a dynamic title suffix still lowers confidence). `titleKey` is the segment before `" — "` or `" - "`.

The pure engine `WindowMatcher::match()` (`src/application/window_matcher.cpp`) applies, in order:

1. `legacyWindowId` equal to the current ID → `Exact` (current-session behavior is preserved).
2. `desktopFileName` + `windowRole` + class → `High`.
3. `desktopFileName` + normalized title, unique pair → `High`.
4. `desktopFileName` + `windowRole` + stable ordinal in the group → `Probable`.
5. Normalized title equal, with no other signal → `Weak`.

`MatchConfidence` is `{None, Weak, Probable, High, Exact}`. Only `High` and `Exact` allow movement. The ordinal is a weak hint captured from `workspace.stackingOrder`: it never promotes by itself, and repeated or out-of-range ordinals produce ambiguity. A tie at the best level produces `Ambiguous`. Transient, non-normal, deleted, or special window types are excluded. After a match, `matchedWindowId` receives the current ID for the KWin operation.

### 2. All-or-nothing restore

If, at the end of the wait, any selector is missing, ambiguous, or only `Weak`/`Probable`, **no** window is moved and the result names the unresolved selectors. Progress (`matched/total`) is exposed in `activationService.layoutProgress`; the timeout is centralized (20 s by default, configurable), and cancellation is explicit. The async service `WindowStartupTracker` uses `listWindows` plus `windowAdded`/`windowRemoved` events, with guards against callbacks after destruction, and it never blocks the UI thread.

### 3. Protocol v2

The contract moves from `org.linuxcontext.kwin.v1` to `org.linuxcontext.kwin.v2` (`kVersion = 2`); different versions are rejected on both sides, with no silent downgrade. Each `WindowInfo` now includes `desktopFileName`, `resourceClass`, `resourceName`, `windowRole`, `caption`, `normalWindow`, `transient`, `pid`, `output.name`, and `output.serialNumber`, all size-limited. `workspace.windowAdded`/`windowRemoved` publish `PushState` with `{"kind":"windowAdded"|"windowRemoved","window":{...}}`; the agent forwards `PushState` to the state tracker, **never** to request completion — results and events are separate channels, so a forged event cannot complete a command.

### 4. Monitor by serial/name

`WindowTarget` carries `outputName` and `outputSerial`. The script resolves the screen by `serialNumber` or `name` when available, with a fallback to the legacy index; if the target does not exist, it returns `unavailable` with the missing name/serial and does not move the window. Indexes are the last resort because they change with topology.

### 5. Persistence and versions

- SQLite migration 4: `ALTER TABLE window_layouts ADD COLUMN identity_version INTEGER NOT NULL DEFAULT 0`, transactional rewrite of old JSON to include `selector` with `legacyWindowId`, and mark `identity_version = 1`. Any failure rolls back. That means a single corrupted layout aborts the migration for all of them: the choice was to fail instead of skipping the row and only partially recovering selectors. Per-row recovery would need a new decision; the current behavior is covered by `tst_schema_migrations.cpp::migration4RollsBackOnFailure`.
- Export uses `schemaVersion: 2` with a `selector` per window; import accepts 1 (with selector migration) and 2. Future versions are rejected with an actionable message. Nothing is silently discarded; unknown keys and wrong types are rejected.

## Alternatives considered

| Alternative | Reason for rejection |
|---|---|
| Our own UUID stored on the window | The documented KWin API does not offer an arbitrary persistent window property. |
| PID + executable as the key | PID changes and can be reused; not allowed as a single key. |
| `desktopFileName` + order | Does not tell apart multiple windows or dynamic titles. |
| Move windows with `Weak`/`Probable` confidence | Risk of moving an unrelated window; rejected. |
| Complete requests with `PushState` | An event is not a result; it would allow spoofing the result channel. |
| Screen index as the primary key | Topology changes; use serial/name first. |

## Consequences

- Capture, matcher, tracker, and serialization can be tested without a compositor; real integration is still limited to the validated KWin backend (ADR-0004/0005).
- Old layouts can still be restored through the direct legacy path when **all** selectors are only `legacyWindowId` (acceptance case 14).
- v2 is not backward compatible on the wire: the agent and script must be updated together. The script install is per user and does not require root.
- `userRuleId` is reserved: user rules and a visual layout editor (Phase 4) were **not** implemented in this decision.
- No multi-monitor support claim is made without a real two-screen session; the same applies to GTK/XWayland/transient windows.

## Verification

14 CTest targets passed in the `dev` (2.56 s) and `release` (4.46 s) presets on 2026-11-27, including `window-identity`, `window-matcher`, `window-startup-tracker`, `window-protocol`, `workspace-serializer`, and `schema-migrations`. Real Plasma Wayland session with KWin 6.8.3: v2 script installed at `$XDG_DATA_HOME/kwin/scripts/linux-context/`, `org.linuxcontext.Agent` registered, UI loaded with "Backend kwin-wayland ready", dark/light themes and 150% scale captured in `docs/screenshots/p3-*.png`. Limitations and full commands are in `docs/TESTING.md`.
