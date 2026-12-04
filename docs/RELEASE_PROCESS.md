# Release process — Linux Context 0.1.0

- Date: 2026-11-28 (updated on 2026-11-29 for the release candidate)
- Status: **technical preview**. No artifact was published or signed; no tag, signing, identity change, or version change in Phase 9.
- Validation environment: CachyOS/Arch, Qt 6.12.1, KF6 6.32.0, Plasma Wayland, KWin 6.8.3, GCC 16.2.1, CMake 4.5.1, Ninja 1.13.2.

This document describes what is reproducible on this machine and separates that from what is still **blocked**. The `0.1.0` number stays the same by explicit decision (Phase 8 design); a version change would need another decision. The app identity (`org.linuxcontext.LinuxContext`, domain `linuxcontext.org`) remains **provisional/blocked** until domain, trademark, and name-collision checks are confirmed — formal publication cannot move ahead while that is unresolved.

## 1. Configure, build, and test

The `dev` (Debug) and `release` (Release) presets are in `CMakePresets.json`. Configure and build each one before trusting the tests:

```sh
cmake --preset dev && cmake --build --preset dev -j 4 && ctest --preset dev --output-on-failure
cmake --preset release && cmake --build --preset release -j 4 && ctest --preset release --output-on-failure
```

Real output from this check (2026-11-28, `phase8-release` branch):

```text
dev:     100% tests passed out of 21   (Total Test time (real) =  16.87 sec)
release: 100% tests passed out of 21   (Total Test time (real) =  18.91 sec)
```

The 21 targets are the same in dev and release; the Phase 8 upgrade/recovery slots were added to the existing `schema-migrations` target, with no new CTest target. Full output is in `docs/TESTING.md` (Phase 8 section); the versioned transcript is in `docs/evidence/phase8-final-qa.log`. Raw logs stayed in `/tmp/opencode/phase8qa/` and are not versioned.

In Phase 9 (Task 8, 2026-11-29) the `.github/workflows/ci.yml` workflow also started configuring, building, and testing the `release` preset; local runs of both presets went back to **21/21**, with a full release build (76 targets). Phase 10 added the JS harness to CTest (**22/22**) and Phase 11 added `qml-layout-editor` (**23/23** in dev and release). The remote runs `https://github.com/NyaPuma/linux-context/actions/runs/46283717225` and `https://github.com/NyaPuma/linux-context/actions/runs/46306674576` finished 19/19 steps as `success`, but they **predate the Phase 11 commits**; CI for the current code on this branch has not run and no new run was requested.

## 2. Formatting and static analysis

Formatting uses the repo style; changed lines must pass the dry run:

```sh
clang-format --dry-run --Werror <changed C++ files>
git clang-format --diff HEAD
git diff --check
```

In this check: `clang-format --dry-run --Werror tests/tst_schema_migrations.cpp` (exit 0), `git clang-format --diff HEAD` → `no modified files to format` (exit 0), and `git diff --check` (exit 0).

`clang-tidy` and `clazy-standalone` need a filtered compile database: this machine uses GCC 16 and the `-mno-direct-extern-access` flag is not recognized by clang. The filtering is the same as the CI workflow (remove that flag from every entry):

```sh
python3 - <<'PY'
import json, os
db = json.load(open('build/dev/compile_commands.json'))
for entry in db:
    entry['command'] = entry.get('command', '').replace('-mno-direct-extern-access', '')
os.makedirs('/tmp/opencode/phase8qa/compile-db', exist_ok=True)
json.dump(db, open('/tmp/opencode/phase8qa/compile-db/compile_commands.json', 'w'), indent=1)
PY
FILES=$(find src -name '*.cpp' | sort)
clang-tidy -p /tmp/opencode/phase8qa/compile-db --quiet --warnings-as-errors= $FILES
clazy-standalone -p /tmp/opencode/phase8qa/compile-db $FILES
```

On this machine a single `clang-tidy` run over all 26 files is too slow. The reproducible variant used in the final check analyzes one file per invocation, in four parallel groups, without changing CHECKS or the compile database. In this check the compile database had 126 entries (126 filtered); all 26 `src/**/*.cpp` files were analyzed: `clang-tidy` and `clazy-standalone` finished with exit 0 and **0 errors**, only pre-existing style/complexity warnings and GCC-flag noise (`clang-tidy`: 283 warning lines; `clazy-standalone`: 418). Counts and method are in `docs/TESTING.md`. With the **original** compile database, clang rejects only `-mno-direct-extern-access` — a tool limitation, not a code issue.

