# Proposed roadmap

Phases are product milestones, not calendar estimates. Only mark something as done after the code, tests, and docs exist.

## Phase 0 — product and technical validation

- [ ] Collect use cases from KDE, GNOME, and wlroots users.
- [ ] Review existing tools and define what makes this one different.
- [ ] Build a small proof-of-concept KWin Script that can list and move a window.
- [ ] Record behavior with one monitor, two monitors, scaling, and multiple virtual desktops.
- [x] Define the policy for Wayland sessions without a compatible backend (local detection and an explicit matrix, Task 11).

**Output:** a report on what is realistically possible and a decision on the `WindowManagerBackend` contract.

## Phase 1 — context management (base included, still to finish)

- [x] Initial SQLite persistence.
- [x] Create, list, and remove contexts.
- [x] Edit and duplicate contexts.
- [x] Manual ordering, favorites, tags, and search.
- [x] Schema migrations and migration tests.
- [x] JSON import/export with validation and versioning.
- [x] Complete management UI: editor with icon/color/tags, confirmation before removal, empty/loading/error/success states, keyboard navigation, accessible names, and a panel with real compositor capabilities.

The `org.linuxcontext.workspace` format, schema 1, includes the context, launch entries, window layout, and automations. Import checks type, version, size (maximum 1 MiB), paths, and arguments before writing, and it runs inside a transaction: invalid files do not change the database.

**Output:** a useful context organizer even without window control.

## Phase 2 — apps, files, and URLs

- [x] `LaunchEntry` model with `.desktop` ID, arguments, working folder, and order.
- [x] App discovery through XDG Desktop Entry files.
- [x] Open files and folders through the right APIs.
- [x] Open URLs in the default browser.
- [x] Preview the action sequence before activating it.
- [x] Show success, failure, missing app, and timeout for each item.
- [x] UI editor for launch entries (add, edit, remove, and reorder), with validation and a reused preview.
- [x] Tests with real apps and paths that contain spaces/special characters.

`.desktop` entries are parsed without a shell: `Exec` values with shell metacharacters, explicit shells, unknown field codes, or invalid paths are rejected. The only exception is `flatpak run <id>` with a validated identifier. Launching uses `QProcess::start(program, arguments)`; the 30 s timeout and cancellation apply to starting each action, not to the lifetime of the launched app.

**Output:** a context can prepare apps and work materials without touching windows.

## Phase 3 — KDE Plasma 6 / Wayland

- [x] Define the protocol between the main service and the KWin Script (`org.linuxcontext.kwin.v1`, ADR-0004; replaced by v2 in Phase 3.1, ADR-0006).
- [x] Install/update the script per user without root privileges.
- [x] List windows with IDs that stay stable during the session (`window.internalId`).
- [x] Capture frame geometry, screen, desktop, and move/resize permissions.
- [x] Restore positions with tolerance for windows that open later (missing windows are reported, never faked).
- [x] Detect windows that cannot be moved/resized and return an explicit `Failed`.
- [x] Capture/restore buttons in the UI and automatic restore at the end of activation, with an explicit backend state and safe refusal when the backend is not validated.
- [x] Reliable restore through persistent selectors: limited wait with progress/cancel, deterministic matching, and an explicit failure before moving any window (Phase 3.1, Tasks 1-6).
- [x] Documentation (ADR-0006), 14 acceptance cases with tests, and full dev/release verification, static analysis, validators, and screenshots in a real Wayland session (Phase 3.1, Task 7).
- [x] Global one-to-one matching assignment (`Exact`/`High`), with a conservative ambiguous failure and no movement for `Weak`/`Probable` (Phase 3.2, Task 1).
- [x] Single instance with `org.linuxcontext.App.Raise()`, documented focus limit, and script unload by the loaded path on clean shutdown (Task 2).
- [x] D-Bus hardening (peer UID, protected `NextCommand`, 64 KiB limit) and `0600` on SQLite/KConfig, with a documented KWin script exception (Task 3).
- [x] Real close→reopen→restore cycle on Plasma Wayland, with both success and explicit failures recorded and a reproducible procedure (Task 4).
- [x] Two-screen probe in a real **virtual** KWin: `output.name`, `unavailable`, and spatial reorder; no claim about physical monitors (Task 5).
- [x] ADR-0007, security finding disposition, final dev/release QA, and report (Task 6).
- [ ] Test with Qt, GTK, XWayland, and transient windows.
- [ ] Handle monitor topology and scaling changes (Phase 16: full topology model, strict compatibility, transactional capture, logical-origin delta remap, and UI implemented and `unit-tested`; validation with two physical monitors/mixed scaling remains `unverified` on this host — only 1 physical output `eDP-1`).

