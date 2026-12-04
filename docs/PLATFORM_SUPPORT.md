# Linux platform support

## Strategy

Linux is the only target platform, but there is no universal Wayland window-management API. The app should have an independent core and compositor-specific adapters.

| Environment | Priority | Approach | Status |
|---|---:|---|---|
| KDE Plasma 6 / Wayland | 1 | KWin Script + `org.linuxcontext.kwin.v3` protocol + session D-Bus | Backend validated in a real session; multi-monitor topology modeled in code (`unit-tested`); physical multi-monitor validation `unverified` on this host; capabilities in `docs/capability-matrix.md` |
| KDE Plasma / X11 | 2 | Existing KDE/X11 APIs, if justified | Detectable; no validated backend (to validate) |
| GNOME / Wayland | 3 | GNOME extension and supported APIs/portals | Detectable; `Unsupported` adapter; no proof of concept (to validate) |
| Sway | 4 | Sway IPC (i3-ipc) | Detectable; backend integrated with A1 policy/POC-gated (`unit-tested` with fake IPC). **No production capability announced** and no real POC (to validate). |
| Hyprland | 4 | Hyprland IPC/socket | Detectable; backend integrated with A1 policy/POC-gated (`unit-tested` with fake IPC). **No production capability announced** and no real POC (to validate). |
| Other wlroots | 5 | Only when there is a supportable interface | Not detected reliably (`Unknown`) |

## Local detection and honest matrix

`DesktopEnvironment::detect()` (`src/infrastructure/desktop_environment.h`) uses only local environment variables: no external commands, no remote access, and no root privileges. Compositor-specific signals take precedence over the declared name, because Sway and Hyprland do not always publish a canonical `XDG_CURRENT_DESKTOP`. `XDG_SESSION_TYPE` wins when it is `wayland` or `x11`: `WAYLAND_DISPLAY` is checked only if the session is not recognized, so a leftover socket does not become a fake Wayland session.

| `Compositor` | Detection signals | Validated backend |
|---|---|---|
| `PlasmaWayland` | `XDG_CURRENT_DESKTOP` contains `KDE`/`plasma` and session is `wayland` (with `WAYLAND_DISPLAY`) | Yes (KWin 6.8.3) |
| `PlasmaX11` | `KDE`/`plasma` with `XDG_SESSION_TYPE=x11`, even with a leftover `WAYLAND_DISPLAY` | No |
| `GnomeWayland` | `XDG_CURRENT_DESKTOP` contains `GNOME` and session is `wayland` | No |
| `Sway` | `SWAYSOCK` or `XDG_CURRENT_DESKTOP` contains `sway` | No |
| `Hyprland` | `HYPRLAND_INSTANCE_SIGNATURE` or `XDG_CURRENT_DESKTOP` contains `hyprland` | No |
| `Unknown` | No usable signal: the app does not guess the compositor | No |

`CompositorBackends::capabilities()` returns the five capabilities only for `PlasmaWayland`. For every other value it returns an empty set: the UI shows the detected compositor and the message "sem backend validado — capacidades por validar", without starting any window action. Detecting a compositor is not the same as claiming support. Decision in `docs/decisions/ADR-0005-portability.md`.

## Backend interface

The interface is implemented in `src/domain/ports/window_manager_backend.h` (no KWin types):

```cpp
enum class Capability {
    EnumerateWindows, MoveResizeWindows, SwitchVirtualDesktop,
    MoveWindowBetweenDesktops, IdentifyDisplays
};
enum class CapabilityStatus { Supported, Unsupported, Unavailable, PermissionRequired, Failed };

class WindowManagerBackend {
public:
    virtual ~WindowManagerBackend() = default;
    virtual QString backendId() const = 0;
    virtual QSet<Capability> capabilities() const = 0;
    virtual void listWindows(std::function<void(BackendResult)> callback) = 0;
    virtual void captureLayout(std::function<void(BackendResult)> callback) = 0;
    virtual void restoreLayout(const WindowLayout&,
                               std::function<void(BackendResult)> callback) = 0;
};
```

`BackendResult` contains `status`, `message`, and windows. Missing capability, wrong version, missing window, non-movable window, and timeout are explicit; success is never faked. The contract and decision are in `docs/decisions/ADR-0004-window-backend.md`.

## Wayland

Do not assume the app can list or position other apps' windows in an arbitrary way. The compositor's security policy is intentional. Use the documented mechanisms of the compositor and XDG Desktop Portals.

## KDE Plasma

KWin provides a scripting API for window manipulation. The backend uses a small, versioned script (`org.linuxcontext.kwin.v3`), installed per user in `$XDG_DATA_HOME/kwin/scripts/linux-context/` and loaded through `org.kde.kwin.Scripting`. The script validates `protocol`, `version`, `id`, and payloads, uses only `callDBus` and the documented API, and does not run external commands. The app exposes the D-Bus agent only on the session bus.

