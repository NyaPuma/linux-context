# Public release checklist

Status on 2026-11-29 (release candidate, version `0.1.0`, `phase9-rc` worktree), with Phase 11 reconciliation on 2026-11-30 (`phase11-hardware-api` worktree). Only items with code, tests, or real evidence produced in this repository are checked; the evidence sections record commands run in Task 13, Phase 8 Tasks 1–4, and Phase 9 Tasks 1–8. Open items remain to do or **blocked**. Identity, domain, and version were not changed; no tag, signing, or publication was created.

## RC classification (2026-11-29)

The blockers and acceptance criteria below are classified as `verified`, `partial`, or `blocked`. `verified` means real evidence observed in the stated scope — never generalized to hardware or compositors that were not exercised. The four evidence levels keep the meaning from ADR-0007; details in `docs/TESTING.md` and `docs/RELEASE_PROCESS.md`.

| Blocker / criterion | Classification | Evidence and limit |
|---|---|---|
| Build and tests in Debug and Release | `verified` | Configure/build/ctest in both presets run **locally**, **21/21** in RC, **22/22** after Phase 10 registered the JS harness, and **23/23** after Phase 11 registered `qml-layout-editor`; Task 8 added Release, `qmllint`, and manifest validation steps to GitHub Actions workflow. Remote runs `https://github.com/NyaPuma/linux-context/actions/runs/46283717225` and `https://github.com/NyaPuma/linux-context/actions/runs/46306674576` finished 19/19 `success`, but **predate Phase 11**; CI for this branch has not run and does not replace the current local check. |
| Draft transaction, `0700`/`0600` permissions, migration 7, triggers, and consent measurement | `verified` (`unit-tested`) | Tasks 1–5: SQLite trigger rollback, symlink + `strace` test, repeat after restart with current consent, trigger symlink-swap, 0.115 ms/read. Does not prove compositor behavior. |
| Real close→reopen→restore cycle | `verified` (`actual compositor verification`) | Task 7: live Plasma Wayland, windows launched by the procedure, new IDs `{6111fa0a…}`/`{ec28fc1f…}` (PIDs 21697/21700), exact geometry `(80,80 740x560)` and `(1000,420 760x520)`, real `windowAdded` in `docs/evidence/p7-real-kwin-dbus.log` and `...geometry.log`. |
| `listDisplays` and profile restore on real KWin | `partial` | Task 7: `eDP-1`, `1920x1080`, `scale:1`, `desktopCount:1`, `serialNumber:""`; profile `5f0d1615-…` with 5 rules restored by auto-select and by ID. **One physical screen only**; does not cover two monitors or non-empty serial. |
| Two physical monitors, mixed scaling, non-empty `outputSerial`, dynamic topology, multi-screen restore | `blocked` (`unverified`) | The installed `kwin-mcp` does not expose `output_count`; the two-screen virtual KWin from Phase 3.2 is `virtual`, not proof of physical monitors. |
| `Weak`/`Probable`/ambiguity in a real session | `partial` | Fail-closed is `unit-tested`; no case promoted or observed on real KWin in Task 7. |
| Automatic triggers firing in the compositor | **`verified` in Phase 10 Task 7** (the `blocked` state was the RC state) | `SessionStart`, `FileAppeared`, and `Timer` fired in the real app with isolated data and deterministic SQLite history (`docs/evidence/p10-automation-triggers.md`); cooldown, dedupe, revocation, and symlink also observed. |
| `Light` theme in the editor | `partial` | Task 6: historical symptom did not reproduce; global palette added as a declarative guard; no attributable visual change with `org.kde.desktop`. Task 9: sampled matrix in live Plasma confirms readability, but field backgrounds do not change; **it is not claimed that the bug was fixed**. |
| Theme matrix and remove-button AT-SPI (Phase 10 Task 9) | `verified` in sampled cases; `unverified` for the rest | Screenshots in live Wayland with `BreezeLight`/`BreezeDark` schemes, explicit preference, and runtime change (`docs/evidence/p10-theme-a11y.md`); names/descriptions/states/focus and dialogs read by AT-SPI in isolated KWin (`p10t9-a11y-transcript.log`). No real screen reader, pixel-diff, translations, or 150% scaling; the AT-SPI worker failed in the live session. |
| QuickTest / pixel-diff | **QuickTest `verified` in Phase 11 Task 3; pixel-diff `unverified`** | The historical blocker (`i18n`/`workspaceModel`/`settingsModel` without wiring, `docs/evidence/p10t9-quicktest/`) was overcome with context properties before `create()` and a real model over a temporary SQLite DB. `qml-layout-editor` CTest target: 3 cases, suite **23/23** in dev and release. No pixel-diff and no on-physical-screen render proof. |
| External shortcut mirror and AT-SPI (Phase 11) | `verified` in product code compiled in the helper (`virtual`); `unverified` in GUI/live | `yourShortcutsChanged` via `setForeignShortcut` mirrored with no polling and no write to the daemon (ADR-0013, `docs/evidence/p11-shortcut-external-change.md`); `pyatspi` tree in isolated KWin (`docs/evidence/p11-atspi.md`). In-process GUI state, `setShortcut` without a signal, live kcm, and live-session AT-SPI remain `unverified`. |
| Name, reverse-DNS identifier, and domain | `blocked` | `org.linuxcontext.LinuxContext` and `linuxcontext.org` remain provisional; no confirmation means no publication. |
| Signed tag, checksums, and published artifacts | `blocked` | No signing key/identity decided and no artifacts; commands documented, not run. |
| Flatpak, native packages, remote CI, other distributions, and GNOME/Sway/Hyprland POCs | `blocked` (`unverified`) | `flatpak-builder` missing, GitHub Actions only runs on GitHub, only Arch/CachyOS available, no other-compositor session. |
| Minimum/supported Plasma version, XWayland, and systematic logs | `partial` | Only KWin 6.8.3 / current Plasma and native Wayland were exercised; the matching Quality items remain unchecked. |

