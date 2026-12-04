# ADR-0011 — Investigative portability: Sway/i3, Hyprland, and GNOME

- Status: accepted for investigation; **not** a decision to support other compositors
- Date: 2026-11-28
- Related: ADR-0004, ADR-0005, ADR-0007, `docs/superpowers/specs/2026-11-27-portability-design.md`,
  `docs/PLATFORM_SUPPORT.md`, `docs/capability-matrix.md`, `docs/TESTING.md`

## Context

Phase 7 asked for adapters independent from KWin without claiming support. This machine only has Plasma Wayland: there is no `sway`, `hyprland`, `gnome-shell`, `weston`, or Xvfb, and project policy forbids installing compositors, using `sudo`, or starting VMs. Porting capabilities by analogy with KWin would allow moving windows without proof that the API exists or is safe. Phase 7 also inherited two findings from the Sway backend review, one from Hyprland, and missing static QA in Task 3.

## Decision

1. **Investigation adapters, not production adapters.** `SwayBackend`, `HyprlandBackend`, and `GnomeBackend` implement `WindowManagerBackend`, but there is no factory and no selection in `main.cpp`. Sway and Hyprland are compiled into their respective test targets; GNOME is linked into the `desktop-environment` target. `CompositorBackends::capabilities()` still returns an empty set for all non-Plasma compositors (`unprovenCompositorsHaveNoCapabilities`). No window is moved and no new capability is advertised to the UI.
2. **Sway/i3 IPC — source confirmed in this session:** <https://i3wm.org/docs/ipc.html> (HTTP 200, checked on 2026-11-28). Unix socket at `$SWAYSOCK` (path must be absolute and must not contain `..`); `i3-ipc` framing + uint32 length + uint32 type, integers in native order (little-endian on x86_64), one reply per request. `GET_VERSION=7` validates the version (`major`/`minor`/`patch` finite integers in 0..1000); `GET_TREE=4` provides `id`, `type`, `rect`, `window_properties` (`class`, `instance`, `title`, `window_role`) and the output through `output`/workspace nodes; `GET_OUTPUTS=3` and `GET_WORKSPACES=1` provide screens and `desktopCount`. `RUN_COMMAND=0` is **not sent**: `captureLayout()`/`restoreLayout()` return `Unsupported`.
3. **Hyprland IPC — sources confirmed in this session:** `hyprctl/src/main.cpp` and `docs/hyprctl.1.rst` from the official repository <https://github.com/hyprwm/Hyprland> (accessed at <https://raw.githubusercontent.com/hyprwm/Hyprland/main/hyprctl/src/main.cpp> and <https://raw.githubusercontent.com/hyprwm/Hyprland/main/docs/hyprctl.1.rst>, 2026-11-28). `AF_UNIX`/`SOCK_STREAM` socket at `$XDG_RUNTIME_DIR/hypr/$HYPRLAND_INSTANCE_SIGNATURE/.socket.sock` (with `/run/user/<uid>/hypr` fallback); one command per connection, sent as raw text with an options prefix (`j/version`, `j/clients`, `j/monitors`, `j/workspaces`), response read until `EOF`, and an error when it starts with `error:`. Data comes from `version`/`clients`/`monitors`/`workspaces` with `-j`. The current `dispatch` syntax uses Lua expressions (for example `hl.dsp.window.close()`), so compatibility with older versions is not assumed and **no** `dispatch` is sent.
4. **GNOME explicitly `Unsupported`.** `GnomeBackend` has `backendId() == gnome-unsupported`, empty capabilities, and an empty `backendVersion()` (inherited). `initialize()`, listings, capture, and restore return `Unsupported` synchronously with a message explaining that there is no documented window API without a Shell extension and that no POC was done. There is no `QtDBus`, no registration, no D-Bus call, and no invented extension.
5. **Session-only IDs.** `container.id` (Sway) and `address` (Hyprland) are converted to a stable string and used only in the session's `WindowInfo`; they are never persisted as keys. `resourceClass`/`resourceName` come from `class`/`instance` on Sway; Hyprland does not expose `instance`, so `resourceName = resourceClass` — an explicit choice, not a discovered identity. `desktopFileName` and `serialNumber` stay empty when the IPC does not provide them; `title`, `desktop`, and `outputName` come from the documented fields above.
6. **Fail-closed validation at IPC boundaries.** Socket path validated, payload limited (4 MiB), node/item count limited, timeouts and cancellation, JSON and required types checked. Three known limitations are recorded, not hidden:
   - Sway: `boundedInt()` truncates fractional components (`static_cast<int>`) in geometry/workspace number; missing, non-numeric, over-4096-char, or out-of-`[0, 2^53-1]` IDs are rejected as a whole (`parseWindows()` returns empty with an error — **all-or-nothing**, no partial window). Outputs and workspaces follow the same contract as Hyprland: invalid JSON, non-array type, array over 2000 items, non-object element, or unreadable output name propagate `Failed` in `listDisplays()`.
   - Hyprland: workspace count is `bool` with `error`; invalid JSON, non-array type, over-limit array, or non-object element fail and propagate `Failed`.
   - Lifecycle: the caller keeps the adapter alive while a request/callback is pending. Error, timeout, or connection close calls `failAll()`, which cancels the queue and notifies each callback with a failure before any destruction; QObject destruction does not invoke pending callbacks and callbacks must not use the adapter after that.
