# Phase 14 — First alternative backend: Sway Wayland

## Goal

Move the `SwayBackend` from investigation (read-only) to a working, safe, and verifiable Sway Wayland integration, showing that Linux Context's domain/services do not depend on KWin. Priorities: real compatibility, safe operations, geometry accuracy, persistent identity, and integration tests.

## Confirmed decisions

- **Approach A (confirmed):** safe evolution with POC gating. Write/capture/restore are only advertised in production when proven in a real Sway session; in this environment (no `sway`/`SWAYSOCK`) they stay `unverified` and disabled.
- No new UI redesign; reuse the existing compositor/capabilities display.
- No Hyprland/GNOME/i3-X11/Plasma X11 in this phase.
- Do not change contracts for convenience without checking consumers; keep KWin behavior unchanged.

## Resolved decisions (builder check)

- **A1 — Sway capability advertising:** in production, Sway advertises only `EnumerateWindows`/`IdentifyDisplays` when initialized successfully in a real Sway session observed by the backend. Write/capture/restore are never advertised without a validated real POC. In this environment, with no real Sway session, those capabilities stay `unverified`/not advertised; code and deterministic tests are ready. The gate is represented by an explicit policy (compositor+backend+verified evidence/capability), not by detection guesswork.
- **B1 — Sway identity mapping:** fill `appId=app_id`. Native Wayland with no `window_properties.class/instance`: also use `app_id` as `resourceClass`/`resourceName` for compatibility with the current matcher. XWayland: `window_properties.class/instance`. Never use `con_id`/PID as persistent identity. Add specific tests for both cases.
- **C1 — All-or-nothing:** guarantee a full preflight before the first send (selectors resolved, valid matches, outputs/workspaces/inventory, commands built and validated). Controlled sequential execution; if it fails after sending, stop and report a partial failure with details, **without claiming rollback**. Document Sway's non-transactional limitation honestly.

## My decisions (builder check)

- **normalWindow/transient (fail-closed):** only consider `con`/`floating_con` nodes with a usable app identity. Exclude transient/popup/tooltip windows when Sway signals indicate that (for example `window_type`, missing useful app/window, or other clear signals); when the minimum signal is missing, do not include it. Unknown fields are not invented.
- **RUN_COMMAND validation:** strict integer `con_id`; only explicit typed operations allowed; outputs/workspaces validated against the current preflight inventory and by strict format/character rules; no arbitrary command, no shell, no title-based criteria. Only the operations needed for the proven POC.

## Current state (audit)

- `main.cpp` instantiates `KWinWindowBackend` directly and sets the compositor through `DesktopEnvironment::detect()`.
- `CompositorBackends::capabilities()` advertises capabilities only for `PlasmaWayland`; the rest are empty.
- `ActivationService` blocks based on `CompositorBackends::capabilities(m_compositor)` and the intersection with the backend.
- `SwayBackend` (`src/infrastructure/sway/sway_backend.*`): `GET_VERSION/TREE/OUTPUTS/WORKSPACES`, 1 request at a time, i3-ipc framing, limits/payload/timeout, `boundedInt()` truncates double to int, `capture/restore` return `Unsupported` with diagnostics.
- Fake-IPC tests: `tests/tst_sway_backend.cpp`, `tests/tst_hyprland_backend.cpp`.
- Domain contract: `WindowInfo.geometry` is `QRect` (int); `WindowRule` uses ints. `WindowManagerBackend` is the generic port.

## Environment limits

- Local: Wayland active (`WAYLAND_DISPLAY=wayland-1`), `SWAYSOCK` missing, `sway` binary missing. No real Sway POC is possible here.
- Rule: a fake IPC server is never proof of a real compositor. Real evidence only comes from a real Sway session with documented commands/logs.

## Proposed architecture

### 1) Backend selection/factory

Add a backend selection mechanism by `Compositor` (a simple factory in infrastructure/composition, without exposing Sway types to QML/ActivationService beyond the `WindowManagerBackend` port).

- `PlasmaWayland`: `KWinWindowBackend` (current behavior).
- `Sway`: `SwayBackend` when integrated; async initialization as today.
- Others: no validated backend (current state).

`CompositorBackends`/capability policy stops being a single hardcoded rule for "advertised to the user". The decision combines: detected compositor + backend initialized successfully + capability proven by the phase policy. **A1:** for Sway, `EnumerateWindows`/`IdentifyDisplays` are only advertised with a real Sway session observed by the backend; write/capture/restore only with a validated real POC. In this environment, with no real Sway session, Sway stays `unverified`/not advertised in production; deterministic/fake-IPC tests cover the code. The policy is explicit in code (not inferred from detection).

`ActivationService` keeps consuming the generic `WindowManagerBackend` and `CompositorBackends`/policy for gates; no Sway logic is added to the service.

### 2) SwayBackend evolution

#### Read

- `GET_TREE`: map only usable nodes (`con`/`floating_con` with relevant window properties). Ignore nodes with no useful app/window, transients per the contract, internal containers with no window. Extract container `id`, `pid`, `app_id`, `window_properties.class/instance/title/window_role`, `rect`, workspace, output. Map identity per **B1**: `appId=app_id`; native Wayland with no class/instance uses `app_id` as `resourceClass/resourceName`; XWayland uses `window_properties.class/instance`. `normalWindow/transient` are determined fail-closed; unknown fields are not invented.
- `GET_OUTPUTS`: map `name`, `active`/`make/model/serial` only if they are available in the protocol; `serialNumber` stays empty when not provided (never invented). Geometry, scale, position. `desktopCount` comes from `GET_WORKSPACES`.
- `GET_WORKSPACES`: `name`, `num`, `output`, `visible`, `focused`/`urgent` as available; count per output.
- Sway container IDs are session-only; never persisted as permanent identity.

