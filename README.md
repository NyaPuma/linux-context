# Linux Context

**A local workspace context and productivity manager for Linux**  
Status: technical prototype — version `0.1.0`

Linux Context lets you set up, save, and restore local work contexts: apps, projects, files, window layouts, and automations tied to each activity.

> This is a prototype, not a finished app. It includes SQLite-backed context management, safe launching with preview and confirmation, versioned JSON import/export (schema 4), a visual layout editor with per-output profiles and explicit layout rules, window restore by persistent identity with the KWin v2 protocol, single-instance behavior, customization, an automation engine with variables/conditions/triggers/permissions/repeat, and a declarative plugin API. Phase 12 redesigned the UI in modular QML with persistent side navigation, while keeping the C++ contracts and features intact. The close → reopen → restore cycle was exercised on real Plasma Wayland with new IDs/PIDs and exact geometry; `listDisplays` and profile-based restore were verified on real KWin with a single physical screen (`eDP-1`), and the protocol was probed on a virtual KWin setup with two screens. **Two physical monitors, mixed scaling, and a non-empty `outputSerial` have not been validated.** Global per-context shortcuts are stored with `KF6::GlobalAccel` and always go through the confirmation dialog; each context also has a quick actions menu. There is a CLI and examples for plugin manifest authors, and plugins remain **declarative** (no code is executed). There is no validated support for other compositors, no native plugin code loading, no remote sync, and no telemetry. Phase 14 integrated Sway and Phase 15 integrated Hyprland with A1/B1/C1 policy and POC-gated paths (unit-tested with fake IPC): `main.cpp` selects the backends when they are detected, but **no Sway/Hyprland capability is advertised in production** without a proven real POC. The Hyprland backend is implemented and unit-tested; production capabilities are disabled; real compositor validation is `unverified`. GNOME remains an `Unsupported` investigation adapter. See `docs/ROADMAP.md`, `docs/capability-matrix.md`, and ADR-0006 through ADR-0015 (including ADR-0011, ADR-0014, and ADR-0015).
 
## Product goals

- Linux only.
- Wayland first; initial integration with KDE Plasma 6.
- Local contexts that can be exported and imported.
- No account, subscription, required telemetry, or remote service.
- Modular architecture, with environment-specific integrations per desktop environment.
- Customizable UI, shortcuts, actions, and automations.
- Never require `sudo` or run commands as `root`.

## Chosen stack

| Area | Technology | Why |
|---|---|---|
| Language | C++20 | Direct integration with Qt and KDE Frameworks |
| UI | Qt 6 Quick / QML | Declarative UI, animations, and flexible customization |
| UI components | KDE Kirigami | KDE-friendly patterns and ready-made components |
| Desktop integration | KDE Frameworks 6 | D-Bus, config, shortcuts, icons, and KDE integration |
| Build | CMake 3.25+ + Ninja | Mature toolchain with official Qt/KDE support |
| Data | SQLite through Qt SQL | Local persistence, no server |
| Tests | Qt Test + CTest + Qt Quick Test | C++ and QML tests in the Qt ecosystem |
| IDE | Qt Creator | Qt/C++ tooling and built-in MCP in versions that support it |
| AI assistance | Qt Documentation MCP | Official docs the agent can query |

The choice is explained in `docs/TOOLING_AND_MCP.md` and the decisions in `docs/decisions/`.

## Prototype status

