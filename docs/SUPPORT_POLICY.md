# Support policy — Linux Context 0.1.0

## Principle

This is a technical preview. We only claim support for what was actually run and observed in this repository. Detecting a compositor is not the same as claiming support, and an investigation adapter is not a validated backend. No normal feature requires `sudo`, root privileges, or system-wide changes.

## Environments

| Environment | Status | Factual basis |
|---|---|---|
| Arch / CachyOS + KDE Plasma 6 **Wayland** + KWin 6.8.3 | **Validated** | Real session with 1 physical screen (`eDP-1`, 1920x1080, scale 1); `org.linuxcontext.kwin.v3` script installed per user; close→reopen→restore cycle with stable titles and multi-monitor topology (`unit-tested`, Phase 16). An isolated `--virtual --output-count 2` KWin run was used only for multi-output investigation — **not** evidence of two physical monitors. |
| Qt 6.12.1 / KF6 6.32.0 / GCC 16.2.1 / CMake 4.5.1 / Ninja 1.13.2 | **Validated** (build/test versions in this environment) | `cmake --preset dev`/`release`, `ctest --preset dev` 22/22, validators, and static analysis; evidence in `docs/TESTING.md` and `docs/DEPENDENCIES.md`. |
| KDE Plasma / X11 | **to validate** | Detectable (`PlasmaX11`), empty capability matrix; no X11 session was exercised. XWayland is only a comparison, never a basis for saying it works. |
| GNOME / Wayland | **to validate** | `gnome-unsupported` adapter: every operation returns `Unsupported`; no Shell extension, no D-Bus, and no real GNOME session. |
| Sway / i3 and Hyprland | **to validate** | Read-only investigation adapters, driven by documented IPC and tested against a fake server (`unit-tested`); no window movement, no factory, and no real-session proof of concept. Window IDs are session-only. |
| Other wlroots compositors / `Unknown` | **to validate** | Not detected reliably; the app stays usable, but with no window operations. |

## Plasma Wayland capabilities still to validate

Even in the validated environment, the following scenarios have no run evidence and are **not** guaranteed support: two physical monitors, mixed scaling, numeric screen-order changes, disconnect/reconnect, and a non-empty output serial; `listDisplays` and profile restore with two physical monitors (on a single physical screen, Phase 9 Task 7, there is `actual compositor verification`); GTK/XWayland/transient windows with profiles; real switching between multiple desktops; UI status labels, `Timer` re-entry with an interval under 60 s, and `Weak`/`Probable` in a real session; plugin execution and native-code loading; cross-process shortcut conflict on two physical monitors (observed in virtual KWin in Phase 10 Task 8); kcm changes in Plasma while the app is running; menu in dark theme or at 150% scaling; Flatpak, GitHub Actions, artifact signing, customization, and other distributions. Automatic firing of `SessionStart`, `FileAppeared`, and `Timer` was verified in the real app on Plasma Wayland (Phase 10 Task 7). See `docs/capability-matrix.md` for the four evidence levels (`unit-tested`, `simulated backend`, `actual compositor verification`, `unverified`) line by line.

When a capability is not available, the app fails explicitly (`Unsupported`, `Unavailable`, `PermissionRequired`, or `Failed`) instead of faking success. There is no guaranteed support for unvalidated compositors: the best you get is a clear message and the features that do not depend on windows keep working.

## Bug channel

Open an issue at **https://github.com/NyaPuma/linux-context/issues** (address derived from the repository's real `origin` remote). There is no private channel, service desk, account, or required telemetry; no data is sent automatically.

### How to report

Include:

1. App version (`0.1.0`) and system details (`cat /etc/os-release`), Qt/KF6 and KWin (`LC_ALL=C pacman -Qi qt6-base kirigami`, `kwin_wayland --version` — on this machine it returns `kwin 6.8.3`; `kwin_x11` is not available).
2. Session and compositor: `echo "$XDG_SESSION_TYPE"`, `echo "$XDG_CURRENT_DESKTOP"`, `echo "$WAYLAND_DISPLAY"`, and the text shown in **Capacidades do compositor** (including **Backend: %1 — %2**, **Compositor detectado: %1**, and the backend message). Use the **Actualizar** button before reporting.
3. Steps to reproduce, what you expected, and what happened, with the exact message from the UI or terminal. For automations, include the trigger type and the state in **Gatilhos registados** / **Histórico de execuções**.
4. Local logs, if relevant: output from `journalctl --user -b`, the app's standard output, and, when useful, Qt categories such as `QT_LOGGING_RULES="linuxcontext.automation.debug=true"`.
5. Screenshots, if they help. **Always remove secrets, tokens, and personal paths** before posting the issue.

Logs stay on your computer and are only shared if you choose to attach them: there is no automatic collection and no remote service.

## Identity and publication

`Linux Context` is a working name. The ID `org.linuxcontext.LinuxContext`, the domain `linuxcontext.org`, and the developer identity in the AppStream metadata are **provisional/blocked** until the domain, trademark, and name-collision checks are confirmed. Until then, formal publication is blocked; do not assume the identity is settled. Flatpak, customization, and artifact signing were not run either — they are not presented as supported.
