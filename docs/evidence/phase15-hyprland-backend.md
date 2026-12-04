# Phase 15 — Hyprland backend: environment audit and adapter review

Date: 2026-12-02

## Real environment

Commands run in the worktree `/home/puma/.local/share/opencode/worktree/c6eb2c/phase15-hyprland-backend`:

```bash
printf 'HYPRLAND_INSTANCE_SIGNATURE=%s\nXDG_CURRENT_DESKTOP=%s\n' "${HYPRLAND_INSTANCE_SIGNATURE:-}" "${XDG_CURRENT_DESKTOP:-}"
command -v hyprland || echo 'hyprland not installed'
command -v hyprctl || echo 'hyprctl not installed'
```

Exact output:

```text
HYPRLAND_INSTANCE_SIGNATURE=
XDG_CURRENT_DESKTOP=KDE
hyprland not installed
hyprctl not installed
```

Conclusion: there is no real Hyprland session in this environment. `HYPRLAND_INSTANCE_SIGNATURE` is
missing, the current desktop is KDE, and `hyprland`/`hyprctl` are not installed. Any write,
capture, or restore capability remains **unverified**; no support should be claimed.

## Official sources consulted

Consulted on: 2026-12-02.

- https://wiki.hypr.land/ipc/
- https://wiki.hypr.land/configuring/core/dispatchers/
- https://wiki.hypr.land/configuring/core/advanced-configuration/using-hyprctl/
- https://wiki.hypr.land/configuring/selectors/
- https://github.com/hyprwm/Hyprland

Relevant facts gathered from the sources (to guide future work, without assuming verified
implementation):

- Hyprland IPC has separate sockets for requests and events; connections are synchronous and must be
  closed.
- `dispatch` can be called through `eval 'hl.dispatch(...)'`.
- `hl.dsp.window.move/resize` takes `window`, `x`, `y`, `relative`, `workspace`, `monitor`.
- Selectors include `address:0x...`, workspace by name, and monitor by name.

## Current adapter review

Files reviewed (read-only, no changes):

- `src/infrastructure/hyprland/hyprland_backend.h`
- `src/infrastructure/hyprland/hyprland_backend.cpp`
- `tests/tst_hyprland_backend.cpp`

### Specific issues found

1. **Silent default values in numeric/geometry parsing** (`src/infrastructure/hyprland/hyprland_backend.cpp`): `boundedInt()` returns `fallback` for missing/non-numeric/out-of-range values (around lines ~56-65); `geometryOf()` uses `0` as the fallback for `at/size` and forces negative sizes to `0` (around lines ~87-95); `parseDisplays()` uses `0` for missing/invalid `width/height` and `1.0` for an invalid `scale` (around lines ~168-172). This can hide incomplete or malformed data.
2. **Client fields ignored** (`parseWindows`, around lines ~115-139): `mapped`, `hidden`, `window_type`, `pid`, and `workspace.name` are present in test/IPC JSON but are not validated or mapped into `WindowInfo`. Visibility/type/PID semantics are missing from the current model.
3. **Incomplete monitor/workspace detection** (`parseDisplays`/`countWorkspaces`, around lines ~143-205): there is no duplicate-monitor detection by name; workspaces whose `monitor` does not match any known display are silently skipped (`continue`, around line ~196), with no error or diagnostic; `desktopCount` is only incremented with no consistency check.
4. **Not enough test coverage for failure/queue/cancel paths** (`tests/tst_hyprland_backend.cpp`): there are tests for prefixed errors, invalid JSON, oversized payloads, invalid workspaces, timeout, connection failure, unavailable version, and unsupported capture/restore. There is no explicit test for a missing/invalid socket path beyond the indirect flow, and no test for queue/cancel behavior when pending requests fail in sequence; the fake server does not model explicit cancellation.
5. **`captureLayout`/`restoreLayout` are only `Unsupported`** (`hyprland_backend.cpp`, around lines ~489-500): both report `CapabilityStatus::Unsupported` with a message and, in the capture/restore case, run a diagnostic through `j/clients`. There is no proof-of-concept capture/restore; dispatch-based restore is not implemented. Without a real session, these capabilities must remain unsupported/unverified.