- [x] CMake/ECM/KF6 structure and 24 CTest targets passing.
- [x] Modular Kirigami UI (Phase 12): shell with a persistent sidebar, pages per area/context, shared components/tokens; existing editors preserved.
- [x] List model wired to QML.
- [x] SQLite repository with transactional migrations.
- [x] Create, list, edit, duplicate, reorder, search, favorite, and delete contexts (delete asks for confirmation).
- [x] Context action editor (`.desktop` apps, files, and URLs) with a preview of resolved commands.
- [x] JSON import/export with a versioned schema (schema 4 with `profiles`/`matchRules` and automation variables/conditions/permissions, accepts 1–4) and validation.
- [x] Safe launch of `.desktop` apps, files, and URLs, with preview and confirmation.
- [x] Window capture/restore on Plasma Wayland (KWin 6.8.3). Persistent identifiers, v2 protocol, and refusal to move ambiguous windows validated with a fake backend; the real close → reopen → restore cycle was run on the compositor (success with stable titles, explicit failure with dynamic titles/ambiguity). See `docs/INTEGRATION_PROCEDURE.md` and `docs/TESTING.md`.
- [x] SQLite migration 4 and all-or-nothing restore with a limited wait, progress, and cancel; single global assignment (`Exact`/`High`) without promoting `Weak`/`Probable`.
- [x] Single instance via `org.linuxcontext.App.Raise()`: a second instance brings the first one to the front and exits without an error message; KWin script unloads by the path loaded at clean shutdown; UID check and 64 KiB limit on the D-Bus agent, and `0600` on SQLite/KConfig. See `docs/decisions/ADR-0007-instance-and-hardening.md`.
- [x] Local compositor detection with an explicit capability matrix.
- [x] Customization (theme, density, view, confirmation, app-local shortcut) stored in KConfig.
- [x] Automation editor and engine (Phase 5): typed variables with `${name}`, conditions by id, manual/session/file/timer triggers with consent on review, per-action permissions with a legacy mode, safe repeat of completed runs, and history of up to 50 runs; migration 6 and schema 4 (`unit-tested`; editor exercised on real Wayland; see ADR-0009). `SessionStart` means app startup, not system login. Since Phase 9 (Task 3), repeating a saved run survives an engine restart and always uses the **current** automation from the DB, including current consent; drafts and legacy history without a stored source are not repeatable.
- [x] Declarative plugin API with explicit trust (no native code is loaded), CLI for validating/generating manifests, and two examples (`docs/PLUGIN_DEVELOPMENT.md`).
- [x] Configurable global per-context shortcuts (`KF6::GlobalAccel`, no default key and no conflict stealing) and a quick actions menu with seven actions that reuse the existing dialogs (ADR-0010).
- [x] AppStream metadata, icon, translation template, Flatpak manifest (skeleton), and CI.
- [x] Visual layout editor (form-based, not a canvas), per-output/resolution profiles stored in the workspace, user rules by exact equality, mapping to virtual desktops, and detection of incompatible layouts with an explicit failure (Phase 4; `unit-tested`, UI seen on real Wayland). Profile/rule deletion is available in the UI, and `saveLayoutDraft` saves the draft in a single transaction without deleting records missing from the draft (Phase 9, Task 1). `listDisplays` and profile-based restore now have evidence on real KWin with one physical screen (Task 7). The old "dark fields in the `Light` theme" symptom did not reproduce in this session; the global palette stayed as a declarative safeguard, with no attributable visual change (Task 6). See ADR-0008 and ADR-0012.
- [ ] Real validation with two physical monitors, mixed scaling, non-empty `outputSerial`, and GTK/XWayland/transient windows with profiles; multi-screen profile restore (one screen verified in Phase 9, Task 7).
- [x] Sway backend integrated (Phase 14, A1/B1/C1): fail-closed parsing, B1 identity, typed `RUN_COMMAND` with no shell/arbitrary payload, POC-gated capture/restore with C1 preflight; `unit-tested` with fake IPC. **No Sway capabilities advertised in production** and real compositor `unverified` (ADR-0014).
- [x] Hyprland backend integrated (Phase 15, A1/B1/C1): `.socket.sock` transport, fail-closed parsing, B1 identity, typed `dispatch hl.dsp.*` with no shell/arbitrary `exec_cmd`/`exec_raw`/`keyword`/Lua, version >= 0.57.0 required for writes, POC-gated capture/restore with C1 preflight; `unit-tested` with fake IPC. **No Hyprland capabilities advertised in production** and real compositor `unverified` (ADR-0015).
- [x] **Investigation** GNOME adapter (Phase 7): explicit `Unsupported` contract, no D-Bus; no global capabilities advertised (ADR-0011).
- [ ] Validated support for Sway, Hyprland, and GNOME in a real session — requires a proof of concept per compositor; this machine only has Plasma Wayland.
- [ ] Native plugin loading/execution (the API remains declarative; requires a new security decision).
- [ ] Real validation of shortcut conflicts between processes in a live session and of changes made in Plasma's kcm while the app is running. Since Phase 11, the app mirrors `yourShortcutGotChanged`/`yourShortcutsChanged` signals from KGlobalAccel with no polling and no writes to the daemon (ADR-0013); the mirror was observed on isolated KWin with `setForeignShortcut` (`virtual`), but inside the GUI process and in the live session kcm it remains `unverified`.
- [ ] Signed artifacts and published native packages.
- [x] Full SQLite v1→v6 upgrade test with preserved data and rollback on a corrupted row
      (representative fixture built in the test; no published v1 DB exists).
      See `docs/MIGRATION.md`.
