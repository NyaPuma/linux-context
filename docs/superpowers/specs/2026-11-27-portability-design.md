# Design — Phase 7: portability with a limited proof of concept

- Date: 2026-11-28
- Status: accepted (the user delegated the decisions; "move on to phase 7")
- Related: ROADMAP Phase 7, ADR-0004/0005, `docs/PLATFORM_SUPPORT.md`

## Goal

Do the research and build adapters for other compositors **without claiming support** without a real proof of concept. This machine does not have `sway`, `hyprland`, `gnome-shell`, `weston`, or Xvfb — only Plasma Wayland — so real validation in those environments is not possible here.

## Goals

- KWin-independent backends for Sway and Hyprland, using only documented local IPC.
- A GNOME backend that reports `Unsupported` with an explanation, without making up an API.
- Deterministic tests against local (fake) IPC servers for the implemented protocols.
- A compatibility matrix by compositor/version/capability with explicit evidence levels.
- No window-moving capability in a session that has not been validated.

## Non-goals

- Claiming support for GNOME/Sway/Hyprland without a real POC.
- Installing compositors, using sudo, starting VMs, or downloading external binaries.
- Changing the validated KWin backend or unrelated UI.

## Approaches

| Option | Decision |
|---|---|
| Read-only adapters + `unverified` matrix | **Chosen** — allows research and tests without fake compatibility |
| Port full capabilities by analogy with KWin | Rejected — moving windows without a real POC is unsafe |
| No new code until a real session exists | Rejected — leaves the roadmap with no concrete research |

## Documented APIs (checked in this session)

- **Sway/i3 IPC** (`https://i3wm.org/docs/ipc.html`): Unix socket in `$SWAYSOCK`; `i3-ipc` framing + uint32 length + uint32 type (little-endian); `GET_WORKSPACES=1`, `GET_OUTPUTS=3`, `GET_TREE=4`, `GET_VERSION=7`, `RUN_COMMAND=0`. The tree contains `id`, `name`, `type`, `rect`, `window_properties` (`class`, `instance`, `title`, `window_role`) and `output` through the workspace. No root.
- **Hyprland** (`docs/hyprctl.1.rst` in the official repo): `version`, `monitors`, `workspaces`, `clients` commands, `-j` option for JSON, `dispatch`; local socket under `$XDG_RUNTIME_DIR/hypr/$HYPRLAND_INSTANCE_SIGNATURE/`. The dispatch syntax changed to Lua expressions in the current version — compatibility with older versions is not assumed.

## Decisions

1. `SwayBackend`: `listWindows()` through `GET_TREE`, `listDisplays()` through `GET_OUTPUTS`, version through `GET_VERSION`. `captureLayout()` returns the observed metadata but `restoreLayout()` reports `Unsupported` (no POC of safe `RUN_COMMAND`). Capabilities declared by the backend: `EnumerateWindows` and `IdentifyDisplays` **only in the backend**; the global matrix stays empty until a real POC exists.
2. `HyprlandBackend`: `listWindows()` through `clients -j`, `listDisplays()` through `monitors -j`, version through `version -j`; restore is `Unsupported`. Same matrix rule.
3. `GnomeBackend`: `initialize()` and all operations return `Unsupported` with a message explaining that there is no documented API without a Shell extension; no arbitrary D-Bus attempt.
4. `CompositorBackends::capabilities()` keeps returning an empty set for all non-Plasma compositors; activation cannot use these backends without an explicit future decision.
5. Tests use a fake `QLocalServer` and realistic structured payloads; timeouts/cancellation and JSON validation are covered; no mock is presented as compositor evidence.
6. The matrix is documented with columns: compositor, observed version/API, capability, evidence level, next step for a POC. Every non-KWin row is `unverified`.

## Builder-check decisions

1. **Hyprland framing:** confirmed in `hyprctl/src/main.cpp` in the official repo — `AF_UNIX`/`SOCK_STREAM`, one command per connection, command sent as raw text with an options prefix (e.g. `j/clients`, `j/monitors`, `j/version`), response read until the server closes, error when it starts with `error:`. The fake IPC will follow this contract exactly.
2. **Investigation-only backends:** there is no factory or selection in `main.cpp`; the classes are independent and tested directly. `CompositorBackends::capabilities()` keeps an empty set for non-Plasma, so the UI keeps saying "to be validated".
3. **`captureLayout()`:** returns `Unsupported` with an explicit message and the observed metadata in `windows` as diagnostics; never `Supported`, because capture/restore was not proven. `listWindows` returns `Supported` only for the fields that the IPC actually provides.
4. **Version:** a new optional virtual `backendVersion()` on the port (default empty), without changing existing signatures; unreadable version => `initialize()` reports `Unavailable`, with no enumeration.
5. **Mapping:** Sway window IDs (`container.id`) and Hyprland IDs (`address`) are session-only, never persisted as a key; `resourceClass`/`resourceName` come from `window_properties.class`/`instance` (Sway) and `class` (Hyprland); `desktopFileName` stays empty when there is no real `.desktop`; `title` comes from `name`/`title`; `desktop` from the workspace; `outputName` from the output/workspace; `serialNumber` empty; `GET_WORKSPACES`/`workspaces -j` feed the `desktopCount` calculation.

## Security

- No shell commands; local sockets only, with a validated path and no `..`.
- IPC data is treated as untrusted: size, type, and length limits; IDs are converted to a stable string without trusting pointers as a persisted key.
- No window is moved; no capability is advertised to the UI without a POC.

## Verification

Unit tests with fake IPC, dev/release 19+ targets, clang-format/tidy/clazy/qmllint/validators; docs clearly separate "tested protocol" from "unvalidated compositor". No capture from another compositor will be claimed.