#### Geometry accuracy

- Replace `boundedInt()` with strict numeric parsing: accept finite numbers within limits; reject NaN/Inf/out of limits.
- Sway `rect` is usually integer; even so, the parser must not silently truncate doubles. Represent internally as `double` during parse/validation and convert to `QRect` with an explicit rule: `qRound`/a documented and tested rule, applied consistently, never a silent `static_cast<int>`. If a fractional value is received, handle/validate it according to policy and cover it with a test.
- Legitimate negative coordinates are validated; invalid dimensions (<0/0) are rejected or normalized under an explicit safe rule.
- If a persisted fraction is needed in the future, add a compatible contract extension (not in this phase without evidence).

#### Safe RUN_COMMAND (POC-gated)

New internal `SwayCommandBuilder` layer/private typed method, with no public arbitrary-command API.

- Explicit operations: `moveContainerToWorkspace`, `moveContainerToOutput`, `movePosition`, `resizeAbsolute`, `focusWorkspace`, etc., only the ones that are validated.
- Selection by strictly validated numeric `con_id` (safe range, integer). Never title/window criteria from untrusted data.
- Outputs/workspaces: validate against known inventory or strict allowed character/shape rules; prefer safe identifiers. No shell concatenation.
- Build the `RUN_COMMAND` payload with i3-ipc framing type 0; validate the `[{success:...}]` response per command.
- Safe diagnostic logging (no unnecessary data).
- Injection tests: output/workspace names, quotes, semicolons, newlines, malformed IDs, large payloads.

With no real Sway session: the implementation can exist with fake-IPC tests, but write capability is not advertised in production and restore/capture must not be enabled as supported.

### 3) Capture and restore

- `captureLayout()`: only when a real POC proves the needed data; otherwise an explicit `Unsupported/Unavailable`. Capture includes rules/targets with persistent selectors, geometry, output/workspace.
- Persistent identity: reuse `WindowMatcher`/`WindowSelector`/`UserMatchRule`. Sway provides `app_id` (native Wayland) and `window_properties.class/instance/window_role/title`; map them carefully to `appId/resourceClass/resourceName/windowRole/title`. Do not use `con_id`/PID as persistent identity.
- `restoreLayout()`: **C1 all-or-nothing preflight**. Before the first send: resolve all selectors, validate matches (no ambiguity/weak/probable per existing policy), validate outputs/workspaces/inventory, and build/validate all commands. If anything fails, move no window. Controlled sequential execution; if it fails after sending, stop and report a partial failure with details, without claiming rollback (Sway's non-transactional limitation). Use `WindowStartupTracker`/existing flow where it fits.
- Per-operation results, cancellation/timeout, progress.

### 4) Contracts and layers

- `WindowManagerBackend`: keep it generic; add only the minimum needed and justified (if needed). Prefer reusing `listWindows/listDisplays/captureLayout/restoreLayout`.
- No IPC logic in QML. No Sway types in ActivationService/domain.
- Async I/O with `QLocalSocket`; callbacks protected against destruction; cancellation/timeout.
- No shell execution; no root; local sockets only.

## Tests

### Unit/fake-IPC (deterministic)

- i3-ipc framing, version, tree, outputs, workspaces.
- Normal/floating windows, ignored nodes, transients, missing properties.
- Geometry: legitimate negatives, fractional values, out of limits, NaN/Inf, invalid dimensions.
- Invalid IDs, oversized payloads, invalid JSON, timeout, closed connection, incomplete/unexpected replies.
- RUN_COMMAND: typed construction, escaping/validation, injection rejection, failures, `success: false` replies.
- All-or-nothing restore: missing/ambiguous/weak/probable selector, missing output, incompatible workspace, partial failure that never started.

### Real integration (only with a real Sway session)

- List windows/outputs/workspaces.
- POC move/resize/move workspace/output with test apps.
- Capture→move/close→reopen→restore→compare cycle.
- Do not move personal windows without isolation/consent.

### Regression

- Full dev/release suite. Keep the existing 24 tests (or current count) and add new ones.
- Confirm Plasma Wayland/KWin stays unchanged.

## Docs/evidence

- Update: `README.md`, `docs/ROADMAP.md`, `docs/ARCHITECTURE.md`, `docs/PLATFORM_SUPPORT.md`, `docs/capability-matrix.md`, `docs/TESTING.md`, `docs/SECURITY_AUDIT.md`.
- Create: `docs/decisions/ADR-0014-sway-backend.md`, evidence in `docs/evidence/`.
- Record Sway version/protocol/session, commands, results, limitations, and what is `unverified`.

## Completion criteria (phase)

1. SwayBackend audited/fixed.
2. Geometry accuracy with no silent truncation.
3. Correct identification of windows/outputs/workspaces.
4. Safe RUN_COMMAND builder.
5. Move/resize POC (real or clearly `unverified` with no session).
6. Capture/restore POC with persistent selectors when demonstrable.
7. All-or-nothing.
8. Regression/security tests.
9. Production advertises only verified capabilities.
10. Compatibility matrix updated.
11. CI green.
12. ADR-0014 and docs updated.

With no real Sway session: do not enable write in production, do not claim full support; finish the technical work/deterministic tests and classify the POC as `unverified`.