v2 publishes per-window identity attributes and `windowAdded`/`windowRemoved` events on a state channel separate from results. Restore uses persistent selectors and a global one-to-one assignment, and refuses to move windows with a weak or ambiguous match. The agent checks the caller UID and limits payloads to 64 KiB; see `docs/decisions/ADR-0006-window-identity.md`, `docs/decisions/ADR-0007-instance-and-hardening.md`, and `docs/capability-matrix.md`.

**Phase 4 (profiles and rules) / Phase 16 (topology):** the protocol includes `listDisplays` (v3: `{name, serialNumber, width, height, scale, desktopCount, x, y, hasLogicalOrigin}`), where `desktopCount` comes from `workspace.desktops.length`. Profiles belong to the workspace (`layout_profiles`) and user rules use exact match; compatibility fails closed and activation auto-selects a compatible profile with no dialog. Phase 16 adds full multi-monitor topology, migration 8, schema 5, transactional capture, logical-origin delta remap, and UI with all monitors (`unit-tested`). On 2026-11-29 (Phase 9, Task 7), `listDisplays` and profile restore gained evidence on real KWin, **but only on one physical screen** (`eDP-1`, empty serial, scale 1, 5 rules). Two physical monitors, mixed scaling, non-empty `outputSerial`, GTK/XWayland/transient windows with profiles, and real desktop/topology switching remain `unverified`. Decisions and limits in ADR-0008, ADR-0012, and ADR-0016.

**Phase 5 (automation):** variables/conditions, triggers, permissions, and repeat use only local Qt (`QFileSystemWatcher`, `QTimer`, SQLite), with no new compositor capability. `SessionStart` registers all active automations with valid consent across all workspaces — there is no active workspace and no compositor-session filter. `FileAppeared` watches the parent folder, filters by file name, canonicalizes symlinks, and requires an absolute path inside `$HOME`/the app data folder; if the folder is missing, it reports `trigger path unavailable` and does not install a watcher. The editor and the "Repetir" button were exercised on real Plasma Wayland in the `p5-automation-*.png` screenshots (taken in Task 4), but **no automatic trigger was observed firing in the compositor**; the engine and dispatcher are `unit-tested` (17/17 targets in dev and release). `setDesktop` still has no desktop backend and fails explicitly. There are no global shortcuts and no plugin execution in this phase (see Phase 6 below). Decisions and limits in `docs/decisions/ADR-0009-automation-completion.md`.

**Phase 6 (global shortcuts, quick actions, and plugins):** global shortcuts use `KF6::GlobalAccel` and therefore KDE session's `kglobalacceld` — there is no custom daemon and no claimed behavior on other environments. They depend on explicit user registration in Preferences; there is no default shortcut, conflicts with other apps are rejected (not stolen), and activation goes through the existing confirmation dialog. Save is verified by read-back (`KGlobalAccel::shortcut`) and persistence is `unit-tested` with the `kglobalacceld` daemon running (no Plasma Wayland session), using the same `applicationName`; without the service, the case is `QSKIP`. A real cross-process conflict and kcm changes in real time were not verified (`unverified`). The quick-actions menu is compositor-independent and was exercised in real Wayland (`task2-*.png`); dark theme, 150% scaling, and arrow navigation inside the menu were not exercised. Plugins remain declarative: no code is executed. Decisions and limits in `docs/decisions/ADR-0010-extensibility.md`.

**Concrete limits:** the agent name is unique per session. Because of the single-instance policy, a second instance calls `org.linuxcontext.App.Raise()`, brings the first window to the front, and exits with code 0 without registering `org.linuxcontext.Agent` or showing "Backend indisponível". The guaranteed effect is signal + `show`/`raise`; KWin may refuse focus changes because of focus-stealing prevention, which is not claimed as support (ADR-0007). GTK/XWayland/transient windows were not validated. None of this is advertised as support.

**Multi-monitor:** it was exercised on an **isolated virtual KWin 6.8.3 with two screens** (`Virtual-0`/`Virtual-1`, 1280x800, scale 1) — real compositor and v2 script, with real windows. The backend became ready, `workspace.screens` returned both screens, and the script resolved moves by `output.name` even when coordinates pointed at the other screen; a target with a missing name returned `unavailable` without moving windows; `kscreen-doctor` swapped the two screens' positions in the isolated session and a new move by name still respected `outputName`. The `output.serialNumber` field was empty on virtual screens. This **is not** evidence of two physical monitors, mixed scaling, changed numeric screen order, or disconnect — those scenarios are still to validate. Evidence and the distinction between the four levels — `unit-tested`, `simulated backend`, `actual compositor verification`, and `unverified` — are in `docs/decisions/ADR-0007-instance-and-hardening.md`, `docs/capability-matrix.md`, and `docs/evidence/p32-two-output-kwin-virtual.md`. The real one-physical-screen cycle is in `docs/INTEGRATION_PROCEDURE.md`; physical monitors in a two-screen setup remain `unverified`.