## Product

- [ ] **Blocked:** name and reverse-DNS identifier verified. The `org.linuxcontext.LinuxContext` ID, the `linuxcontext.org` domain in `src/main.cpp`, and the metainfo identity are provisional; confirm domain/trademark/collision before publishing.
- [x] Support scope and limits described in `docs/ROADMAP.md`, `docs/PLATFORM_SUPPORT.md`, `docs/capability-matrix.md`, and `docs/SUPPORT_POLICY.md` (Plasma 6/Wayland validated; X11/GNOME/Sway/Hyprland `to validate`; no guarantees for unverified compositors).
- [x] Announced features match existing code: README and roadmap were updated to not claim unvalidated support.
- [x] User guide, release notes, and migration guide prepared: `docs/USER_GUIDE.md`, `docs/RELEASE_NOTES.md`, `docs/MIGRATION.md`. The notes explicitly explain the four evidence levels and the provisional identity.
- [x] Bug channel defined with no required telemetry: `https://github.com/NyaPuma/linux-context/issues` (real repository remote) and reporting instructions in `docs/SUPPORT_POLICY.md`.

## Quality

- [x] Clean build in Debug and Release. `cmake --preset dev`/`cmake --build --preset dev` and `cmake --preset release`/`cmake --build --preset release` completed with no errors in Task 13 and repeated successfully in Task 4.
- [x] CTest passed: **21/21** in `ctest --preset dev --output-on-failure` and **21/21** in `ctest --preset release --output-on-failure` in Phase 8 final QA (16.87 s and 18.91 s; Tasks 1 and 2 also recorded 21/21 in dev). The 11/11 from Task 13 and 19/19 from Phase 6 remain only in the historical evidence section below. Phase 10 registered the JS harness (**22/22**) and Phase 11 registered `qml-layout-editor` (**23/23** in dev, 18.06 s, and release, 17.55 s). The historical QuickTest blocker is in `docs/evidence/p10t9-quicktest/`; there is no pixel-diff and the UI was verified in a real Wayland session.
- [ ] Tests on the minimum and current supported Plasma versions. Only KWin 6.8.3 / current Plasma was exercised.
- [ ] Tests on Wayland and XWayland. Only native Wayland was tested; XWayland is only a comparison, never a basis for saying it works.
- [x] Import/export and database upgrade validation: serializer and migration tests, export exercised in a real session. Full v1→v6 upgrade with a representative fixture and rollback on corrupt JSON/Migration 4 (Task 1); details in `docs/MIGRATION.md`. No upgrade from an already published version (0.1.0 is the first; no published v1 DB exists).
- [x] Third-party dependency and license review with real evidence in `docs/DEPENDENCIES.md`: 16 packages queried with `LC_ALL=C pacman -Qi`, all installed; Qt 6.12.1 (GPL-3.0-only/LGPL-3.0-only/Qt-GPL-exception-1.0 + `LicenseRef-Qt-Commercial`), Kirigami/KF6 6.32.0 and Breeze 6.8.3 (LGPL), CMake 4.5.1 (BSD-3-Clause/MIT), Ninja 1.13.2 (Apache-2.0), GCC 16.2.1 (GPL-3.0-or-later with GCC-exception-3.1). No "GPL for Qt/KF6" claim is made. Dependency redistribution is out of scope. In Task 13, `clang-tidy` and `clazy-standalone` analyzed only `src/*.cpp` (17 files, same CI scope), not `tests/*.cpp`: 149 warnings/0 errors in clang-tidy and 34 unique warnings/0 compile errors in clazy-standalone. No new warning came from lines changed in that scope (`src/*.cpp`); `tests/*.cpp` was not statically analyzed.
- [ ] No critical errors in logs. Checked informally in UI/backend phases; not repeated as a systematic check in this phase.
- [x] KDE dependency declared: `kglobalaccel` is in README and the CI package list, because `CMakeLists.txt` requires `find_package(KF6 COMPONENTS GlobalAccel)`; package name confirmed on Arch/CachyOS with `pacman -Qi kglobalaccel`. Without the daemon, the two real D-Bus/persistence cases `QSKIP` and the rest run with the in-memory registration seam.

