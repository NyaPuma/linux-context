# Development tools and MCP

The selection is based on the maturity of the Qt/KDE ecosystem and the quality of C++/QML tools, not on the programmer's previous experience.

## 1. Main stack

### Qt 6 + QML + Kirigami

- Qt Quick/QML for a declarative, customizable UI.
- Qt Quick Controls for controls, dialogs, and accessibility.
- Kirigami for navigation, pages, adaptive patterns, and KDE integration.
- Qt SQL/SQLite for local storage.
- Qt D-Bus for communication with desktop services.

Do not use Qt Widgets as the main UI technology. It is great for classic desktop apps, but Qt Quick/QML is a better fit for a modern, dynamic, configurable interface. Widgets are still available if a classic component truly justifies it.

### C++20

Initial choice for the core. Qt/KDE integration is direct, with no binding layer. Rust can be reconsidered for isolated components in the future if there is a concrete need.

As of 2026-11-26, Qt Bridge for Rust was in Technology Preview. CXX-Qt is an option maintained for C++/Rust interop, but it adds an extra layer. For this KDE-first app, the most predictable path is native C++/Qt.

### Build and dependencies

- CMake 3.25 or newer: build system and Qt/KDE integration.
- Ninja: fast build execution.
- ECM (Extra CMake Modules): KDE build macros and conventions.
- CMake Presets: reproducible Debug and Release configurations.

## 2. Recommended IDE: Qt Creator

This is the first choice for this project because it understands CMake, C++, Qt, and QML projects and provides specialized debugging and profiling. Qt Creator 21 was released on 2026-11-23 and started shipping MCP integration enabled by default, with Bearer auth by default.

Confirm the installed version with `qtcreator --version`. On Arch, the stable repo version may still lag behind release 21; in that case, use the available IDE without MCP or get Linux 21 through Qt's official channels. Do not mix testing packages into a stable system without checking compatibility.

Enable/check the built-in MCP when the installed version supports it (Qt Creator 21 or later):

1. Open Preferences → AI → Qt Creator MCP Server.
2. Enable the server.
3. Keep the listen address on `127.0.0.1`/localhost.
4. Enable token authentication.
5. Expose only the tool groups you need: project/build, C++ navigation, diagnostics, and debugging.
6. Enable UI tools only when you actually need to test Qt Creator itself.

**Important limit:** Qt Creator MCP UI tools are meant to drive the Qt Creator UI. They are not, by themselves, a universal end-to-end testing solution for the Linux Context app.

If the distro version does not yet provide Qt Creator 21 or the MCP extension, use the IDE normally and keep the Qt Documentation MCP active. Development should not be blocked because of the IDE MCP.

## 3. Official Qt documentation MCP

This is the priority MCP. Qt provides a remote service with search and structured reading of the official Qt docs, including API references and guides.

For OpenCode:

```bash
opencode mcp add --url https://qt-docs-mcp.qt.io/mcp qt-docs
opencode mcp list
```

Then open OpenCode in the repository and confirm that `qt-docs` shows up as connected. The official command configures the remote endpoint; there is no need to invent a local server.

Use this MCP to:

- look up Qt 6 APIs and exact signatures;
- find official Qt Quick/QML examples;
- confirm properties, signals, slots, and component behavior;
- check Qt Test, Qt Quick Test, Qt DBus, and Qt SQL;
- avoid old Qt 5 examples.

The official MCP is focused on Qt. For KDE/KWin APIs, keep using the official KDE sources listed in `REFERENCES.md`.

## 4. Official Qt agent skills

Check the Qt team repository:

`https://github.com/TheQtCompanyRnD/agent-skills`

Especially useful skills:

- `qt-cpp-docs` and `qt-cpp-review`;
- `qt-qml` and `qt-qml-docs`;
- `qt-qml-review`;
- `qt-qml-test` and `qt-qml-test-run`;
- `qt-qml-profiler`;
- `qt-ui-design`;
- `qt-cmake-project`.

Check skill compatibility with your agent version before installing them. Do not blindly copy rules meant for another IDE/agent.

## 5. LSP, analysis, and formatting

| Tool | Use |
|---|---|
| `clangd` | C++ LSP: navigation, references, diagnostics, and refactoring |
| `qmlls` | QML language server, when provided by the installed Qt package |
| `qmllint` | Static QML diagnostics |
| `qmlformat` | Consistent QML formatting |
| `clang-format` | C++ formatting |
| `clang-tidy` | C++ static analysis |
| `clazy` | Qt-specific static analyzer |
| `cppcheck` | Extra static analysis |
| `gdb` | Native debugging |
| `heaptrack` | Allocation and memory analysis |
| `perf` | CPU and system profiling |

Do not run every analyzer on every keystroke. Use clangd during development, clang-format before commits, and heavier analysis in CI or before releases.

## 6. Tests

- Qt Test for C++ units and service integration.
- Qt Quick Test for QML components and logic.
- CTest as the test runner/aggregator.
- Integration tests in a real KDE Plasma Wayland session for KWin operations.
- Logs and screenshots for visual regression checks.

Do not use Playwright as the main tool for desktop QML: it is great for web apps, but it does not directly drive a native Qt Quick window.

## 7. Extra MCPs

Keep the list short. Recommendations:

- Qt Documentation MCP: required/recommended for Qt APIs.
- Qt Creator MCP: recommended if the installed version supports it.
- GitHub MCP: useful for issues, pull requests, releases, and repo review.
- Context7: keep as a general tool for external dependencies; do not duplicate Qt lookups when the official MCP already covers them.

An MCP increases the amount of tools/context available to the model. Only enable what you need for the current task.

## 8. Install on Arch/CachyOS

Separating required build dependencies from optional tools keeps a temporary IDE package issue from blocking the toolchain you need to build.

Build dependencies:

```bash
sudo pacman -S --needed \
  base-devel cmake ninja git extra-cmake-modules \
  qt6-base qt6-declarative qt6-tools \
  kirigami ki18n kcoreaddons kiconthemes qqc2-desktop-style
```

Extra tools:

```bash
sudo pacman -S --needed clang clang-tools-extra clazy cppcheck gdb
sudo pacman -S --needed qtcreator
```

In the install log used for this review, the CachyOS repo tried to install Qt Creator 20.0.2, while the MCP integration described above needs Qt Creator 21 or later. Do not assume that installing `qtcreator` from the repo gives you MCP. Always confirm with `qtcreator --version`.

If `pacman` returns `404 Not Found`, run `sudo cachyos-rate-mirrors` and `sudo pacman -Syu`, as described in the [official CachyOS FAQ](https://wiki.cachyos.org/cachyos_basic/faq/).

Confirm package names and versions in the distro repos before installing. `heaptrack` and `perf` can be installed separately when needed.
