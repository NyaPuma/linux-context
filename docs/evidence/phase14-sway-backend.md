# Phase 14 — Sway backend: evidence and status (Task 7)

- Date: 2026-12-02
- Worktree: `/home/puma/.local/share/opencode/worktree/c6eb2c/phase14-sway-backend`
- Branch: `phase14-sway-backend`
- Scope for this task: documentation/evidence only (no C++/QML changes)

## Environment

- System: CachyOS/Arch Linux (see the session `<env>`), Wayland session (`XDG_SESSION_TYPE=wayland`).
- Local Sway audit: `docs/evidence/phase14-sway-environment.md` records `SWAYSOCK=` as empty,
  `sway not installed`, and `swaymsg unavailable`.
- **No real Sway session on this machine.** Any behavior on a real Sway compositor is
  `unverified`.

## Commands run in this task

```bash
git diff --check
ctest --preset dev -R "sway-backend|compositor-backends|activation-service|window-protocol" --output-on-failure
```

## Results

### `git diff --check`

Clean after the documentation edits (no whitespace/diff errors).

### Targeted CTest (dev preset)

```text
Test project /home/puma/.local/share/opencode/worktree/c6eb2c/phase14-sway-backend/build/dev
    Start  6: activation-service
1/4 Test  #6: activation-service ...............   Passed    0.79 sec
    Start  7: window-protocol
2/4 Test  #7: window-protocol ..................   Passed    0.73 sec
    Start 13: compositor-backends
3/4 Test #13: compositor-backends ..............   Passed    0.01 sec
    Start 21: sway-backend
4/4 Test #21: sway-backend .....................   Passed    9.34 sec

100% tests passed out of 4

Total Test time (real) =  10.87 sec
```

### Build / lint

- There were no C++/QML changes in this task, so a full rebuild, clang-tidy, clazy, qmllint, or a
  full CTest run were not part of this documentation task.
- Code validation for Tasks 1-6 was recorded in the task reports for that phase (those report files
  are not stored in this repository).

## Implemented status (factual summary)

- **A1:** `CompositorBackends::capabilities(Compositor::Sway)` returns empty by default; no Sway
  capabilities are announced in production. False detection/init/IPC does not promote capabilities.
- **B1:** fail-closed identity; `app_id` is primary; XWayland uses
  `window_properties.class/instance`; `con_id`/PID are session-only and are never persisted.
- **C1:** POC-gated capture/restore through a test seam; all-or-nothing preflight before the first
  `RUN_COMMAND`; a failure after sending is reported as partial, with no rollback.
- **RUN_COMMAND:** typed `SwayCommandBuilder`, with no shell/arbitrary payload/public API;
  allowlist, limits, pre-validated inventory; fail-closed response validation.
- `main.cpp` selects `SwayBackend` for `Compositor::Sway`, but `ActivationService` does not
  announce capabilities without a validated A1 policy.

## Not verified (`unverified`)

- A real Sway session, real Sway version/protocol behavior, and real `GET_*` / `RUN_COMMAND`
  semantics.
- B1 identity observed on a real Sway session (native Wayland and XWayland).
- Real capture/restore, window movement, and desktop switch/move on a real Sway session.
- Real outputs/workspaces, `current_workspace`, serial, mixed scale, dynamic topology, or two
  physical monitors.
- Any behavior outside the fake IPC used in tests.

## Not announced in production

- Sway capabilities remain **not announced** (A1). No full Sway support is claimed. Before
  announcing anything, a controlled POC on a real Sway session is needed, with reproducible
  evidence and an explicit policy change.