**Status:** backend, v3 protocol, installer, capability matrix, and proof in a real session are done (KWin 6.8.3, `build/dev/bin/linux-context` showing "Backend kwin-wayland pronto"); GTK/XWayland/transient windows and topology/scaling changes remain open and are documented in `docs/capability-matrix.md`. Phase 3.1 added the v3 protocol, persisted selectors (migration 4, schema 2), and all-or-nothing restore, with progress in `activationService.layoutProgress`. Phase 3.2 added global assignment, the single instance with `Raise()` (a second instance raises the first and exits with code 0 — it does not show "Backend indisponível"), script unload by the loaded path, D-Bus/`0600` limits, the real live-session cycle, and the two-screen probe in virtual KWin. The real focus limit of `Raise()` is documented in ADR-0007: KWin may refuse to transfer focus. On 2026-11-27, final QA: dev **15/15** (2.92 s in the original run, 3.76 s in a later run, and 2.94 s in the final fix-wave check), release **15/15** (4.79 s originally and 2.59 s in the final check), `git clang-format --diff HEAD` clean, clang-tidy 0 errors (174 diagnostics across 20 files), clazy 0 errors, qmllint 0 syntax errors (469 warnings), metainfo/.desktop validators with no errors; evidence in `docs/screenshots/` and `docs/evidence/`. Four evidence levels (`unit-tested`, `simulated backend`, `actual compositor verification`, `unverified`) are kept in ADR-0007 and the matrix; no fake-backend result is presented as compositor proof.

## Phase 4 — layouts and rules

- [x] Visual layout editor (Kirigami form; validation in C++; UI opened and read by AT-SPI in real Wayland — `docs/screenshots/task5-*.png`; `unit-tested` + real UI).
- [x] Profiles per monitor and resolution (migration 5; `layout_profiles` belongs to the workspace; serial → name → legacy index; `unit-tested`, including recapture without deleting profiles).
- [x] Rules by class/app ID and title, with explicit criteria (`UserMatchRule` by exact match, no wildcards/regex; `user-rule:<id>` reason; `unit-tested`).
- [x] Map windows to virtual desktops (`desktopCount` from `workspace.desktops.length` via `listDisplays`, current argument is authoritative, and the profile desktop is applied during restore; `unit-tested`, no real multi-desktop switch).
- [x] Detect incompatible layouts and a recovery mode (`LayoutCompatibility::check()` fails closed before moving windows; `restoreWorkspaceLayoutForProfile()` to try again after editing; `unit-tested`). The editor now connects the **Restaurar este perfil** button to that invokable.
- [x] Export/import preserves profiles and rules (`exportWorkspaceToFile` loads both from the repository and passes them explicitly to the serializer with no default values; model-level round-trip test — `unit-tested`).
- [x] The editor connects `userRuleId` on window rules and supports removing saved profiles/rules; removal is limited to the workspace in the call (`unit-tested`; the new interaction has not been rechecked by AT-SPI in real Wayland).

**Status:** implemented and closed on 2026-11-27 (Tasks 1-6, commits `086efb4..b024551` and documentation/QA closeout). Export `schemaVersion: 3` (`profiles`/`matchRules`; imports 1/2/3) and transactional SQLite migration 5 with FK only to `workspaces`. Final QA: dev **16/16** and release **16/16**, static analysis and validators clean (commands and real output in `docs/TESTING.md`). The final fix wave fixed profile/rule export, wired `userRuleId`, restore, and removal in the editor, and hardened removal by workspace; 16/16 stayed green. Decisions and limits are in `docs/decisions/ADR-0008-layout-rules.md`.