## Limits of this audit

- No real Hyprland session, no `hyprctl`, no VM, and no real-session mocks: nothing was run against a compositor.
- No code changes and no installs were made.
- This audit is based on reading the current code and official sources; Hyprland API facts should be rechecked when a real environment is available.

## Phase 15 — integration status (Tasks 1-8, 2026-12-03)

**Honest status:** Hyprland backend implemented and unit-tested; production capabilities disabled; real-compositor validation `unverified`.

### What was implemented (unit-tested, fake IPC)

- Safe transport: request socket `.socket.sock` (never `.socket2.sock`), one command per connection, 1500 ms timeout, 4 MiB payload, 2000 items, 4096-char text, 4096-char path, 1..128-char signature with allowlist `[A-Za-z0-9_.-]`.
- Fail-closed parsing and B1 identity: fields/numbers/geometry are validated; temporary IDs (`address`, PID, monitor index) are not promoted to persistent identity.
- Typed `HyprlandCommandBuilder`: only the four confirmed write forms (`dispatch hl.dsp.window.move/resize` with selector `address:0x...`, relative `false`, and moves to a named monitor/workspace). No shell, `sh -c`, `exec_cmd`, `exec_raw`, `keyword`, arbitrary Lua, or public payload.
- Dispatch with a validated `ok`/error response; documented minimum version >= 0.57.0 for writes, below that `Unsupported`.
- POC-gated capture with `setWritePocEnabledForTests(bool)`; production is `Unsupported`.
- C1 restore: current inventory, matcher, full preflight, zero commands on failure, honest partial failure with no rollback.
- A1 policy: `CompositorBackends::capabilities(Hyprland)` is empty; `main.cpp` selects `HyprlandBackend` without promoting capabilities; KWin/Sway are unchanged.

### Confirmed restrictions

- No real compositor POC: production capabilities are disabled.
- Version < 0.57.0: POC dispatch/capture/restore return `Unsupported`.
- No reliable monitor serial: `serialNumber` stays empty and is never invented.
- Monitor/workspace names with spaces: rejected by the fail-closed allowlist `[A-Za-z0-9_.:-]`.
- No real Hyprland session in this environment: real compositor behavior is `unverified`.

### Required follow-up (Task 5 review): `windowId`/`legacyWindowId` persistence

`ActivationService::captureWorkspaceLayout()` copied `info.id` (Hyprland `0x...` address) into
`rule.windowId` and `rule.selector.legacyWindowId`. `workspace_repository.cpp`,
`domain/window_selector_json.h`, and `application/workspace_serializer.cpp` persisted/exported those
fields, which conflicted with the global restriction "never persist address/PID/monitor index or
another temporary ID as identity".

**Applied treatment (minimal and explicit):** capture no longer persists session IDs when the
selector has stable signals, or when the ID is volatile (`0x...`). For rules with no stable signals
and a non-volatile session ID, legacy behavior is kept so old data is not broken when there is no
alternative identity. Restore resolution still uses stable selectors; `windowId` in in-memory
resolved layouts is ephemeral session data, not a new persisted identity from Hyprland capture.

**Documented remaining limitation:** legacy data that was already persisted may contain session IDs
in `windowId`/`legacyWindowId`; reads backfill `legacyWindowId` from `windowId` when it is empty
(format compatibility). These IDs are treated as session hints, not stable identity, and must not
be used to promote a Hyprland capability.

### Verification

- `ctest --preset dev --output-on-failure`: run in Task 8 (see that task's report/log).
- `git diff --check`: clean.
- Changed C++ was formatted with `clang-format`.