- [x] User docs, release notes, and support policy published in
      `docs/USER_GUIDE.md`, `docs/RELEASE_NOTES.md`, and `docs/SUPPORT_POLICY.md`.

## Build on Arch Linux / CachyOS

First install only the dependencies needed to build the app:

```bash
sudo pacman -S --needed \
  base-devel cmake ninja git extra-cmake-modules \
  qt6-base qt6-declarative qt6-tools \
  kirigami ki18n kcoreaddons kiconthemes kglobalaccel qqc2-desktop-style
```

Extra development tools are optional and should be installed separately:

```bash
sudo pacman -S --needed clang clang-tools-extra clazy cppcheck gdb
# Optional IDE; the repo version may not include the Qt Creator 21 MCP.
sudo pacman -S --needed qtcreator
```

Configure, build, and only run tests if the build succeeds:

```bash
cmake --preset dev && \
  cmake --build --preset dev && \
  ctest --preset dev
```

Run it:

```bash
./build/dev/src/linux-context
```

Install locally (optional): this installs the executable, the `.desktop` file, the
AppStream metadata, and the scalable SVG icon.

```bash
cmake --install build/dev --prefix "$HOME/.local"
```

The Flatpak manifest in `flatpak/` is a skeleton for test builds: it has not been built
or published, and window control is not available inside the sandbox (see
`docs/SECURITY_AUDIT.md`). The workflow in `.github/workflows/ci.yml` runs configure/build/test,
checks formatting on changed lines, runs `clang-tidy`, and validates metadata in an
Arch/KF6 container; the GitHub Actions run itself was not reproduced locally.