Still **to verify / to do** (not marked as done): `listDisplays` and profile restore gained real KWin evidence on 2026-11-29 (Phase 9, Task 7, **one** physical screen); two physical monitors, mixed scaling, a non-empty `outputSerial`, GTK/XWayland/transient windows with profiles, real switching between multiple desktops, and AT-SPI recheck in real Wayland for the remove buttons and the `userRuleId` field are still to verify (the **Restaurar este perfil** button was rechecked in Task 7). `saveLayoutDraft` became atomic in Phase 9 (Task 1), and the historical dark-fields symptom in the `Light` theme did not reproduce in Task 6 (the global palette stayed as a declarative guard, with no attributable visual change). None of this is presented as validated two-physical-monitor support.
A recapture replaces the current profile rules and now reports that in `layoutStatus` (there is no `userEdited` flag).

**Output:** reusable, configurable layouts with versioned persistence and explicit failure; recommended next phase: real multi-monitor/mixed-scaling validation and editor hardening, without promoting GNOME/Sway/Hyprland production capabilities or plugin execution.

## Phase 5 — automation

- [x] Typed action model (`launch`, `delay`, `setDesktop`, `openUrl`), with typed variables, conditions by id, and limited delays (`unit-tested`).
- [x] Visual sequence editor with preview, save, draft run and saved-sequence run, and cancel (`actual compositor verification` of the UI in Task 4).
- [x] `Text`/`Number`/`Path` variables with `${name}` substitution, `Equals`/`NotEquals`/`IsSet`/`IsUnset` conditions evaluated in C++, and read-only `lc.*` reserved names (`unit-tested`).
- [x] Manual and session triggers; `SessionStart` registers all active automations with valid consent, across all workspaces (`unit-tested`).
- [x] File (parent folder with name filter) and timer triggers, with consent per revision and a re-read before each trigger (`unit-tested`; no automatic trigger observed firing in the compositor).
- [x] History (up to 50 runs), logs, cancel, and safe repeat only for `Completed` runs, with a new UUID, 5 s cooldown, and re-entry blocked (`unit-tested`; "Repetir" button exercised in the UI in real Wayland in Task 4).
- [x] Per-action permissions (`permissionsVersion` 0 legacy / 1 explicit) and confirmation for destructive operations (`unit-tested`; visible warning in Task 4).

**Output:** a useful, auditable, and predictable automation engine.

**Status (closed on 2026-11-28, Tasks 1-5, code in `64da716..bbdb209`, final docs in `ee21b49`, final correction pass and QA numbers in `5afdaf8`):** schema 4 and transactional SQLite migration 6 with preservation of v5 automations in legacy mode. Final QA: dev **17/17** targets (6.90 s) and release **17/17** (6.54 s), with `automation-engine` 32 cases and `automation-triggers` 12 cases; `git clang-format --diff HEAD` and `git diff --check` clean, `clang-tidy` with filtered compile DB no errors, `clazy-standalone` no errors, and validators clean (commands and output in `docs/TESTING.md`). Four evidence levels unchanged: `unit-tested` for engine, triggers, migration 6, and schema 4; `simulated backend` in tests with fake repository and launcher; `actual compositor verification` for the editor and the save/repeat flow in real Plasma Wayland (screenshots and transcript in the Task 4 report); `unverified` for automatic triggers fired by the compositor and any other-compositor backends. Repeat after an engine restart became `unit-tested` in Phase 9 (Task 3, migration 7). Decisions and limits are in `docs/decisions/ADR-0009-automation-completion.md` and ADR-0012: orphan condition ids in legacy records are rejected on save (no cleanup migration), the consent warning is inaccurate for a new automation, `consentValid()` reads SQLite on the UI thread — measured at 0.115 ms/read and kept on purpose —, drafts and legacy runs with no stored source are not repeatable, and `setDesktop` still has no backend. At that point the recommended next phase was Phase 6; **Phase 6 and Phase 7 are closed** and current work is Phase 10, without starting GNOME/Sway/Hyprland or plugin execution.

## Phase 6 — customization and plugins

- [x] Themes and visual variants: `System`/`Light`/`Dark`, `Comfortable`/`Compact` density, and `List`/`Grid` view, with preferences saved in KConfig.
- [x] Configurable confirmation before activation and a configurable local shortcut for the first context.
- [x] Configurable global shortcuts: `GlobalShortcutManager` with `KF6::GlobalAccel`, stable objectName per context, rejection of internal duplicates/external conflicts, `sync()` on startup and after list changes, and save through the same confirmation dialog as the local shortcut.
- [x] Quick actions and context menus.
- [x] Plugin API with version and declared capabilities (JSON metadata, `apiVersion` 1).
- [x] Developer tools and plugin examples.
- [x] Trust and extension-disable management (explicit trust, per-plugin enable, persistence in user KConfig).

