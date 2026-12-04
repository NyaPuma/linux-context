# ADR-0004 — KWin backend with a versioned protocol and explicit capabilities

- Status: accepted
- Date: 2026-11-26
- Related: ADR-0002, `docs/capability-matrix.md`, `docs/PLATFORM_SUPPORT.md`

## Context

ADR-0002 chose KDE Plasma 6/Wayland as the first backend. Wayland does not let an external app list or position arbitrary windows. The documented KWin Scripting API offers `callDBus` for async communication, but it does not document registering a D-Bus service from the script. We needed a stable contract that would not pretend an operation succeeded when the compositor refused it.

## Decision

1. Keep a `WindowManagerBackend` port in the domain, with no KWin/Qt DBus types: `backendId()`, `capabilities()`, `listWindows`, `captureLayout`, and `restoreLayout`, all async and returning `BackendResult { status, message, windows }`.
2. Use a versioned local protocol, `org.linuxcontext.kwin.v1` (version 1), over the session bus. The app registers `org.linuxcontext.Agent` (`/linuxcontext`, `org.linuxcontext.Agent1`) with `NextCommand`, `PushState`, and `PushResult`; the script polls with `QTimer` (KWin `ScriptTimer`) and publishes results with `callDBus`.
3. Install the script per user at `$XDG_DATA_HOME/kwin/scripts/linux-context/`, from resources bundled into the executable. No global install, no root, and no external command.
4. Always report one of `Supported`, `Unsupported`, `Unavailable`, `PermissionRequired`, or `Failed`. Timeouts (3 s), a wrong version, a missing window, or a window that cannot be moved produce `Failed`/`Unsupported` with a message; never a fake `Supported`.
5. The script uses only the documented KWin 6 API and validates `protocol`, `version`, `id`, and payloads.

## Alternatives considered

- Call `org.kde.KWin` D-Bus methods directly (`setCurrentDesktop`, `queryWindowInfo`): not enough coverage for geometry/stable IDs, and it does not allow moving windows by ID.
- Expose a D-Bus service from the script: not documented in the KWin 6 API; rejected.
- Open Wayland/X11 escape hatches or run external commands: rejected by the security policy.

## Consequences

- The core stays independent from the compositor; other backends can implement the same port.
- The agent lives only on the user's session bus; there is no remote access.
- Capabilities are checked before each operation, and results include explicit reasons.
- On shutdown, `unloadScript` uses the same full path passed to `loadScript` as `pluginName` (the short name `linux-context` does not identify the script to KWin), and the result is checked with `isScriptLoaded`; failures are warned about instead of being silently ignored.
- Capture is an approximation: frame geometry, screen, and desktop by index, with limitations described in the capability matrix. Topology/scale changes are not reconciled automatically.
- GNOME/wlroots support is still not implemented and is not claimed by this ADR.

## Real session verification

On 2026-11-26, with KWin 6.8.3 / Qt 6.12.1 on Plasma Wayland: the agent was registered and introspected with `busctl --user`, the script was loaded through `org.kde.kwin.Scripting`, 2 real windows were listed with `internalId` values, a `move` with the same geometry returned `ok`, `switchDesktop(0, current screen)` returned `ok`, and a restore with a non-existent ID returned `Failed` with the ID in the message. The script was unloaded and the service was unregistered at the end. See the Task 6 report for details.