The `clazy` 1.17 wrapper does not accept `-p`/`--quiet` in this environment; use `clazy-standalone`.

`qmllint` is not on `PATH`; the real executable is `/usr/lib/qt6/bin/qmllint`:

```sh
/usr/lib/qt6/bin/qmllint -E src/qml/*.qml
```

In this check: exit 0, **0 syntax errors**, and `unqualified` warnings for properties injected by C++ (count in `docs/TESTING.md`). The final validation is QML cache generation in dev/release builds and running in real Wayland. Since Task 8, `qmllint` (with fallback to `/usr/lib/qt6/bin/qmllint`) and `plugin_tool --validate examples/plugins/*.json` are CI steps; warnings are not suppressed and Phase 9 counts are in `docs/TESTING.md`.

## 3. Metadata, translation, and plugin validators

```sh
appstreamcli validate --no-net org.linuxcontext.LinuxContext.metainfo.xml
desktop-file-validate org.linuxcontext.LinuxContext.desktop
msgfmt --check --check-header -o /dev/null po/linux-context.pot
node --check src/infrastructure/kwin/script/contents/code/main.js
python3 -c 'import json; json.load(open("CMakePresets.json"))'
build/dev/bin/plugin_tool --validate examples/plugins/*.json
```

Real output in this check: `appstreamcli` → `✔ Validation successful: pedantic: 1` (exit 0); `desktop-file-validate` → no output (exit 0); `msgfmt` → exit 0 with 4 header warnings still using placeholder values (`PO-Revision-Date`, `Last-Translator`, `Language-Team`, `Language`); `node --check` → exit 0; `CMakePresets.json` → valid JSON; `plugin_tool` → exit 0 for `automation.json` (`org.linuxcontext.exemplo.automacao`) and `read-only.json` (`org.linuxcontext.exemplo.leitura`).

Local YAML validation for `.github/workflows/ci.yml` and `flatpak/...` was not possible on this machine: the Python `yaml` module is not installed (`ModuleNotFoundError`), even though CI installs it. It is not presented as validated.

## 4. Signed tag and checksums — procedure, NOT run

When there is a publishable release, confirmed identity, and a signing key decision:

```sh
git tag -s vX.Y.Z -m 'Linux Context vX.Y.Z'
git tag -v vX.Y.Z
git push origin vX.Y.Z
sha256sum <published artifacts> > SHA256SUMS
sha256sum -c SHA256SUMS
```

**Not run in this phase.** There is no decided signing key/identity, no published artifacts, and the domain/trademark has not been confirmed. Creating a signed tag here would require credentials the user did not provide and would make a blocked identity look resolved. The `git tag -s` command above is the one to use **at publication time**, not evidence from this delivery. Same for `sha256sum`: the commands are reproducible, but there are no published files to apply them to.

## 5. Publication

Formal publication is blocked by: (a) provisional identity/reverse-DNS/domain; (b) no real proof of concept on GNOME/Sway/Hyprland (Phase 7); (c) missing flatpak-builder, remote CI, and signing key; (d) native packages tested only on Arch/CachyOS. Until then, `0.1.0` is just a technical preview built from source.

## 5.1 RC blocker classification (2026-11-29)

Phase 9 evidence does not remove the blockers above: it only gives some of them a real status. Classification uses `verified`, `partial`, and `blocked`, without promoting `unit-tested` to compositor proof or one physical screen to two monitors. Item-by-item detail is in `docs/RELEASE_CHECKLIST.md`.