**Status (closed on 2026-11-28, Tasks 1-4, code in `8acd690..365dc65`; decision in `docs/decisions/ADR-0010-extensibility.md`):** manifests discovered in `$XDG_DATA_HOME/linuxcontext/plugins/*.json` are limited to 256 KiB (limit shared with the CLI in `PluginManifest::maxManifestBytes`), validated (reverse-DNS ID, `apiVersion` 1, closed capability list), with duplicate IDs ignored during discovery, and shown on the **Plugins** page. Trust requires a warning dialog; trusting does not enable, and removing trust disables. State is stored in `$XDG_CONFIG_HOME/linuxcontext-pluginsrc`. **No native plugin code is loaded or executed** — the API is declarative and execution is still undecided.

**Task 1 — global shortcuts:** saved per context in Preferences with `KF6::GlobalAccel` and triggered through the same preview/confirmation flow as normal activation (the manager emits `globalActivationRequested`, QML routes it to `activateWorkspace`). There is no default shortcut; internal duplicates and sequences taken by other apps are rejected without stealing them; persistence is read back after registration and tested with a new manager. `sync()` on startup and after `modelReset` restores/removes actions. Real cross-process conflict, kcm changes in real time, and the custom component name remain `unverified`/to test (the virtual seam covers the conflict decision).

**Task 2 — quick actions:** each context has a "Acções rápidas" button and a right-click context menu with activate, capture, restore, favorite, duplicate, archive/restore, and remove, in that order. The actions only call invokables and dialogs that already existed; activate uses the preview/confirmation flow and remove uses the confirmation dialog. QML adds no business rules. `actual compositor verification` in real Plasma Wayland with screenshots in `docs/screenshots/task2-*.png`; details and limits are recorded in `docs/TESTING.md`. Dark theme, 150% scaling, arrow/Enter inside the menu, and some AT-SPI observations did not produce a committed artifact.

**Task 3 — plugin tools:** `tools/plugin_tool.cpp` (binary `build/dev/bin/plugin_tool`) reuses `PluginManifest::parse` and the 256 KiB limit in `--validate` and `--template`, without loading code; duplicate-ID rejection belongs only to discovery. Two declarative manifests in `examples/plugins/` and the guide in `docs/PLUGIN_DEVELOPMENT.md` document fields, `apiVersion` 1, capabilities, and trust. Verified with `ctest --preset dev` and example validation through the CLI.

**Final QA (Task 4):** dev **19/19** (7.06 s) and release **19/19** (6.76 s); `git clang-format` and `git diff --check` clean, `clang-tidy`/`clazy-standalone` with filtered compile DB no errors, `qmllint -E` no syntax errors (645 known warnings), and `appstreamcli`/`desktop-file-validate`/`msgfmt`/`node --check` validators clean; examples validated by the CLI. No new screenshots: the `task2-*.png` evidence is from Task 2. Commands, output, and evidence levels are in `docs/TESTING.md`; decisions in `docs/decisions/ADR-0010-extensibility.md`. At that point Phase 7 had not started (see section below) and no plugin code was executed.

**Final fix wave:** `kglobalaccel` is now listed in the README and CI; the global-shortcut tests have an in-memory seam and `QSKIP` only the two cases that require `kglobalacceld`, keeping 19/19 in dev (7.11 s) and release (8.99 s) and 19/19 with no daemon (8.92 s; `global-shortcuts`: 8 cases pass and 2 skip — Qt Test totals count `initTestCase`/`cleanupTestCase` as `10 passed`). Evidence levels and limits were corrected in `docs/capability-matrix.md`, `docs/TESTING.md`, `docs/SECURITY_AUDIT.md`, `docs/PLATFORM_SUPPORT.md`, and `docs/decisions/ADR-0010-extensibility.md`.

**Output:** an extensible ecosystem without coupling the core to plugins.

## Phase 7 — other Linux environments