7. **Four evidence levels, same meaning as before** (ADR-0007): `unit-tested`, `simulated backend`, `actual compositor verification`, `unverified`. Tests with a fake `QLocalServer` are **`unit-tested`**: they prove the framing and mapping we implemented, **not** evidence of real Sway, Hyprland, or GNOME. No real session for these compositors ran on this machine; all non-KWin matrix rows are `unverified` for the compositor. The absence of D-Bus in GNOME is guaranteed by code and by the synchronous-callback test; it was **not** observed with a bus spy.
8. **Next POC steps (outside this phase, without starting Phase 8):**
   > **Superseded by ADR-0012:** Phase 8 preparation closed; release is still blocked and no Sway/Hyprland/GNOME POC was run.
   - Sway: open a real Sway session, confirm `window_properties`/outputs and ID stability; only then propose a restricted set of `RUN_COMMAND` in an isolated session.
   - Hyprland: open a real session, compare the current `clients`/`monitors`/`workspaces` schema with the mapped fields, and validate the Lua `dispatch` syntax before any write.
   - GNOME: decide on and document a Shell extension with a documented API and explicit consent; repeat the POC in a real GNOME session.
   - Only with a real POC per compositor can we update the global matrix and consider Phase 8.

## Alternatives considered

- Port move capabilities by analogy with KWin: rejected — moving windows without a POC is unsafe and Wayland has no universal API.
- Register the adapters in the factory and advertise capabilities: rejected — it would make contract tests look like compositor support.
- Write no code until a real session exists: rejected — it would leave the investigation without a testable contract; investigation is accepted only with explicit evidence.

## Consequences

- The core, the validated KWin backend, and the UI do not change; no new dependency is introduced. `linux-context` does not compile or link the investigation adapters and does not use Qt Network; `Qt6::Network` is linked explicitly only in the test targets (`find_package` at the top makes the target available; other Qt/KF6 libraries may bring it in transitively).
- Task 3 did not run `clang-tidy` or a release build; both were run in the final QA for Task 4 and the results are in `docs/TESTING.md` and `docs/evidence/phase7-final-qa.log`.
- The adapters remain `unverified` in the matrix until a real POC; Phase 8 (release) must not start before those proofs.
  > **Superseded by ADR-0012:** Phase 8 preparation completed; publish/tag are still blocked and non-KWin adapters remain `unverified`.

## Verification

`ctest --preset dev` and `ctest --preset release`: **21/21** targets (including `sway-backend` and `hyprland-backend`, both with a fake IPC server). `clang-format --dry-run --Werror` on changed files, `clang-tidy` (26 `src/**/*.cpp` files, filtered compile DB, 0 errors) and `clazy-standalone` (0 errors) run in Task 4. No run on a real Sway/Hyprland/GNOME session.