## Security and privacy

- [x] Path, argument, and launched-process audit — `docs/SECURITY_AUDIT.md`, sections 1 and 2.
- [x] No shell command built with user data — `QProcess::start(program, arguments)`; no `sh -c` in code.
- [x] No unnecessary privilege escalation — normal features run as user; the KWin script is installed in `$XDG_DATA_HOME`.
- [x] No remote endpoint or required telemetry — no network calls in code.
- [x] Plugins and extensions show origin and capabilities — **Plugins** page shows manifest, author, and capabilities; explicit trust.

## Distribution

- [x] AppStream metadata and icon installed — `appstreamcli validate --no-net` finished with "Validation successful" (`pedantic: 1`, no errors); `desktop-file-validate` clean; `msgfmt --check --check-header` finished with 4 template header warnings; `CMakePresets.json` valid as JSON; install wired in CMake and verified in a temporary prefix. Local YAML validation was not possible (see final section).
- [ ] Flatpak package verified. The manifest in `flatpak/` is a skeleton; `command -v flatpak-builder` does not find the executable and no build was run.
- [ ] Native packages tested on supported distributions. Only Arch/CachyOS (Qt 6.12.1, KF6 6.32) was used.
- [ ] Checksums and signature for published artifacts. `git tag -s` and `sha256sum` are documented in `docs/RELEASE_PROCESS.md`, but were not run: no signing key/identity decided and no published artifacts.
- [x] Installed-package dependency licenses verified — `docs/DEPENDENCIES.md` records version, declared licenses, and evidence command per package. Project = MIT (`LICENSE`, `NOTICE.md`). `qtpaths6 --query QT_VERSION` stayed `unverified` (executable missing); Qt version was confirmed by the `qt6-base` package. Dependency redistribution: out of scope (no published artifact).