- [ ] GNOME backend with proven use cases: there is only an investigation adapter that reports `Unsupported` with an explanation (Task 3); no documented window API without a Shell extension, no D-Bus, and no real-session POC.
- [ ] wlroots/Hyprland/Sway backends with claimed support: Sway has a POC-gated A1/B1/C1 integration (Phase 14, ADR-0014) and Hyprland has a POC-gated A1/B1/C1 integration (Phase 15, ADR-0015), both unit-tested with fake IPC and selected in `main.cpp`, but **with no production capabilities announced** and no real POC; the global matrix still does not announce Sway/Hyprland capabilities.
- [x] Compositor detection and an explicit capability matrix, without claiming unsupported support (Task 11).
- [x] Compatibility matrix by compositor/version/capability, with four evidence levels and a next POC step per row (Tasks 3-4; `docs/capability-matrix.md`, ADR-0011; updated by ADR-0014/ADR-0015).
- [ ] Automated tests in virtual machines and real sessions: only fake IPC servers in QtTest (`unit-tested`); no non-Plasma compositor was installed, started, or observed.

**Status (Tasks 1-4, code `e331b39..2876ab4` + final docs/QA):** `DesktopEnvironment::detect()` identifies Plasma (Wayland/X11), GNOME Wayland, Sway, and Hyprland from local environment variables; `CompositorBackends::capabilities()` only returns capabilities for Plasma Wayland. The Sway/i3 and Hyprland adapters read documented IPC and test framing/contracts against `QLocalServer`; window IDs are session-only. The GNOME adapter does not use D-Bus and fails explicitly.

**Phase 14/15 update:** Hyprland backend implemented and unit-tested; production capabilities disabled; real-compositor validation `unverified`. Sway and Hyprland now have POC-gated paths (typed builder, C1 dispatch/restore, empty A1 in production), but **there is no real proof of concept**: no Sway, Hyprland, or GNOME session ran on this machine and no non-KWin row moved out of `unverified`. Hyprland: `.socket.sock` only, version >= 0.57.0 for writes, no invented serial, names with spaces rejected by the `[A-Za-z0-9_.:-]` allowlist, no shell/`exec_cmd`/`exec_raw`/`keyword`/arbitrary Lua.

Final QA: dev **21/21** (15.34 s) and release **21/21** (15.15 s), `git clang-format --diff HEAD` and `git diff --check` clean, `clang-tidy` and `clazy-standalone` with filtered compile DB (26 files, 0 errors), `qmllint -E`, `appstreamcli`, `desktop-file-validate`, and `msgfmt` no errors; commands and real output in `docs/TESTING.md` and `docs/evidence/phase7-final-qa.log`. The four evidence levels (ADR-0007) remain: fake IPC server is `unit-tested`, never compositor evidence. Decisions and sources are in `docs/decisions/ADR-0011-portability.md`, ADR-0014, and ADR-0015.

**Output:** investigation and tested IPC contracts, without claiming broader Linux coverage; Phase 8 (release) preparation was completed, but publishing depends on a real POC per compositor.

## Phase 8 — release

- [x] Security and privacy audit (`docs/SECURITY_AUDIT.md`) and review of licenses **declared by installed packages** with real evidence in `docs/DEPENDENCIES.md` (16 packages). A formal legal review and dependency redistribution remain out of scope.
- [x] Database upgrade and recovery tests: representative v1 → v6 with workspaces/layouts/profiles/rules/automations preserved and explicit rollback on corrupt JSON (Migration 4). There is no published v1 database, so there is no upgrade from a real release.
- [x] Tool-validated metadata: AppStream metainfo, SVG icon, and translation template (POT). User guide, release notes, and migration guide are present and were reviewed by reading, not validated by a tool.
- [x] Release process documented in `docs/RELEASE_PROCESS.md`, with reproducible build/test/validation commands, `git tag -s` and `sha256sum`, and with unrun items marked.
- [x] Support policy and bug channel with no required telemetry: `docs/SUPPORT_POLICY.md` and GitHub Issues derived from the real remote.
- [ ] **Blocked:** name, reverse-DNS identifier, and domain confirmed. `org.linuxcontext.LinuxContext` and `linuxcontext.org` are provisional; without that there is no publication.
- [ ] Flatpak and native packages for priority distributions. Only the `flatpak/org.linuxcontext.LinuxContext.yaml` skeleton exists; `flatpak-builder` is not installed and no build ran. Only Arch/CachyOS was tested.
- [ ] Remote CI and signed artifacts. The `.github/workflows/ci.yml` workflow exists, but GitHub Actions does not run locally (local YAML validation failed because the `yaml` module is missing); there is no signing key and no published artifacts.
- [ ] Real POCs on GNOME/Sway/Hyprland and Plasma X11 (Phase 7): no sessions were run; no support is claimed.

