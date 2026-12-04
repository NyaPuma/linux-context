# Dependencies and licenses

Status: 2026-11-28, Arch/CachyOS environment with Plasma 6 / Wayland.
Linux Context project license: **MIT** (`LICENSE`, `NOTICE.md`). This document records licenses declared by packages installed on the validation machine; it is not legal advice and not permission to redistribute third-party dependencies.

## How the evidence was collected

Command run for each package (locale fixed to English field names):

```sh
LC_ALL=C pacman -Qi <package>
```

`LC_ALL=C` is needed on this machine: without it, localized pacman shows `Nome`, `Version`, and `Licenses` in Portuguese. Only the `Name`, `Version`, and `Licenses` lines were copied below. All 16 listed packages were installed; **none** needed to be marked `unverified`. The real Qt version is the `qt6-base` package version (6.12.1-1.1); `qtpaths6` is not available in this environment, so `qtpaths6 --query QT_VERSION` produced no result.

## Installed dependencies and declared licenses

| Package | Version | Declared license(s) | Purpose | Evidence |
|---|---|---|---|---|
| `qt6-base` | 6.12.1-1.1 | GPL-3.0-only, LGPL-3.0-only, LicenseRef-Qt-Commercial, Qt-GPL-exception-1.0 | QtCore, QtDBus, QtGui, QtNetwork, QtSql, QtTest, QtWidgets — core, persistence, D-Bus, and tests | `LC_ALL=C pacman -Qi qt6-base` |
| `qt6-declarative` | 6.12.1-1.1 | GPL-3.0-only, LGPL-3.0-only, LicenseRef-Qt-Commercial, Qt-GPL-exception-1.0 | QML, QtQuick, Quick Controls 2, and Quick Dialogs (UI) | `LC_ALL=C pacman -Qi qt6-declarative` |
| `qt6-tools` | 6.12.1-1.1 | GPL-3.0-only, LGPL-3.0-only, LicenseRef-Qt-Commercial, Qt-GPL-exception-1.0 | Qt tools installed in the environment (`qmllint`, `qmlcachegen`), available for QML validation; `CMakeLists.txt` does not name this package explicitly | `LC_ALL=C pacman -Qi qt6-tools` |
| `kirigami` | 6.32.0-1.1 | LGPL-2.0-only, LGPL-3.0-only | QML UI framework (Kirigami) | `LC_ALL=C pacman -Qi kirigami` |
| `ki18n` | 6.32.0-1.1 | LGPL-2.0-only, LGPL-3.0-only | Internationalization (`KF6::I18n`, `KF6::I18nQml`) | `LC_ALL=C pacman -Qi ki18n` |
| `kcoreaddons` | 6.32.0-1.1 | LGPL-2.0-only, LGPL-3.0-only | Core KDE Frameworks utilities | `LC_ALL=C pacman -Qi kcoreaddons` |
| `kiconthemes` | 6.32.0-1.1 | LGPL-2.0-only, LGPL-3.0-only | Icon themes (`KF6::IconThemes`) | `LC_ALL=C pacman -Qi kiconthemes` |
| `kconfig` | 6.32.0-1.1 | LGPL-2.0-only, LGPL-3.0-only | Persistent configuration (`KF6::ConfigCore`, `ConfigGui`) | `LC_ALL=C pacman -Qi kconfig` |
| `kcolorscheme` | 6.32.0-1.1 | LGPL-2.0-only, LGPL-3.0-only | KDE color schemes (`KF6::ColorScheme`) | `LC_ALL=C pacman -Qi kcolorscheme` |
| `kglobalaccel` | 6.32.0-1.1 | LGPL-2.0-only, LGPL-3.0-only | Global shortcuts (`KF6::GlobalAccel`) | `LC_ALL=C pacman -Qi kglobalaccel` |
| `qqc2-desktop-style` | 6.32.0-1.1 | LGPL-2.0-only, LGPL-3.0-only | Desktop style for Qt Quick Controls 2 | `LC_ALL=C pacman -Qi qqc2-desktop-style` |
| `breeze` | 6.8.3-1.1 | LGPL-2.0-or-later | Plasma Breeze theme/icons at runtime | `LC_ALL=C pacman -Qi breeze` |
| `extra-cmake-modules` | 6.32.0-1 | LGPL | KDE CMake modules (`ECM`, `KDEInstallDirs`, `ECMFindQmlModule`) | `LC_ALL=C pacman -Qi extra-cmake-modules` |
| `cmake` | 4.5.1-1.1 | BSD-3-Clause, MIT | Configure/build system (`cmake --preset dev/release`) | `LC_ALL=C pacman -Qi cmake` |
| `ninja` | 1.13.2-3.1 | Apache-2.0 | Build backend used by presets | `LC_ALL=C pacman -Qi ninja` |
| `gcc` | 16.2.1+r501+g4c5507b1d4e9-1 | GPL-3.0-or-later WITH GCC-exception-3.1, GFDL-1.3-or-later | C++20 compiler | `LC_ALL=C pacman -Qi gcc` |

Licenses are not uniform: Qt packages are GPL-3.0-only/LGPL-3.0-only with `Qt-GPL-exception-1.0` (and the commercial `LicenseRef-Qt-Commercial` option appears in package metadata), while Kirigami and the KDE Frameworks listed here are LGPL-2.0-only/LGPL-3.0-only. So broad claims like "GPL for Qt/KF6" are wrong and are not used.

## Command-line tool evidence

| Command | Result |
|---|---|
| `cmake --version` | `cmake version 4.5.1` |
| `ninja --version` | `1.13.2` |
| `c++ --version` | `c++ (GCC) 16.2.1 20261122` |
| `qtpaths6 --query QT_VERSION` | `unverified` — `qtpaths6` is not installed (`command -v qtpaths6` empty) |

## Scope

- This review covers **only licenses declared by packages installed on this machine** and does not replace reading the official license texts or a legal review.
- The project does not redistribute these dependencies: there is no vendored code, no bundles, no published Flatpak artifacts, and no third-party binaries in the repository. Dependency redistribution is **out of scope** for this audit and would need a separate decision.
- No new dependency was added; the minimum versions requested by the build (`CMakeLists.txt`: Qt 6.8, ECM 6.0.0) are lower than the versions installed and verified above.
