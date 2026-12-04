# Technical references

Official or primary sources checked on 2026-11-26. Confirm versions and availability before making decisions that depend on a specific release.

## Qt

- Qt 6.12 documentation: https://doc.qt.io/qt-6/
- Qt Quick: https://doc.qt.io/qt-6/qtquick-index.html
- Qt UI technologies (Quick vs Widgets): https://doc.qt.io/qt-6/topics-ui.html
- Qt CMake manual: https://doc.qt.io/qt-6/cmake-manual.html
- Qt testing and debugging: https://doc.qt.io/qt-6/testing-and-debugging.html
- Qt Quick Test: https://doc.qt.io/qt-6/qtquicktest-index.html
- Official Qt Documentation MCP announcement: https://www.qt.io/blog/introducing-the-mcp-tool-for-qt-documentation
- Qt Documentation MCP setup: https://doc-snapshots.qt.io/agentictools/mcp/setup-manual/
- Qt Documentation MCP tool reference: https://doc-snapshots.qt.io/agentictools/mcp/tool-reference/
- Qt Creator MCP server: https://doc.qt.io/qtcreator/creator-how-to-mcp-server.html
- Qt Creator 21 release announcement (2026-11-23): https://www.qt.io/blog/qt-creator-21-released
- Qt official agent skills: https://github.com/TheQtCompanyRnD/agent-skills

## KDE

- Kirigami C++ setup: https://develop.kde.org/docs/getting-started/kirigami/setup-cpp/
- KDE Frameworks API reference: https://api.kde.org/
- KWin scripting tutorial: https://develop.kde.org/docs/plasma/kwin/
- KWin scripting API: https://develop.kde.org/docs/plasma/kwin/api/
- KDE Rust/Kirigami overview (for future comparison, not the chosen stack): https://develop.kde.org/docs/getting-started/rust/

## OpenCode

- MCP server configuration: https://opencode.ai/docs/mcp-servers/

## Linux / Arch tools

- Arch Qt 6 package group: https://archlinux.org/groups/x86_64/qt6/
- Arch Qt Creator: https://archlinux.org/packages/extra/x86_64/qtcreator/
- AppStream metainfo specification: https://www.freedesktop.org/software/appstream/docs/chap-Metadata.html
- AppStream validator (`appstreamcli validate`): https://www.freedesktop.org/software/appstream/docs/chap-Validation.html
- Flatpak manifest reference: https://docs.flatpak.org/en/latest/manifests.html
- Flatpak-builder: https://docs.flatpak.org/en/latest/flatpak-builder.html
- GitHub Actions workflow syntax: https://docs.github.com/en/actions/reference/workflows-and-actions/workflow-syntax
- GNU gettext (`xgettext`, `msgfmt`): https://www.gnu.org/software/gettext/manual/
- KDE ECM `appstreamtest` (validates installed metadata during CTest): `/usr/share/ECM/kde-modules/appstreamtest.cmake`

## Decisions with uncertainty

- Qt Creator MCP availability depends on the installed Qt Creator version. The documentation checked here describes the 21 series; do not assume every stable distro package includes it yet.
- The Qt Documentation MCP gives access to Qt docs, not to the full KDE/KWin API documentation.
- Wayland has no universal window-management interface. Support must be validated compositor by compositor.
- Validation available on 2026-11-26: `appstreamcli` 1.2.3 uses `--no-net` (the `--nonet` form is not accepted in this version); `desktop-file-validate`, `msgfmt`, `clang-format`, and `clang-tidy` are present. `qmllint`, `clazy`, `yamllint`, PyYAML, and `flatpak-builder` are not installed on this machine — YAML was checked with a small subset parser written for that validation, and the Flatpak/CI build was not run locally.
- The Flatpak manifest runtime (`org.kde.Platform//6.8`) is a placeholder: confirm the KDE SDK version used for the release before publishing.
- `clang-tidy` with the GCC-generated `compile_commands.json` fails on `-mno-direct-extern-access` (a flag unknown to the clang driver). CI filters that flag before analysis; the remaining warnings are recorded and are not errors (`.clang-tidy` has `WarningsAsErrors: ''`).