**Partial status (Task 13):** metainfo validated with `appstreamcli validate --no-net` ("Validation successful: pedantic: 1"), `desktop-file-validate` clean, `msgfmt --check --check-header` finished with 4 header warnings, `CMakePresets.json` valid as JSON, icon installed via CMake and `.desktop` updated, POT generated from `i18n()` calls in QML, Flatpak skeleton manifest, CI workflow on Arch/KF6, and security audit with explicit residual risks. In that task, `cmake --preset release` + build + `ctest --preset release` passed (11/11, 3.80 s) and the `dev` preset went back to 11/11 (5.12 s); `clang-tidy` (filtered compile DB, 17 files) finished with 149 warnings and 0 errors and `clazy-standalone` with 34 unique warnings and 0 errors; `git clang-format --diff HEAD` is clean. `qmllint` and `flatpak-builder` were not installed, PyYAML was not available locally, and GitHub Actions does not run locally; artifact signing needs credentials and a **formal legal** license review (the declared-license review was completed in Task 2) needs a decision. At that point Phases 7 and 8 were still open; Phase 7 later added investigation adapters (section above), but **with no real POC** — XWayland and the GNOME/Sway/Hyprland backends still require environments that are not available.

**Final status (Task 4, 2026-11-28):** release preparation completed on the `phase8-release` branch, with real evidence — `cmake --preset dev` + build + `ctest --preset dev --output-on-failure` **21/21** (16.87 s) and `release` **21/21** (18.91 s); `clang-format --dry-run --Werror`, `git clang-format --diff HEAD`, and `git diff --check` clean; `clang-tidy` and `clazy-standalone` on 26 `src/**/*.cpp` files with filtered compile DB (126 entries, 0 errors); `/usr/lib/qt6/bin/qmllint -E` no syntax errors; `appstreamcli`, `desktop-file-validate`, `msgfmt` (4 header warnings), `node --check`, and `plugin_tool --validate examples/plugins/*.json` no errors. Commands and output are in `docs/TESTING.md` and disposition in the checklist. **Not** run: `git tag -s`/signing, Flatpak, remote CI, local YAML validation, or tests on other distributions — see `docs/RELEASE_PROCESS.md`. Identity/domain and per-compositor POCs remain blocked; publication did not happen in this phase.

## Phase 9 — release candidate

- [x] `saveLayoutDraft` in a single SQLite transaction, without deleting profiles/rules missing from the draft; explicit removal is already available in the UI (Task 1; `unit-tested`).
- [x] Data folder `0700` with symlink rejected and `0600` SQLite/KConfig files, without changing the global `umask` (Task 2; `unit-tested` and `strace`; residual risk for recreated sidecars documented).
- [x] Migration 7 with persisted run source: repeat after an engine restart uses the current automation and consent from the DB; legacy history with no source and drafts are not repeatable (Task 3; `unit-tested`).
- [x] Hardened triggers: canonicalized parent folder, recheck before firing, dedupe, one timer per id, and warning on `addPath()` failure (Task 4; `unit-tested`).
- [x] Measure synchronous consent reads and keep the decision documented (Task 5).
- [x] Explicit window palette in QML, with the observed limitation recorded (Task 6): the historical symptom did not reproduce and no visual change was attributable to the binding.
- [x] CI with build/test in `dev` and `release`, `qmllint`, and example-manifest validation; local checks done, GitHub Actions not run (Task 8).
- [x] Repeat the real close→reopen→restore cycle on Plasma Wayland with windows launched only by the procedure; record new IDs/PIDs, before/after geometry, AT-SPI labels, screenshots, and D-Bus log (Task 7, 2026-11-29; `actual compositor verification`, one physical screen).
- [x] `listDisplays` against real KWin: `eDP-1`, `1920x1080`, `scale:1`, `desktopCount:1`, `serialNumber:""`; profile saved with 5 rules (Task 7; `actual compositor verification`).
- [x] Profile restore on real KWin on one screen: by automatic selection (**Repor janelas**) and by ID (**Restaurar este perfil**), with exact geometry restored and `Disposição reposta: 5 janela(s) [backend: supported]` (Task 7).
- [ ] Two **physical** monitors, mixed scaling, non-empty `outputSerial`, dynamic topology, and multi-screen profile restore: `unverified`. The installed `kwin-mcp` does not expose `output_count`; the two-screen virtual KWin from Phase 3.2 is still labeled `virtual` and is not proof of physical monitors.
- [ ] `Weak`/`Probable`/ambiguity in a real session: no promotion observed; fail-closed remains `unit-tested`.