| Blocker / criterion | Classification | Phase 9 evidence and limit |
|---|---|---|
| Build/test dev + release and local CI checks | `verified` | 21/21 in RC, 22/22 after Phase 10, and **23/23** after Phase 11 in each preset; local workflow steps (qmllint, manifests, metadata) run. Remote CI only has runs `46283717225` and `46306674576` (19/19 each, before Phase 11), not a run of the current code. |
| Atomic draft, `0700`/`0600`, migration 7/repeat, triggers, and consent cost | `verified` (`unit-tested`) | Tasks 1–5; SQLite trigger rollback, symlink rejected and `strace`, repeat after restart with current consent, 0.115 ms/read. |
| Real cycle on Plasma Wayland | `verified` (`actual compositor verification`) | Task 7: new IDs/PIDs, exact geometry, and D-Bus logs in `docs/evidence/p7-real-kwin-*.log`. |
| `listDisplays` and profile restore | `partial` | Task 7 on one screen (`eDP-1`, empty serial, `desktopCount:1`, 5 rules); by auto-select and by ID. |
| Two physical monitors, mixed scaling, non-empty serial, topology, and multi-screen restore | `blocked` (`unverified`) | No session with two physical monitors; the two-screen virtual KWin remains `virtual`. |
| `Weak`/`Probable`/ambiguity in a real session | `partial` | Fail-closed only `unit-tested`; no case promoted in a real session. |
| Automatic triggers in the compositor | `verified` | Phase 10 Task 7: `SessionStart`, `FileAppeared`, and `Timer` fired in the real app on Plasma Wayland (`actual compositor verification`); documented limits: UI state labels and `Timer` re-entry < 60 s remain `unverified`/`unit-tested`. |
| `Light` theme | `partial` | Historical symptom not reproduced; global palette declared, no attributable visual change. |
| Identity/domain, signing/tag/artifacts, Flatpak/native packages, and POCs on other compositors | `blocked` | Unchanged from Phase 8; see sections 4 and 5 and the "What was NOT run" table. |

### Phase 11 reconciliation (2026-11-30)

- **External shortcuts:** `yourShortcutGotChanged`/`yourShortcutsChanged` are now mirrored at runtime with no polling and no write to the daemon (ADR-0013). `virtual` evidence in product code compiled in a helper (`docs/evidence/p11-shortcut-external-change.md`); `unverified` inside the GUI process, in the live-session kcm, and for `setShortcut` without a signal.
- **QuickTest:** `qml-layout-editor` in CTest (3 cases; 23/23 in dev and release), no pixel-diff; the table above reflects the current count.
- **AT-SPI:** tree read with `pyatspi` in an isolated KWin (`virtual`, `docs/evidence/p11-atspi.md`); confirmation dialog and window "Remover regra" not exercised/not reached; live-session AT-SPI remains `unverified`.
- **Hardware:** one physical output `eDP-1` (`1920x1080@60`, scale 1) observed with `kscreen-doctor -o` and `wayland-info` (`docs/evidence/p11-hardware.md`); two physical monitors, mixed scaling, non-empty serial, and dynamic topology remain `unverified`/`blocked`. No virtual output was created in Phase 11 and no `virtual` run was promoted to `actual compositor verification`. The four ADR-0007 levels remain.

## What was NOT run on this machine (and why)

| Item | Status | Factual reason |
|---|---|---|
| Artifact signing / `git tag -s` | **not run** | No key, credentials, or decided identity; no published artifact |
| Flatpak build | **not run** | `flatpak-builder` is not installed; the manifest in `flatpak/` is a skeleton (window control is not available in the sandbox) |
| GitHub Actions (remote CI) | **not run** | It only runs on GitHub; local execution was not reproduced. `ci.yml` exists, but local YAML validation failed because the `yaml` module is missing |
| Other distributions | **not run** | Only Arch/CachyOS is available on this machine; Debian/Fedora/etc. remain `unverified` |
| Other compositors (X11, GNOME, Sway, Hyprland) | **not run** | No real sessions; only investigation adapters and fake IPC servers (`unit-tested`) |
| Automated QML suite | **run in Phase 11** (`qml-layout-editor`, 3 cases, 23/23) | The Phase 10 blocker was overcome with context properties before `create()`; it runs `offscreen` in CTest. There is no pixel-diff and no on-physical-screen render proof — the UI is still exercised in real Wayland sessions |
| Formal legal review / license redistribution | **not run** | The **package-declared license** review is done in `docs/DEPENDENCIES.md`; reading the legal texts and deciding on redistributing dependencies needs a separate decision |

The four evidence levels (`unit-tested`, `simulated backend`, `actual compositor verification`, `unverified`) keep the meaning defined in `docs/decisions/ADR-0007-instance-and-hardening.md`. No fake-backend result is presented as compositor proof. Item-by-item status is in `docs/RELEASE_CHECKLIST.md`; the commands and full output from this check are in `docs/TESTING.md`.
