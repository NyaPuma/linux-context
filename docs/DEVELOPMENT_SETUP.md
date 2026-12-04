# Development environment setup

## 1. Dependencies

On CachyOS/Arch Linux, install the required packages listed in the README first. IDEs and static-analysis tools are optional. You need the Qt and KDE development components, not just the runtime libraries. In particular, `kglobalaccel` is required: `CMakeLists.txt` uses `find_package(KF6 COMPONENTS GlobalAccel)`, and configuration fails without that package (CI installs the same package).

If `pacman` returns `404 Not Found`, sync the mirrors and do a full upgrade before trying the install again:

```bash
sudo cachyos-rate-mirrors
sudo pacman -Syu
```

See the [official CachyOS FAQ](https://wiki.cachyos.org/cachyos_basic/faq/) for other mirror errors.

Check:

```bash
cmake --version
ninja --version
c++ --version
clangd --version
qtpaths6 --query QT_VERSION 2>/dev/null || qmake6 -query QT_VERSION
```

If `qtpaths6` is not on `PATH`, locate the tool shipped by the installed Qt package. The goal is to confirm the Qt version, not to depend on one specific executable name.

## 2. First build

From the repository root:

```bash
cmake --preset dev && \
  cmake --build --preset dev && \
  ctest --preset dev
```

Run the app:

```bash
./build/dev/bin/linux-context
```

The database is stored in the user data location reported by `QStandardPaths::AppDataLocation`. To find it, check the Qt docs or add temporary startup logging; do not hardcode an absolute user path.

## 3. Local install

```bash
cmake --install build/dev --prefix "$HOME/.local"
```

Make sure `$HOME/.local/bin` is on `PATH` and that the `.desktop` file was installed in the user's applications folder.

## 4. Qt Creator

1. Open `CMakeLists.txt` as a project.
2. Select the Qt 6 kit and the right C++ compiler.
3. Select the `dev` and `release` presets.
4. Make sure the QML files are recognized by the editor.
5. Only set the run executable and arguments if the CMake configuration does not detect them automatically.

## 5. OpenCode

In the project root, add the official Qt MCP:

```bash
opencode mcp add --url https://qt-docs-mcp.qt.io/mcp qt-docs
opencode mcp list
```

The repository includes `opencode.jsonc` with the official remote Qt documentation MCP. This is project-level config; it does not replace the user's global config. If an `opencode.jsonc` already exists, merge the `mcp.servers.qt-docs` section instead of replacing the file.

## 6. Important C++/Qt rules

The KDE configuration enables `QT_NO_KEYWORDS`. Because of that, do not use the Qt keywords `signals:`, `slots:`, or `emit`. Always use the forms that work with this setting:

- `Q_SIGNALS:` instead of `signals:`;
- `Q_SLOTS:` instead of `slots:`;
- `Q_EMIT` instead of `emit`.

Include the headers for the Qt classes you use. For example, code that calls `engine.rootContext()->...` must include `<QQmlContext>`; do not rely on transitive includes.

## 7. Development loop

For each change:

```bash
cmake --build --preset dev
ctest --preset dev
```

Before opening a pull request:

```bash
clang-format -i <changed-cpp-files>
clang-tidy -p build/dev <changed-cpp-files>
qmllint <changed-qml-files>
```

The exact names and flags for QML tools can vary a bit by Qt version. Check `--help` and the Qt docs for the version you have installed.

## 8. Troubleshooting

- CMake cannot find ECM: make sure `extra-cmake-modules` is installed.
- CMake cannot find Kirigami: make sure `kirigami` and its matching development package are installed.
- QML cannot find `org.kde.kirigami`: make sure the Kirigami QML plugin is installed and `ecm_find_qmlmodule` is set up.
- Qt SQL cannot find QSQLITE: make sure the Qt SQLite plugin is installed.
- Window has no icon on Wayland: check that the `.desktop` file is installed and that the reverse-DNS identifier matches.
- Compositing/scaling issues: test inside a real Plasma Wayland session, not just in an offscreen environment.