**Status (Task 7, 2026-11-29):** docs and evidence only — no code change; `cmake --build --preset dev` -> `ninja: no work to do.` The procedure in `docs/INTEGRATION_PROCEDURE.md` was repeated in a live session with PIDs and isolated data in `/tmp/opencode/task7`; the two pre-existing windows kept their ID/caption/geometry. Profile `5f0d1615-d40c-4f2f-9955-23b7b9afd40a` (`eDP-1`) was created by the real capture and restored through both paths. Evidence in `docs/evidence/p7-real-kwin-{dbus,geometry}.log` and `docs/screenshots/p7-*.png`; details and levels in `docs/TESTING.md` and `docs/capability-matrix.md`. No physical multi-monitor support is claimed; publication, identity, and other-compositor POCs remain as in Phase 8.

**RC status (Tasks 1–8, 2026-11-29):** `ctest --preset dev` and `ctest --preset release` were **21/21** on that date; Phase 10 (Task 5) registered the JS harness in CTest and the suite became **22/22** in dev and release. Technical preparation is done, but the honest classification is **partial**: verified for persistence/permissions/repeat/triggers (`unit-tested`) and for the real cycle on one screen; partial for the `Light` theme and for real-session matching cases; blocked/unverified for two physical monitors, mixed scaling, non-empty `outputSerial`, other compositors, remote CI/signing, and identity/domain. Decisions in ADR-0012 and item-by-item classification in `docs/RELEASE_CHECKLIST.md` and `docs/RELEASE_PROCESS.md`. No tag, signing, or publication; version `0.1.0` unchanged.

## Phase 10 — real integration and multi-output reliability (2026-11-29)

- [x] Isolated, reproducible KWin environment with two virtual outputs; real `listDisplays()` with two entries (`Virtual-0`/`Virtual-1`), label **`virtual`** (Task 5).
- [x] Multi-output profile restore in virtual KWin: capture with windows on different outputs, close/reopen with new IDs/PIDs, restore by automatic selection and by ID, before/after geometry and `outputName`; output-order swap resolved by name (Task 6).
- [x] Negatives in virtual KWin: missing and ambiguous selector with explicit failure and all-or-nothing; missing output, incompatible resolution, and incompatible scale fail closed (Task 6).
- [x] Suspected multi-output profile-identity defect assessed: observed in the save (`Virtual-0`), but **not** blocking restore — v2 commands use each rule's own identity. No code change or new test, per design decision 5.

## Phase 17 — Alternative window identity (2026-12-03 / 2026-12-04)

- [x] Fallback by `resourceClass` when `desktopFileName` is missing/unusable, without creating a parallel matcher: central app identity reused by `score()`, `appPresentByRule`, and ordinals (ADR-0017).
- [x] A known `desktopFileName` conflict blocks fallback and promotion; `High` only in Case A (`sameApp + windowRole + resourceClass/resourceName`) and Case B (`sameApp + normalizedTitle` exact), with global 1-to-1 fail-closed assignment (ADR-0006/0007).
- [x] Phase 17.1 defect fixed: `UserMatchRule` cannot bypass a `desktopFileName` conflict between selector and window; `sameAppIdentity` is applied before rule-based promotion.
- [x] Unit/integration coverage: matcher (fallback in both directions, conflict, class alone, ambiguity, user rules), `ActivationService` (restore with alternative identity and blocked by rule conflict), `WindowStartupTracker` (late event without `desktopFileName`, ambiguity, conflict).
- [x] Persistence/compatibility: no SQLite migration or JSON/export schema bump; `WindowSelector` fields were already persisted. The KWin script already exposes `desktopFileName/resourceClass/resourceName/windowRole`.
- [ ] Real KWin Wayland validation with a GTK/XWayland window without a usable `desktopFileName`: `unverified` (no suitable window was identified/automated in this session without installing apps).

**Evidence:** `unit-tested` and `simulated backend` in Qt/C++ tests; `actual compositor verification` for this specific case was not obtained; real GTK/XWayland recovery without `desktopFileName` remains `unverified`.