## Evidence produced in Task 13 (2026-11-26)

Commands actually run, with their results:

- `cmake --preset release && cmake --build --preset release && ctest --preset release --output-on-failure` — exit 0; 115 build targets; `100% tests passed out of 11` (`Total Test time (real) = 3.80 sec`). Environment: GCC 16.2.1, Qt 6.12.1, KF6 6.32.0.
- `cmake --build --preset dev && ctest --preset dev --output-on-failure` — exit 0; `100% tests passed out of 11` (`5.12 sec`).
- `./build/release/bin/tst_automation_engine -v2` — new case `delayActionRejectsTarget()` with `PASS`; `Totals: 10 passed, 0 failed`. Confirms that `delay` with a non-empty `target` is rejected and that `delay||100` still saves.
- `clang-tidy` with filtered compile database (same approach as `.github/workflows/ci.yml`: remove `-mno-direct-extern-access` from 77 entries) over `find src -name '*.cpp'` — exit 0, 17 files processed, **149 warnings, 0 errors**. Most common categories: `readability-trailing-comma` (37), `cppcoreguidelines-pro-bounds-array-to-pointer-decay` (23), `performance-implicit-conversion-in-loop` (17). No warning points to lines changed in this task in the 17 analyzed `src/*.cpp` files (same CI scope); `tests/*.cpp` was not statically analyzed.
- `clazy`: the `clazy` 1.17 wrapper fails with `unsupported option '-p'`/`unknown argument '--quiet'` in this environment; `clazy-standalone -p /tmp/compile-db` on the same 17 files ran with exit 0, **34 unique warnings, 0 compile errors** (mainly `range-loop-detach` and `empty-qstringliteral`), with `-Wlogical-op` noise (GCC-only flag) with no impact.
- `appstreamcli validate --no-net org.linuxcontext.LinuxContext.metainfo.xml` — exit 0, "Validation successful: pedantic: 1". `desktop-file-validate org.linuxcontext.LinuxContext.desktop` — exit 0, no output. `msgfmt --check --check-header -o /dev/null po/linux-context.pot` — exit 0, 4 header warnings still with placeholder values (`PO-Revision-Date`, `Last-Translator`, `Language-Team`, `Language`). `python3 -c 'import json; json.load(open("CMakePresets.json"))'` — exit 0.
- `git clang-format --diff HEAD` — "clang-format did not modify any files", exit 0 (clean formatting diff).
- **Not run / unavailable (no invented success):** `qmllint` was not on `PATH` but exists at `/usr/lib/qt6/bin/qmllint` and ran in Phase 8 final verification (see section below); `flatpak-builder` is not installed (`command -v` does not find it); YAML validation with PyYAML failed locally with `ModuleNotFoundError: No module named 'yaml'` (CI installs `python-yaml`), so the two YAML files were not parser-validated on this machine; GitHub Actions is not runnable locally; Flatpak build not run; artifact signing requires key/credentials, and a **formal legal** license review (including dependency redistribution) needs a decision — the evidence-based declared-license review is already done (Quality item above); XWayland and GNOME/Sway/Hyprland backends require environments or POCs not available. At that point roadmap phases 7 and 8 were still open.

## Evidence produced in Phase 8 Tasks 1–3 (2026-11-28)