## GNOME and wlroots

Each adapter must go through an investigation and proof-of-concept phase. Do not add nominal support just because the compositor exposes some IPC: demonstrate the use cases defined by the product and publish a compatibility matrix by version.

## Phase 7 — investigation adapters (no claimed support)

| Environment | What exists now | What does **not** exist |
|---|---|---|
| Hyprland | Reads the local socket under `$XDG_RUNTIME_DIR/hypr/$HYPRLAND_INSTANCE_SIGNATURE/` with `j/version`, `j/clients`, `j/monitors`, `j/workspaces`; fail-closed parsing. Phase 15 added safe transport, typed `dispatch hl.dsp.*` builder, POC-gated send, and C1 restore, but **no production capabilities announced** (A1). | Real Hyprland session, real POC, capture/restore validated on a real compositor, production capabilities announced |
| GNOME | `gnome-unsupported` adapter: every operation returns `Unsupported` with an explanation; no `QtDBus` and no async calls | No Shell extension, no observed D-Bus spying, no real GNOME session |

Primary sources **confirmed in this session (2026-11-28)**: i3/IPC at <https://i3wm.org/docs/ipc.html>; Hyprland at <https://raw.githubusercontent.com/hyprwm/Hyprland/main/hyprctl/src/main.cpp> and <https://raw.githubusercontent.com/hyprwm/Hyprland/main/docs/hyprctl.1.rst>. Hyprland writes now use typed `dispatch` through `HyprlandCommandBuilder` (only confirmed forms); without a real-compositor POC, capabilities stay disabled.

Hyprland, Sway (no real POC), and GNOME remain with no production capabilities announced; the app keeps showing "sem backend validado — capacidades por validar" when there is no validated policy.

## Phase 14 — Sway backend (POC-gated, A1/B1/C1)

Sway moved from read-only investigation to a POC-gated integration, **without claiming full support**. `main.cpp` selects `SwayBackend` when the detected compositor is `Sway`; A1 policy in `CompositorBackends` keeps **no production capabilities announced** until there is a real POC with evidence. The backend includes fail-closed parsing, B1 identity (`app_id` primary; XWayland via `window_properties.class/instance`; `con_id`/PID never persisted), typed `SwayCommandBuilder` with no shell/arbitrary payload, and POC-gated capture/restore with C1 all-or-nothing preflight before the first `RUN_COMMAND` (failure after send is reported as partial, with no rollback).

Evidence: `unit-tested` with fake IPC (`tst_sway_backend`, `tst_compositor_backends`, relevant `activation-service`/`window-protocol`). **Real Sway compositor: `unverified` on this machine** (`SWAYSOCK` missing, `sway`/`swaymsg` not installed; see `docs/evidence/phase14-sway-environment.md` and `docs/evidence/phase14-sway-backend.md`). Decision in `docs/decisions/ADR-0014-sway-backend.md`. The next phase should only announce capabilities after a real POC per compositor.

## Phase 15 — Hyprland backend (POC-gated, A1/B1/C1)

Hyprland backend implemented and unit-tested; production capabilities disabled; real-compositor validation `unverified`.

Hyprland moved from read-only investigation to a POC-gated integration, **without claiming full support**. `main.cpp` selects `HyprlandBackend` when the detected compositor is `Hyprland`; A1 policy in `CompositorBackends` keeps **no production capabilities announced** until there is a real POC with evidence. The backend includes safe transport (`.socket.sock`, never `.socket2.sock`, one command per connection, 1500 ms timeout, 4 MiB payload), fail-closed parsing, B1 identity (`address`/PID/monitor index never persisted as identity), typed `HyprlandCommandBuilder` with no shell/`exec_cmd`/`exec_raw`/`keyword`/arbitrary Lua, and POC-gated capture/restore with C1 all-or-nothing preflight before the first dispatch (failure after send is reported as partial, with no rollback).

Explicit constraints: POC dispatch/capture/restore require documented version >= 0.57.0 (below that, `Unsupported`); monitor serial is never invented (`serialNumber` empty); monitor/workspace names with spaces are rejected by the `[A-Za-z0-9_.:-]` allowlist. The `setWritePocEnabledForTests` seam exists only in tests; fake IPC is not real-compositor proof.

Evidence: `unit-tested` with fake IPC (`tst_hyprland_backend`, `tst_compositor_backends`, affected targets). **Real Hyprland compositor: `unverified` on this machine** (`HYPRLAND_INSTANCE_SIGNATURE` missing, `hyprland`/`hyprctl` not installed; see `docs/evidence/phase15-hyprland-backend.md`). Decision in `docs/decisions/ADR-0015-hyprland-backend.md`. The next phase should only announce capabilities after a real POC per compositor.
