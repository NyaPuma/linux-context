# ADR-0007 — Single instance, global matching, and local hardening

- Status: accepted
- Date: 2026-11-27
- Related: ADR-0004, ADR-0006, `docs/SECURITY_AUDIT.md`, `docs/TESTING.md`,
  `docs/capability-matrix.md`, Phase 3.2 design
- RC update (2026-11-29): decisions and outcome for Phase 9 are in `docs/decisions/ADR-0012-release-candidate.md`; the text below records the original decision.

## Context

Phase 3.2 validated real behavior on Plasma Wayland and found four gaps: a second instance registered `org.linuxcontext.Agent` and showed "Backend unavailable"; the sequential matcher reported local ambiguity even when a single global assignment existed; the D-Bus agent accepted payloads and callers without checks; and local files depended on the `umask`. This ADR records the decisions made and, most importantly, what was and was not verified.

## Decision

### 1. Single instance with `Raise()`

1. Register `org.linuxcontext.App`, object `/linuxcontext/app`, interface `org.linuxcontext.App1`, with the `Raise()` method, before any backend initialization.
2. If the name is already taken, the new instance calls `Raise()` with a short timeout and exits with code 0. It does not register `org.linuxcontext.Agent`, does not show "Backend unavailable", and does not interfere with the first instance. Without a session bus, the guard cannot enforce exclusivity and startup continues.
3. `Raise()` emits `raiseRequested`; QML connects that signal to `root.show()`, `root.raise()`, and `root.requestActivate()` (presentation only, no business rules in QML).
4. **Acceptance limit:** the guaranteed effect is the signal and the window being shown/raised. KWin may refuse the focus transfer because of focus-stealing prevention on Wayland; changing the active window is **not** a promise of this decision. The unit test confirms the signal is emitted; the real session confirmed the handler, but not the focus change.
5. Ownership of the agent and script belongs to the first instance. When the process exits, D-Bus releases the name. On a clean shutdown (`aboutToQuit`), the app unregisters the object/service and unloads **only** the script it loaded itself, using the full path returned by `loadScript`/`isScriptLoaded` as `pluginName` in `org.kde.kwin.Scripting.unloadScript`. The short name `linux-context` does not identify the script to the compositor. Third-party scripts are not touched. A `SIGTERM`/crash does not run that path.
6. `Raise()` has **no** UID check: unlike the agent, it only asks to `show`/`raise` the app's own window, without exposing data, completing requests, or running commands. The session bus is per UID and the remaining effect is only a visual disturbance; the active-window change is still up to KWin. This is a recorded decision and an accepted risk, not an omission: a process with access to the same session bus can trigger that `raise`. Live evidence is in `docs/evidence/p32-single-instance.md`.

Rejected alternative: `QLocalServer` — it does not distinguish sessions and would require another protocol.

### 2. Global matching, all-or-nothing

- `WindowMatcher::match()` still returns one `WindowMatch` per selector, in input order.
- The global assignment is built as a bipartite graph with **only `Exact`/`High` edges**. Selectors are ordered by edge count (fewest first) and then by index. The search picks the assignment with the best lexicographic profile (`Exact` > `High` > missing); two optimal assignments with the same profile produce `ambiguous` and no window is moved. `Weak`/`Probable` never enter the graph and are only reported as unresolved; no partial matching is returned.
- `legacyWindowId` still creates an `Exact` edge (legacy format takes precedence), but that does not mean "`Exact` always wins": with a single contested window, the lexicographic profile follows the deterministic selector order, so an earlier `High` can keep the window (test `singleContestedWindowUsesSelectorOrderNotExactPriority`).
- Deterministic limits: a budget of 100,000 states, memoization up to 100,000 entries, and 1,000,000 edge checks per call. When the limit is reached, the search falls back to a conservative `ambiguous` result: an explicit failure, never moving the wrong window. There is no RSS measurement in a real session; the work limit is the time guarantee and the memoization limit is the memory guarantee.
- Raising `Probable` confidence was rejected: it would break the rule of not moving unrelated windows.

### 3. D-Bus and file hardening

- `PushState`/`PushResult`/`push` reject UTF-8 payloads larger than 64 KiB **before** `QJsonDocument::fromJson` (`InvalidArgs` when they come from the bus). `NextCommand()` goes through the same peer check before reading/clearing the queue.
- UID verification uses `QDBusContext::calledFromDBus()` on the **exported object** (not the adapter, to avoid inheriting both `QDBusContext` and `QDBusAbstractAdaptor` in the same type): `serviceOwner()` → `serviceUid()` compared with `getuid()`. A lookup failure or a different UID produces `AccessDenied` and a warning. Direct in-process calls (tests) are still allowed. There is no polkit, no shared secret, and no network; processes with the **same UID** are still authorized.
- Explicit `0600` on the main SQLite file and on `-wal`/`-shm` after `open()` and migrations, and on KConfig files after `sync()`; a failure to apply is warned about. The KWin script is the deliberate exception (`0644`) because the compositor needs to read it; install rejects symlinks and limits the resource to 64 KiB.
- Known limits, not hidden: `-wal`/`-shm` recreated after a checkpoint inherit the `umask`; a shared data folder allows file replacement by anyone who can write there. A D-Bus caller with a real foreign UID was not exercised (the user does not have `CAP_SETUID`); the rejection branch is tested with an injected synthetic UID.

## Evidence levels (always use these four names)

| Level | What it is | Example in this phase | What it does **not** prove |
|---|---|---|---|
| `unit-tested` | C++ / Qt Test with a fake backend and simulated compositor | `ctest` 15/15 in dev and release; tests for global matching, `Raise()`, synthetic UID, 64 KiB, and `0600` | Real KWin behavior |
| `simulated backend` | A harness that simulates the compositor/backend with no real window | `tests/js/kwin-restore-atomicity.cjs` (fake `workspace`/`callDBus`), fake D-Bus adapters in C++ tests | Real geometry, `output.name`, and real D-Bus |
| `actual compositor verification` | Real KWin 6.8.3, with real windows | Live Plasma Wayland session (1 physical screen `eDP-1`): close→reopen→restore cycle; isolated virtual KWin with 2 screens: `output.name`, `unavailable`, and spatial reorder | Two physical monitors, mixed scale, focus gained through `Raise()` |
| `unverified` | No observed run | Two physical monitors, non-empty `outputSerial`, numeric screen order, disconnect/reconnect, GTK/XWayland/transient windows, real foreign-UID caller, Flatpak/CI | Nothing — must not be claimed as support |

Isolated virtual KWin is a **sub-grade** of `actual compositor verification`: there is a real compositor, real windows, and real `output.name`, but the screens are virtual and the command source is simulated. Because of that, it does not prove two physical monitors or mixed scale — that limitation always goes with the evidence. When a result uses a real compositor with a **simulated command source** (the Python agent case in the two-screen test), it stays at `actual compositor verification`, with the note above. No fake-backend result is promoted to real verification.

## Consequences

- A second instance is no longer a visible error: it raises the first one and exits; the agent still belongs to it. The compositor's focus policy still limits `Raise()`.
- Restore with several overlapping selectors can now find a single global solution without lowering the confidence threshold; genuine ties and an exhausted budget fail explicitly.
- The D-Bus surface and local files now have limits that can be verified by tests; risks that cannot be exercised on this machine are recorded as `unverified`, not as success.
- The final disposition of each security finding is in `docs/SECURITY_AUDIT.md`; the commands and real outputs from the final QA run are in `docs/TESTING.md`.
