# ADR-0005 — Local compositor detection and an honest capability matrix

- Status: accepted
- Date: 2026-11-26
- Related: ADR-0002, ADR-0004, `docs/PLATFORM_SUPPORT.md`, `docs/capability-matrix.md`

## Context

ADR-0004 validated a backend for Plasma Wayland. Wayland does not offer a universal API to list or position windows from other apps, and the presence of an IPC mechanism in a compositor does not prove the product's use cases. Without explicit detection, the app could show the KWin backend state in a GNOME/Sway/Hyprland session and make it look like there was support that did not actually exist.

## Decision

1. `DesktopEnvironment::detect()` returns `Compositor { PlasmaWayland, PlasmaX11, GnomeWayland, Sway, Hyprland, Unknown }` and reads **only** local environment variables: `HYPRLAND_INSTANCE_SIGNATURE`, `SWAYSOCK`, `XDG_CURRENT_DESKTOP`, `XDG_SESSION_TYPE`, and `WAYLAND_DISPLAY`. Compositor-specific signals take priority over the declared desktop name; if there is no usable signal, it returns `Unknown` instead of guessing.
2. `CompositorBackends::capabilities(Compositor)` is an explicit matrix: only `PlasmaWayland` gets the five capabilities from ADR-0004. `PlasmaX11`, `GnomeWayland`, `Sway`, `Hyprland`, and `Unknown` get an empty set until there is a proof of concept and a published capability matrix.
3. No window action (`listWindows`, `captureLayout`, `restoreLayout`) is started without a validated backend. `ActivationService` uses the matrix to block probing and cross-checks the capabilities reported by the backend against the matrix; the UI shows the detected compositor and "no validated backend — capabilities not yet verified".
4. Detection does not mean support: GNOME, Sway, and Hyprland are not reported as supported in this version. The docs clearly separate "detectable" from "validated in a real session".
5. No dependencies, external commands, remote access, root, or D-Bus calls are added to detection.

## Alternatives considered

- Detect by compositor D-Bus service names: not reliable in every case and would require service probing; rejected for detection (probing the validated backend still happens for KWin, ADR-0004).
- Rely only on `XDG_CURRENT_DESKTOP`: Sway and Hyprland may not publish a canonical value; rejected.
- Advertise capabilities by "family" (wlroots, for example): that would imply shared support that was never proven across compositors; rejected.
- Hardcode the compositor in the UI: that blocks portability and hides the real state; rejected.

## Consequences

- The core stays independent from the compositor; adding a backend requires a proof of concept, a documented capability matrix, tests, and a roadmap update — detecting the name is not enough.
- Sessions without usable environment variables become `Unknown` and get the same honest message as compositors that are not yet validated.
- Detection reflects the environment at startup: changing the session requires restarting the app.
- No window capabilities are offered outside the validated KWin backend.

## Verification

`tests/tst_desktop_environment.cpp` covers simulated combinations of the five variables, the priority of compositor-specific signals, and the empty matrix for compositors without a proof of concept. On 2026-11-26, in a real session (`XDG_SESSION_TYPE=wayland`, `XDG_CURRENT_DESKTOP=KDE`, `WAYLAND_DISPLAY=wayland-1`), `detect()` returned `PlasmaWayland`; the UI showed "Backend kwin-wayland ready" and the five capabilities. With `XDG_CURRENT_DESKTOP=GNOME` simulated, it showed "Compositor GNOME / Wayland detected; no validated backend — capabilities not yet verified" and no window capabilities.
