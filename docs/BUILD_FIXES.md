# Initial build fixes

This note explains the errors seen in the first build on CachyOS.

## Errors fixed

### `QT_NO_KEYWORDS` and Qt macros

The KDE/Qt definitions used by this project turn on `QT_NO_KEYWORDS`. That option disables the convenience tokens `signals`, `slots`, and `emit`.

Fixes applied:

- `src/presentation/workspace_list_model.h`: `signals:` changed to `Q_SIGNALS:`.
- `src/presentation/workspace_list_model.cpp`: `emit` changed to `Q_EMIT`.
- `tests/tst_workspace_repository.cpp`: `private slots:` changed to `private Q_SLOTS:`.

Do not remove `QT_NO_KEYWORDS` just to work around these errors. Keeping the explicit macros makes the code compatible with KDE conventions and avoids name clashes with third-party identifiers.

### Incomplete type `QQmlContext`

`QQmlApplicationEngine` only forward-declares `QQmlContext`. Because `main.cpp` calls `engine.rootContext()->setContextProperty(...)`, it needs the full definition. `#include <QQmlContext>` was added.

## Non-fatal messages

### Git not initialized

CMake/KDE tried to read version information from Git, but the folder extracted from the ZIP was not a repository yet. The `fatal: not a git repository` messages were not the cause of the build failure. To start local history:

```bash
git init -b main
git add .
git commit -m "Initial Linux Context scaffold"
```

### CTest after a failed build

The `workspace-repository` test showed up as `Not Run` because the test executable was never built. Only run CTest after a successful build, preferably chained with `&&`:

```bash
cmake --preset dev && \
  cmake --build --preset dev && \
  ctest --preset dev
```

## pacman 404 errors

The mirrors returned 404 for `qt6-charts`, `qt6-serialport`, and `qtcreator`. Those packages were part of an extra tools/IDE transaction; they were not the cause of the C++ errors above. Package installation is atomic, and pacman reported that no packages were upgraded.

Install the required build dependencies first, without Qt Creator. To fix the mirrors, run:

```bash
sudo cachyos-rate-mirrors
sudo pacman -Syu
```

Then install the optional tools in separate transactions. The official CachyOS FAQ documents this procedure: https://wiki.cachyos.org/cachyos_basic/faq/.

## Validation still pending

This review was fixed by inspecting the log and the code. The environment where the archive was created did not have the Qt/KDE toolchain needed for a real build. On the development machine, confirm the fix with `cmake --preset dev`, `cmake --build --preset dev`, and `ctest --preset dev`.