- `cmake --build --preset dev -j 4` — success; `clang-format -i tests/tst_schema_migrations.cpp` and `clang-format --dry-run --Werror` clean (Task 1).
- `./build/dev/bin/tst_schema_migrations` — `22 passed, 0 failed` (18 old slots + 2 new + `initTestCase`/`cleanupTestCase`), including `upgradesRepresentativeV1DatabaseThroughV6()` and `recoversFromCorruptLayoutRowWithRollback()` (Task 1).
- `ctest --preset dev` — `100% tests passed out of 21` (16.25 s in Task 2; 16.36 s in Task 3 verification, no code changes). No new CTest target: slots were added to the existing `schema-migrations` target.
- `LC_ALL=C pacman -Qi <package>` for 16 packages — all installed, real versions/licenses in `docs/DEPENDENCIES.md`; `qtpaths6 --query QT_VERSION` stayed `unverified` (executable missing), Qt version confirmed by `qt6-base` package (Task 2).
- Task 3: docs only (`docs/USER_GUIDE.md`, `docs/RELEASE_NOTES.md`, `docs/MIGRATION.md`, `docs/SUPPORT_POLICY.md`, `README.md`, this checklist); no C++/QML code, no rebuild needed. The real remote `origin https://github.com/NyaPuma/linux-context.git` supports the bug channel. Identity/reverse-DNS/domain remain **blocked**; Flatpak/CI/signing and unvalidated compositors remain `unverified`.

## Evidence produced in Task 4 — final QA (2026-11-28)

Only docs changed in this task: `docs/RELEASE_PROCESS.md` (new), `README.md`, `docs/ROADMAP.md` (Phase 8), `docs/TESTING.md`, this checklist, and small fixes in `docs/DEPENDENCIES.md`, `docs/MIGRATION.md`, `docs/SUPPORT_POLICY.md`, `docs/RELEASE_NOTES.md`, the Phase 8 design, and the Task 2 report. No new C++/QML code. Full logs in `/tmp/opencode/phase8qa/` (local, not versioned); counts in `docs/TESTING.md`.

- `cmake --preset dev && cmake --build --preset dev -j 4 && ctest --preset dev --output-on-failure` — exit 0, **21/21**, `Total Test time (real) = 16.87 sec`.
- `cmake --preset release && cmake --build --preset release -j 4 && ctest --preset release --output-on-failure` — exit 0, **21/21**, `18.91 sec`.
- `clang-format --dry-run --Werror tests/tst_schema_migrations.cpp`, `git clang-format --diff HEAD` (`no modified files to format`), and `git diff --check` — exit 0.
- `clang-tidy` and `clazy-standalone` with filtered compile DB (126 entries; GCC `-mno-direct-extern-access` flag removed) over 26 `src/**/*.cpp` files: all exit 0, **0 errors** (283 warning lines in clang-tidy; 418 in clazy, all pre-existing).
- `/usr/lib/qt6/bin/qmllint -E src/qml/*.qml` — exit 0, **0 errors**, 774 `unqualified` warnings and similar. The executable is not on `PATH`; the old claim that `qmllint` was not installed was outdated.
- `appstreamcli validate --no-net` → "✔ Validation successful: pedantic: 1"; `desktop-file-validate` → no output; `msgfmt --check --check-header` → 4 header warnings; `node --check` and `CMakePresets.json` JSON → OK.
- `build/dev/bin/plugin_tool --validate examples/plugins/*.json` — exit 0 for both manifests (`org.linuxcontext.exemplo.automacao` and `org.linuxcontext.exemplo.leitura`).
- `LC_ALL=C pacman --version` → `Pacman v7.1.0 - libalpm v16.0.1` (transcript added to Task 2 report); `kwin_wayland --version` → `kwin 6.8.3` (`kwin_x11` does not exist on this machine); declared-license review was completed in Task 2 — what remains is the formal legal review and the redistribution decision.
- **Not run in this task, with factual reason:** `git tag -s`/signing (no key and no decided identity), artifact `sha256sum` (no artifacts exist), Flatpak build (`flatpak-builder` missing), GitHub Actions (only runs on GitHub), local YAML validation (`yaml` module missing), other distributions/compositors (no environment). See `docs/RELEASE_PROCESS.md`.
