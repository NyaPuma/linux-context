# Linux Context

Linux Context is a local-first Linux app for saving and restoring work contexts.

A "context" is a set of things you use together: apps, files/folders, URLs, window layout, and optional automations. The goal is to switch tasks without setting everything up by hand.

> **Status:** technical preview (`0.1.0`). The core app works, but some desktop features depend on the compositor and are only validated in specific environments.

## What it does

- Create and manage local work contexts (save, edit, duplicate, search, favorite, delete).
- Add launch actions (`.desktop` apps, files/folders, URLs) with a command preview before running.
- Import/export contexts as versioned JSON (schema 5, accepts 1–5).
- Capture and restore window layouts on supported environments, with preview/confirmation and fail-closed matching (it does not move ambiguous windows).
- Run local automations (manual/session/file/timer triggers, conditions, variables, permissions, run history).
- Load declarative plugin manifests (no plugin code is executed).

## What it does not do

- No account, cloud sync, telemetry, or remote service.
- No `sudo`/root for normal features.
- No native plugin code loading.
- No validated window control outside the environments listed in the docs.

## Support status (short)

- **Plasma Wayland / KWin 6:** main target. The real close → reopen → restore cycle was verified on one physical screen. Two physical monitors, mixed scaling, and some GTK/XWayland cases are still unverified.
- **Sway / Hyprland:** backends exist and are unit-tested, but production capabilities stay disabled until a real proof of concept is captured.
- **GNOME / other compositors:** not supported for window control right now.

For the exact capability and evidence levels, see `docs/capability-matrix.md`, `docs/TESTING.md`, and `docs/ROADMAP.md`.

## Build (Arch Linux / CachyOS)

Install build dependencies:

```bash
sudo pacman -S --needed \
  base-devel cmake ninja git extra-cmake-modules \
  qt6-base qt6-declarative qt6-tools \
  kirigami ki18n kcoreaddons kiconthemes kglobalaccel qqc2-desktop-style
```

Optional dev tools:

```bash
sudo pacman -S --needed clang clang-tools-extra clazy cppcheck gdb
# Optional IDE; the repo version may not include the Qt Creator 21 MCP.
sudo pacman -S --needed qtcreator
```

Build and test:

```bash
cmake --preset dev && \
  cmake --build --preset dev && \
  ctest --preset dev
```

Run:

```bash
./build/dev/src/linux-context
```

Optional local install:

```bash
cmake --install build/dev --prefix "$HOME/.local"
```

If `pacman` returns `404 Not Found`, your local database and mirrors may be out of sync. Update mirrors and the system first (CachyOS: `sudo cachyos-rate-mirrors && sudo pacman -Syu`), then retry. Avoid partial upgrades.

## Project layout

```text
.
├── docs/                       # Product, architecture, ADRs, testing, evidence
├── examples/plugins/           # Declarative plugin manifest examples
├── flatpak/                    # Flatpak manifest (skeleton, not validated)
├── icons/                      # App icon
├── po/                         # Translation template (POT)
├── src/
│   ├── domain/                 # Core entities (no UI deps)
│   ├── application/            # Use cases / services
│   ├── infrastructure/         # SQLite, D-Bus, compositor backends
│   ├── presentation/           # Qt models exposed to QML
│   ├── qml/                    # Kirigami UI
│   └── main.cpp
├── tests/                      # C++ and QML tests (CTest)
├── tools/plugin_tool.cpp       # Manifest validation/generation CLI
├── AGENTS.md                   # Rules for coding agents
├── CMakeLists.txt
├── CMakePresets.json
└── LICENSE
```

## Documentation

Start here:

- `docs/USER_GUIDE.md` — how to use the app and its limits.
- `docs/PRODUCT_SPEC.md` — problem, scope, and acceptance criteria.
- `docs/ARCHITECTURE.md` — layers and integrations.
- `docs/ROADMAP.md` — what is done and what is still open.
- `docs/TESTING.md` — tests and real-session evidence.
- `docs/RELEASE_NOTES.md` — 0.1.0 preview notes.
- `docs/SECURITY.md` / `docs/SECURITY_AUDIT.md` — security model and audit.
- `docs/PLUGIN_DEVELOPMENT.md` — plugin manifest format and CLI.
- `docs/decisions/` — architecture decisions (ADRs).

## Contributing

See `CONTRIBUTING.md`. The project is local-first, Linux-first, and safety-first: no telemetry, no root, and no fake "supported" claims for unverified compositor features.

## License

MIT. See `LICENSE` and `NOTICE.md`.