If `pacman` returns `404 Not Found`, your local database and mirrors may be out of sync. Update the mirror list and the system first, following the [official CachyOS FAQ](https://wiki.cachyos.org/cachyos_basic/faq/):

```bash
sudo cachyos-rate-mirrors
sudo pacman -Syu
```

Then run the install again. Avoid mixing a partial Arch/CachyOS upgrade with dependency installation. If CMake cannot find a dependency, first check that the matching development package and QML plugin are installed. Do not work around errors by removing dependencies from `CMakeLists.txt` without checking the cause.

## Repository layout

```text
.
├── .github/workflows/ci.yml    # CI on Arch/KF6: configure, build, test, format, lint
├── docs/                       # Spec, architecture, decisions, and audit
├── flatpak/                    # Flatpak manifest (skeleton, not run)
├── icons/hicolor/scalable/apps/  # App SVG icon
├── po/                         # Translation template (POT)
├── src/
│   ├── domain/                 # Entities independent of the UI
│   ├── infrastructure/         # Persistence and external integrations
│   ├── presentation/           # Qt models exposed to QML
│   ├── qml/                    # Kirigami UI
│   └── main.cpp
├── tests/                      # C++ tests (24 CTest targets)
├── tools/plugin_tool.cpp       # Manifest validation/generation CLI (build-only)
├── examples/plugins/           # Two declarative example manifests
├── org.linuxcontext.LinuxContext.desktop
├── org.linuxcontext.LinuxContext.metainfo.xml
├── AGENTS.md                   # Rules for coding agents
├── CMakeLists.txt
├── CMakePresets.json
├── opencode.jsonc              # Official Qt docs MCP
└── LICENSE
```

## Working docs

- `docs/PRODUCT_SPEC.md` — problem, users, scope, and acceptance criteria.
- `docs/ARCHITECTURE.md` — layers, services, and desktop integrations.
- `docs/ROADMAP.md` — recommended development sequence.
- `docs/TOOLING_AND_MCP.md` — IDE, compiler, LSP, quality tools, and MCP.
- `docs/DEVELOPMENT_SETUP.md` — setup and workflow.
- `docs/BUILD_FIXES.md` — fixes for issues found in the first build.
- `docs/TESTING.md` — tests, debugging, visual checks, and final QA.
- `docs/INTEGRATION_PROCEDURE.md` — reproducible procedure for the real Plasma Wayland cycle.
- `docs/CUSTOMIZATION.md` — customization and extension system.
- `docs/SECURITY.md` — app execution, permissions, and local data principles.
- `docs/SECURITY_AUDIT.md` — concrete audit of subprocesses, import, D-Bus/KWin, plugins, and data, with residual risks.
- `docs/PLUGIN_DEVELOPMENT.md` — manifest fields, capabilities, CLI (`plugin_tool`), and declarative examples.
- `docs/PLATFORM_SUPPORT.md` and `docs/capability-matrix.md` — Wayland, Plasma, and verified capabilities.
- `docs/USER_GUIDE.md` — how to use the UI and the real limits of each capability.
- `docs/RELEASE_NOTES.md` — 0.1.0 as a preview; validated, not-yet-validated, and four evidence levels.
- `docs/MIGRATION.md` — SQLite 1→6 migrations and JSON export compatibility for 1–4.
- `docs/SUPPORT_POLICY.md` — Plasma 6/Wayland validated, other environments `unverified`,
  bug reports via GitHub Issues, no account/telemetry.
- `docs/RELEASE_CHECKLIST.md` — verified/blocked status for a public release.
- `docs/RELEASE_PROCESS.md` — reproducible release commands, tag/checksums, and what was not run.
- `docs/OPENCODE_START_PROMPT.md` — `/goal` prompt to start investigation and development with OpenCode.
- `docs/decisions/` — recorded technical decisions (ADRs).

## Validation for this delivery

Final Phase 5 verification run on 2026-11-28 (CachyOS, Qt 6.12.1, Plasma Wayland,
KWin 6.8.3): `cmake --preset dev && cmake --build --preset dev -j 4 && ctest --preset dev
--output-on-failure` (**17/17**, 6.54 s) and the `release` equivalent (**17/17**, 6.24 s).
`git clang-format --diff HEAD` and `git diff --check` were clean; `clang-tidy` with a filtered
compile DB and `clazy-standalone` reported no errors; `/usr/lib/qt6/bin/qmllint -E src/qml/*.qml`
reported no syntax errors; `appstreamcli`, `desktop-file-validate`, `msgfmt`, and `node --check`
validators reported no errors. Full commands and output are in `docs/TESTING.md`. The
`docs/screenshots/p5-automation-*.png` captures show the automation editor, condition IDs, trigger
selection, saving, and history with "Repeat" on real Plasma Wayland — they were taken in Task 4
and copied into the repo in Task 5; no new captures were taken in Task 5. No capture shows
profile-based restore, automatic triggers firing, or two physical monitors. Decisions are in
ADR-0007, ADR-0008, and `docs/decisions/ADR-0009-automation-completion.md`; finding disposition is
in `docs/SECURITY_AUDIT.md`; evidence levels are in `docs/capability-matrix.md`. A local Flatpak
build and the GitHub Actions workflow were **not** run. `listDisplays` and profile-based restore
ran on real KWin with one screen (Phase 9, Task 7); automatic triggers did not run on a real
compositor in that delivery and got real evidence later in Phase 10, Task 7. Two physical
monitors, mixed scaling, and GTK/XWayland/transient windows remain unverified.

Phase 6 closed on 2026-11-28 with `cmake --preset dev && cmake --build --preset dev -j 4 &&
ctest --preset dev --output-on-failure` (**19/19**, 7.06 s) and the `release` equivalent (**19/19**,
6.76 s); `git clang-format`, `clang-tidy`/`clazy-standalone` with a filtered compile DB, `qmllint -E`,
and the `appstreamcli`/`desktop-file-validate`/`msgfmt` validators reported no errors. The plugin
examples were validated with `build/dev/bin/plugin_tool --validate`. The
`docs/screenshots/task2-*.png` captures (documented in `docs/screenshots/README.md`) show the quick
actions menu and dialogs on real Plasma Wayland; no new captures were taken in this delivery, and
there is no proof of a real cross-process shortcut conflict or plugin execution. Decisions and
limits are in `docs/decisions/ADR-0010-extensibility.md`.

Phase 7 closed on 2026-11-28 with investigation code and tests, **no real POC**: Sway/i3 and
Hyprland read documented IPC and the GNOME adapter returned `Unsupported`. `ctest --preset dev` and
`ctest --preset release` passed **21/21** (15.34 s and 15.15 s) in that phase. The fake IPC server
tests are `unit-tested`, **not** compositor proof; no Sway/Hyprland/GNOME session was run
(`unverified`). Decisions are in `docs/decisions/ADR-0011-portability.md`.

Phase 14 (2026-12-02) moved Sway toward A1/B1/C1 POC-gated integration: fail-closed parsing,
B1 identity, typed `SwayCommandBuilder` with no shell/arbitrary payload, all-or-nothing C1
preflight, and selection in `main.cpp`. A1 policy keeps **no Sway capabilities advertised in
production**; real capture/restore on a Sway compositor remains `unverified` on this machine
(`SWAYSOCK` missing, `sway`/`swaymsg` not installed). Docs-only validation for this task:
`ctest --preset dev -R "sway-backend|compositor-backends|activation-service|window-protocol" --output-on-failure`
passed **4/4**. Decision in `docs/decisions/ADR-0014-sway-backend.md`; evidence in
`docs/evidence/phase14-sway-backend.md`. None of this claims full Sway support.

Phase 15 (2026-12-03) moved Hyprland toward A1/B1/C1 POC-gated integration: `.socket.sock`
transport, fail-closed parsing, B1 identity, typed `HyprlandCommandBuilder`
(`dispatch hl.dsp.*`, no shell/arbitrary `exec_cmd`/`exec_raw`/`keyword`/Lua), version >= 0.57.0
required for writes, all-or-nothing C1 preflight, and selection in `main.cpp`. A1 policy keeps
**no Hyprland capabilities advertised in production**; real capture/restore on a Hyprland
compositor remains `unverified` on this machine (`HYPRLAND_INSTANCE_SIGNATURE` missing,
`hyprland`/`hyprctl` not installed). Hyprland backend implemented and unit-tested; production
capabilities disabled; real compositor validation `unverified`. Task 8 validation:
`ctest --preset dev --output-on-failure` **26/26**. Decision in
`docs/decisions/ADR-0015-hyprland-backend.md`; evidence in
`docs/evidence/phase15-hyprland-backend.md`. None of this claims full Hyprland support.

Phase 8 closed preparation on 2026-11-28 with final real QA: `cmake --preset dev` + build +
`ctest --preset dev --output-on-failure` (**21/21**, 16.87 s) and the `release` equivalent
(**21/21**, 18.91 s); `clang-format --dry-run --Werror`, `git clang-format --diff HEAD`, and
`git diff --check` clean; `clang-tidy` and `clazy-standalone` with a filtered compile DB (126
entries, 26 `src/**/*.cpp` files, 0 errors); `/usr/lib/qt6/bin/qmllint -E` reported no syntax
errors; `appstreamcli`, `desktop-file-validate`, `msgfmt`, `node --check`, and
`plugin_tool --validate examples/plugins/*.json` reported no errors. Artifact signing/`git tag -s`,
Flatpak build, remote CI, local YAML validation, and tests on other distros were **not** run —
reasons are in `docs/RELEASE_PROCESS.md`. Commands and output are in `docs/TESTING.md`.

Phase 9 (release candidate) closed technical preparation on 2026-11-29 without changing identity or
version: `ctest --preset dev` and `ctest --preset release` were **21/21** on that date (Phase 10
added the JS harness to CTest and the suite became **22/22** in both presets); layout draft saving
became a single transaction, the data folder became `0700` (symlink rejected), and SQLite/KConfig
files became `0600` without changing `umask`; migration 7 allows repeating saved runs after restart
with current consent; triggers were hardened and synchronous consent reads were measured
(0.115 ms/read) and kept. Task 7 repeated the real cycle on Plasma Wayland with new IDs/PIDs, exact
geometry, `listDisplays`, and profile restore on one physical screen. Task 8 added Release
build/test, `qmllint`, and manifest validation to CI — the workflow was not run on GitHub. There is
**no** evidence for two physical monitors, mixed scaling, non-empty `outputSerial`,
`Weak`/`Probable`/ambiguity cases in a real session, other compositors, or an attributable visual
change from the `Light` theme palette. Item-by-item status is in `docs/RELEASE_CHECKLIST.md` and
`docs/RELEASE_PROCESS.md`; decisions are in ADR-0012; commands and captures are in
`docs/TESTING.md`. No tag, signature, or publication was made.

Phase 10 (2026-11-29) closed integration gaps with no new features: `listDisplays` inventory with
two **virtual** outputs and multi-output restore (auto and by ID, including negative cases) in
`docs/evidence/p10-two-output-kwin-virtual.md`; `SessionStart`/`FileAppeared`/`Timer` triggers in
the real app with SQLite history in `docs/evidence/p10-automation-triggers.md`; real
`KGlobalAccel` conflict and persistence with confirmation through the dialog in
`docs/evidence/p10t8-global-shortcuts.md`; and the theme matrix, removal-button AT-SPI, and
QuickTest blocker in `docs/evidence/p10-theme-a11y.md`. `ctest` became **22/22** in dev and
release; `qmllint` ran with 0 errors. **`verified`**: sampled theme combinations on live Wayland,
names/descriptions/states/focus of removal buttons (on isolated KWin with AT-SPI), shortcut
persistence and cleanup. **`unverified`**: two physical monitors, mixed scaling, non-empty
`outputSerial`, `Weak`/`Probable`/ambiguity in a real session, shortcut change through kcm while
running, QuickTest/pixel-diff suite, and a new remote CI run. Run
`https://github.com/NyaPuma/linux-context/actions/runs/46283717225` finished with 19/19 `success`
steps, but it **predates the commits from this phase** and is not proof of the current code.
Version, identity, tag, and publication remain unchanged.

Phase 11 (2026-11-30) closed the three Phase 10 gaps. Shortcuts now mirror external runtime changes
through `KGlobalAccel` D-Bus signals, **with no polling and no writes to the daemon** (ADR-0013);
the mirror was observed with `setForeignShortcut` on isolated KWin (`virtual`,
`docs/evidence/p11-shortcut-external-change.md`), while state inside the GUI process and
`setShortcut` without a signal remain `unverified`. QuickTest entered CTest as `qml-layout-editor`
(3 cases, **23/23** suite in dev and release; no pixel-diff). The AT-SPI tree was read with
`pyatspi` on virtual KWin (`virtual`, 193 nodes = sum of two snapshots,
`docs/evidence/p11-atspi.md`); the confirmation dialog and window "Remove rule" were not exercised.
`kscreen-doctor -o` and `wayland-info` on the real session confirm **one** physical `eDP-1` screen,
`1920x1080@60`, scale 1 (`docs/evidence/p11-hardware.md`); no virtual output was created to fake
hardware. **`unverified`/`blocked`**: two physical monitors, mixed scaling, non-empty
`outputSerial`, dynamic topology, and AT-SPI in the live session. Final verification: dev **23/23**
(18.06 s) and release **23/23** (17.55 s), `qmllint` 0 errors/786 warnings, `git diff --check` and
`git clang-format --diff` clean. Runs
`https://github.com/NyaPuma/linux-context/actions/runs/46283717225` and
`https://github.com/NyaPuma/linux-context/actions/runs/46306674576` (19/19 `success` each)
**predate this phase**; CI for this branch has not run yet. No version, identity, tag, signature,
or publication was changed.

Phase 16 (2026-12-03) made multi-monitor layout profiles topology-complete: KWin v3 protocol with
logical origin, `DisplaySnapshot`/`LayoutProfile.displays`, SQLite migration 8, schema 5,
strict/fail-closed compatibility, transactional A/B capture, origin-delta remap (legacy profiles
without origin keep absolute coordinates), and a UI showing all monitors/reasons. `unit-tested`
evidence (dev/release 26/26). Physical multi-monitor, mixed scaling, non-empty `outputSerial` on
real hardware, and dynamic topology remain `unverified` on this host (1 `eDP-1` output);
Sway/Hyprland remain POC-gated with no advertised capabilities.

Revision 0.1.0 fixed the use of `signals`/`slots`/`emit` that was incompatible with
`QT_NO_KEYWORDS` (use `Q_SIGNALS`, `Q_SLOTS`, and `Q_EMIT`) and the explicit `QQmlContext`
include. See `docs/BUILD_FIXES.md`.

## Development principle

Do not assume Wayland provides a universal API to move, resize, or list windows from other apps. Each environment/compositor should have an adapter with explicit capabilities. The app should still be usable even when a capability is not available.

## License

MIT. See `LICENSE`. Dependencies (Qt, KDE Frameworks, Kirigami) keep their own licenses; this project does not redistribute them.

## Name and identity

`Linux Context` is a working name. Before publishing the repository, check for name collisions, domain, reverse-DNS identifier, and trademark availability. The app identifier included here is also temporary.
