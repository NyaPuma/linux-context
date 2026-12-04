# ADR-0001 — Technology stack

- Status: accepted for the prototype
- Date: 2026-11-26

## Context

This is a Linux-only product that depends on deep integration with Plasma, KWin, Wayland, D-Bus, and KDE APIs. The UI also needs to support meaningful customization without bringing in a web runtime.

## Decision

- C++20 for native code.
- Qt 6 Quick/QML for the UI.
- Kirigami and KDE Frameworks 6 for KDE integration and components.
- CMake + ECM + Ninja for builds.
- SQLite through Qt SQL for user data.
- Qt Test, Qt Quick Test, and CTest for tests.

## Alternatives considered

- Slint: a good cross-platform option, but less integrated with the KDE ecosystem.
- Tauri/Electron: good options for web-based apps, but they add a web runtime and an extra layer of native integration.
- GTK4/libadwaita: an excellent Linux stack, especially on GNOME, but less aligned with the first KDE/KWin integration.
- Rust with Qt bindings: technically possible, but it adds an interoperability layer without enough benefit for the first MVP.

## Consequences

- Better direct access to Qt/KDE APIs and official tooling.
- QML makes visual customization and reusable components easier.
- C++ requires discipline around memory, ownership, and static analysis.
- The UI ends up more aligned with KDE; other environments should be tested and may need adjustments.
