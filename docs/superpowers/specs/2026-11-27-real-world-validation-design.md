# Design — Phase 3.2: real validation and hardening

- Date: 2026-11-27
- Status: accepted (the user delegated the decisions)
- Related: ADR-0004, ADR-0005, ADR-0006, `docs/SECURITY_AUDIT.md`, `docs/TESTING.md`

## Goal

Phase 3.1 proved the behavior with a fake backend and probed the KWin backend, but it did not run a real close→relaunch→restore cycle, did not solve D-Bus name exclusivity, and left security findings to address. This phase validates the implementation in real use and fixes those points before Phase 4.

## Goals

- A reproducible integration procedure with real apps in Plasma Wayland.
- A single global assignment in matching, while keeping `Weak`/`Probable` unable to move windows.
- A tested single-instance policy, with `Raise()` and service/script cleanup on shutdown.
- D-Bus hardening (peer UID, byte limit) and `0600` permissions on local files.
- Multi-monitor investigation with documented API and a two-screen KWin session when available.

## Non-goals

- Visual layout editor (Phase 4), GNOME/Sway/Hyprland backends, or executed plugins.
- Claiming multi-monitor support without evidence from a two-screen session.
- Unrelated UI redesign.

## Approaches and decisions

### 1. Global matching

The current sequential algorithm (`window_matcher.cpp:97-155`) can reject a layout that has a single global assignment: a selector with two `High` candidates is declared ambiguous before a second selector, which matches only one of them, is considered.

Decision: build a bipartite graph with **only `Exact`/`High` edges**; sort selectors by edge count (fewest first) and then by index; search for the perfect assignment with the best lexicographic confidence profile (Exact > High). If two assignments share the same best profile, the result is `Ambiguous` and nothing is moved. `Weak`/`Probable` never enter the graph — they are only reported as unresolved. Limit: up to 256 windows, search with pruning and memoization. Legacy priority is preserved: `legacyWindowId` creates an `Exact` edge.

Author decision (builder-check Q3): `match()` still returns **one `WindowMatch` per selector**; selectors with no assignment in the perfect matching get `None` with a reason (`ambiguous`/`no-candidate`/`missing-application`/`unresolved`). A partial matching is not returned: the all-or-nothing restore and `layoutProgress` stay unchanged. Global assignment is only used to decide which `Exact`/`High` edges can be promoted to `matchedWindowId`.

Rejected alternative: raise `Probable` confidence to improve the success rate — that would break the rule of never moving an unrelated window.

### 2. Single instance

Decision: register `org.linuxcontext.App` (object `/linuxcontext/app`, interface `org.linuxcontext.App1`) with a `Raise()` method as the anti-second-process guard. If the service is already taken, the new instance calls `Raise()` with a short timeout and exits with code 0, without registering `org.linuxcontext.Agent` and without showing "Backend unavailable". The agent remains owned by the first instance; when the process exits (including on crash), D-Bus releases the name. On a clean shutdown, the first instance unregisters the objects and tries to unload **only** the script it loaded, using the **full path** returned by `loadScript`/`isScriptLoaded` as the `pluginName` in `org.kde.kwin.Scripting.unloadScript`, without affecting other scripts (ADR-0007 §1.5).

Author decision (builder-check Q1): `Raise()` has an observable effect — it emits a `raiseRequested` signal connected in QML to `root.show()`, `root.raise()`, and `root.requestActivate()`. Acceptance is **signal emitted and window shown/raised**, not a change in active window: KWin may refuse focus transfer because of focus-stealing prevention in Wayland, and that behavior is compositor policy. The unit test confirms the signal is emitted; real-session verification must not claim the window became active.

Rejected alternative: `QLocalServer` — it does not distinguish sessions and would require another protocol.

### 3. Security

- `KWinAgentAdaptor::push/PushState/PushResult`: reject payloads larger than 64 KiB before `fromJson`; check `QDBusConnectionInterface::serviceOwner()` and require the caller UID to match the process UID.
  Author decision (builder-check Q2): use `QDBusContext::calledFromDBus()` — direct in-process calls (tests) are still allowed; D-Bus calls from a different UID are refused. No polkit, no network.
- Author decision (builder-check Q5): apply `0600` explicitly to the main SQLite file and to `-wal`/`-shm` after opening and after migration, and to KConfig files after `sync()`. The KWin script stays at `0644` because the compositor needs to read it; this exception is documented in the audit.
- Malformed events are still rejected; add tests for a giant payload and an invalid caller where the bus allows simulation.
- Migration 4 is already transactional; document the final disposition of each remaining audit finding.

### 4. Real validation and multi-monitor

- Author decision (builder-check Q4): the real cycle runs in the **live session**, but only with windows opened by the procedure itself (Konsole + Dolphin launched by us); no user window is closed. Procedure in `docs/INTEGRATION_PROCEDURE.md`: start the app, create a context, capture, close those windows, activate, observe `windowAdded` and final geometry with KWin, record a screenshot and output.
- Use the `kwin-mcp` MCP to observe windows/screenshots; never replace it with a fake backend.
- For two screens: try a virtual KWin session with `output_count=2`, running the same backend with `XDG_CURRENT_DESKTOP=KDE`/`XDG_SESSION_TYPE=wayland`. It is real KWin, but virtual — the docs must say exactly that, not "two physical monitors".
- If the virtual session cannot allow the script/agent, report it as not validated, with no fake success.

## Verification

All existing tests (14 targets) must still pass in dev and release. New tests for global assignment, adversarial overlapping, single instance, D-Bus limits, and permissions. Run clang-format/tidy/clazy/qmllint/validators, light/dark screenshots at the available scales, and one real close→reopen→restore cycle with saved evidence.
