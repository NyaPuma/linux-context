# Desktop Integration 0.1.0 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

> 2026-11-29 sync: the 45 steps below were marked `[x]` based on commits
> `e8e2268..e784944` (work completed); the historical content was not changed.

**Goal:** Validate and harden the real integrations from Phase 10 — KWin multi-output, automatic triggers, global shortcuts, QML/a11y, CI, and evidence — without adding new features.

**Architecture:** Fixes stay in the existing layers (engine/triggers, `GlobalShortcutManager`, repositories, QML model); real validation uses isolated KWin sessions (two-output virtual and one-screen live) with isolated data/config and deterministic markers. No business logic moves into QML and no other compositor adapter is enabled.

**Tech Stack:** C++20, Qt 6.12, KF6, Kirigami, SQLite, KWin Script/D-Bus, CMake/Ninja presets `dev`/`release`, CTest/Qt Test, Qt Quick Test, qmllint, clang-format/tidy, `kwin_wayland --virtual --output-count 2`, `kwin-mcp` in live/virtual session.

**Spec:** `docs/superpowers/specs/2026-11-29-desktop-integration-design.md`

## Global Constraints

- Do not publish, tag, sign, change identity (`Linux Context`, `org.linuxcontext.LinuxContext`, `linuxcontext.org`), or change version (`0.1.0` technical preview).
- Do not enable GNOME/Sway/Hyprland in production; do not add native plugins, root, network, telemetry, accounts, or arbitrary shell.
- Do not promote `Weak`/`Probable`; restore stays all-or-nothing and fail-closed; do not invent screen information.
- Keep the four evidence levels: `unit-tested`, `simulated backend`, `actual compositor verification`, `unverified`. Virtual KWin is never proof of a physical monitor.
- `SessionStart` = the Linux Context app starting, never system login; do not change this meaning.
- Do not touch the user's real windows, shortcuts, or config; use isolated XDG_DATA_HOME/XDG_CONFIG_HOME and your own PIDs.
- After each task: `cmake --build --preset dev`, `ctest --preset dev`, clang-format on changed C++, qmllint on changed QML; separate commit.
- Local baseline: `e8e2268`, Debug 21/21, Release 21/21; CI `46283717225` 19/19 success.

## Review Focus

1. **A refusal consumes cooldown:** a run refused because of consent/disabled must not block a new valid attempt for 5 s — test with a non-zero cooldown in Task 1.
2. **Shortcut changed externally:** a sequence that matches the cache but was removed in KGlobalAccel must not be accepted — test with a seam in Task 2.
3. **ID from another workspace:** `saveProfile`/`saveUserRule`/`saveAutomation` must not delete records from another context — isolation test in Task 3.
4. **Broken `userRuleId` reference:** a missing ID must not be saved silently — rejection test in Task 3.
5. **Multi-output inventory:** order must not become identity when names/serials exist; a missing/incomplete output must not produce invented information — C++ test and virtual session in Tasks 4 and 6.
6. **Themes:** a dark background with dark text in the `Light` theme must not be reported as fixed without reproduction — matrix and screenshots in Task 9.

---

### Task 1: Cooldown for refused runs

**Files:**
- Modify: `src/application/automation_engine.cpp` (`run`, `refuseRun`, `createPending` calls)
- Test: `tests/tst_automation_engine.cpp`

**Interfaces:**
- Consumes: `AutomationEngine::createPending(..., bool countAsStart)`, `canStart()`, `m_lastStartByKey`.
- Produces: refusals caused by `enabled == false` or missing consent do not record `m_lastStartByKey`; runs that actually start still record it.

- [x] **Step 1: Failing test** — slot `refusedRunDoesNotConsumeCooldown()`: with `engine.setCooldownMs(5000)` (default), save a consented manual automation, run once and expect `Completed`; then save a disabled version and run it, expect `Refused`; re-enable and run again **without waiting 5 s**; confirm the third run is not refused by cooldown (`status != Refused`, log does not contain "cooldown") and that `launcher.targets` has the new action.
- [x] **Step 2: Check RED** — `cmake --build --preset dev && ctest --preset dev -R automation-engine --output-on-failure`; expected: third run refused.
- [x] **Step 3: Fix** — in `run()`, pass `countAsStart=true` to `createPending()` only after it passes `canStart()` and the `enabled`/consent checks; `refuseRun()` still creates a `Refused` run but does not mark a start. Keep messages in Portuguese.
- [x] **Step 4: Check GREEN** — `cmake --build --preset dev && ctest --preset dev -R automation-engine --output-on-failure`, then `ctest --preset dev`.
- [x] **Step 5: Commit** — `git add src/application/automation_engine.cpp tests/tst_automation_engine.cpp && git commit -m "fix: do not consume cooldown on refused runs"`.

### Task 2: Stale global shortcut cache

**Files:**
- Modify: `src/application/global_shortcut_manager.cpp:90-94` (`setShortcut`)
- Test: `tests/tst_global_shortcuts.cpp`

**Interfaces:**
- Consumes: `isGlobalShortcutAvailable()`, `registerShortcut()`, `storedShortcut()`, `m_sequences`, test seam for an existing external conflict.
- Produces: `setShortcut()` never accepts just because it matches `m_sequences`; it validates availability and read-back again.

- [x] **Step 1: Failing test** — slot `cachedSequenceStillRequiresKGlobalAccelValidation()`: use the existing external-conflict seam to make `isGlobalShortcutAvailable()`/`storedShortcut()` fail **after** the sequence is already in `m_sequences`; call `setShortcut(workspaceId, sameSequence)`; verify `false` and an error message in Portuguese.
- [x] **Step 2: Check RED** — `cmake --build --preset dev && ctest --preset dev -R global-shortcuts --output-on-failure`.
- [x] **Step 3: Fix** — remove the early return on `m_sequences.value(workspaceId) == normalized`; keep the internal duplicate check, but re-apply `isGlobalShortcutAvailable()` and the read-back before updating `m_sequences` and emitting signals.
- [x] **Step 4: Check GREEN and idempotence** — the existing same-sequence test still passes when KGlobalAccel confirms ownership; run `ctest --preset dev -R global-shortcuts`, then the full suite.
- [x] **Step 5: Commit** — `git add src/application/global_shortcut_manager.cpp tests/tst_global_shortcuts.cpp && git commit -m "fix: revalidate cached global shortcut with KGlobalAccel"`.

### Task 3: Workspace scope and `userRuleId` validation

**Files:**
- Modify: `src/infrastructure/workspace_repository.cpp` (`saveProfile`, `saveUserRule`, `saveAutomation`)
- Modify: `src/presentation/workspace_list_model.cpp` (`saveLayoutDraft`)
- Test: `tests/tst_workspace_repository.cpp`, `tests/tst_workspace_list_model.cpp`

**Interfaces:**
- Consumes: `resolvedRecordId()`, `LayoutProfile::rules[].selector.userRuleId`, `UserMatchRule::id`, `WorkspaceRepository::userRules()`.
- Produces: `DELETE` by `id AND workspace_id` in the three write methods; `saveLayoutDraft()` rejects a user-rule ID that does not exist in the workspace.

- [x] **Step 1: Failing tests** — (a) in `tst_workspace_repository.cpp`, slot `saveMethodsDoNotOverwriteAnotherWorkspace()`: create two workspaces, save profiles/rules/automations in the first, call `saveProfile`/`saveUserRule`/`saveAutomation` with the first workspace's IDs and the second workspace's `workspaceId`; confirm the first keeps its records; (b) in `tst_workspace_list_model.cpp`, slot `saveLayoutDraftRejectsDanglingUserRuleId()`: save a draft with a selector `userRuleId` that does not exist; confirm `false` and an error in Portuguese, and that no profile was saved.
- [x] **Step 2: Check RED** — `cmake --build --preset dev && ctest --preset dev -R 'workspace-repository|workspace-list-model' --output-on-failure`.
- [x] **Step 3: Implement** — limit the `DELETE`s by `id` and `workspace_id` (the workspace is the entity's workspace); in `saveLayoutDraft()`, after resolving IDs and before writing, collect IDs from `draftRules` and reject any non-empty `selector.userRuleId` that is not in that set. Do not change `validateLayoutDraft()` (shape only).
- [x] **Step 4: Check GREEN** — `cmake --build --preset dev && ctest --preset dev -R 'workspace-repository|workspace-list-model' --output-on-failure`, then the full suite.
- [x] **Step 5: Commit** — `git add src/infrastructure/workspace_repository.cpp src/presentation/workspace_list_model.cpp tests/tst_workspace_repository.cpp tests/tst_workspace_list_model.cpp && git commit -m "fix: scope repository writes and validate user rule ids"`.

### Task 4: Multi-output test coverage and JS harness

**Files:**
- Modify: `tests/CMakeLists.txt`
- Modify: `tests/tst_window_protocol.cpp`
- Create (if needed): C++ test helper to call `KWinWindowBackend::listDisplays()` in a real session
- Test: `ctest`, harness `tests/js/kwin-restore-atomicity.cjs`

**Interfaces:**
- Consumes: `KWinWindowBackend::listDisplays()`, protocol `org.linuxcontext.kwin.v2`, `DisplayInfo`.
- Produces: a CTest for real `listDisplays()` (with skip if there is no compositor) and registration of the JS atomicity harness.

- [x] **Step 1: Add slots** in `tests/tst_window_protocol.cpp`: (a) `liveListDisplaysReturnsNonInventedInventory()` — if `KWinWindowBackend` is `Supported`, call `listDisplays()` and confirm each item has a non-empty name, `width > 0`, `height > 0`, `scale > 0`, and `desktopCount > 0`, and that the item count matches the compositor inventory when available; otherwise `QSKIP` with a reason; (b) `displayInventoryRejectsPartialEntries()` — JSON with one invalid output among two valid ones must return an empty/failed inventory, never invent the missing output.
- [x] **Step 2: Verify** — `cmake --build --preset dev && ctest --preset dev -R window-protocol --output-on-failure`; the live test should skip in CI with no compositor and pass in a KWin session.
- [x] **Step 3: Register JS harness** — with `find_program(NODE_EXECUTABLE node)` in `tests/CMakeLists.txt`, add `add_test(NAME kwin-js-restore-atomicity COMMAND ${NODE_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/js/kwin-restore-atomicity.cjs)` only if found; verify `ctest -N | grep kwin-js`. In CI without Node, the test is not registered and that is documented.
- [x] **Step 4: Verify suite** — `ctest --preset dev` with the new count; record the exact test count.
- [x] **Step 5: Commit** — `git add tests/CMakeLists.txt tests/tst_window_protocol.cpp && git commit -m "test: cover real display inventory and JS restore atomicity"`.

### Task 5: Two-output virtual KWin environment and `listDisplays`

**Files:**
- Create: `docs/evidence/p10-two-output-kwin-virtual.md`
- Modify: `docs/INTEGRATION_PROCEDURE.md`, `docs/TESTING.md`, `docs/capability-matrix.md`

**Interfaces:**
- Consumes: `kwin_wayland --virtual --output-count 2`, `dbus-run-session`, `wayland-info`, protocol v2.
- Produces: a reproducible procedure and `virtual` evidence of `listDisplays()` with two outputs; never `actual compositor verification`.

- [x] **Step 1: Build the environment** — create a documented script/commands: `dbus-run-session -- env XDG_RUNTIME_DIR=/tmp/opencode/p10-runtime XDG_CONFIG_HOME=/tmp/opencode/p10-config kwin_wayland --virtual --output-count 2 --socket p10-kwin`; confirm with `wayland-info` that there are two outputs and record names/resolutions/scales. Do not kill or move the user's windows.
- [x] **Step 2: Run `listDisplays()`** — connect the app to the virtual compositor with isolated data, call `listDisplays()`, and save the raw response; verify two entries, stable names in the session, valid numeric values, no invented information, and that array order is not used as identity when names exist.
- [x] **Step 3: Classify evidence** — write `docs/evidence/p10-two-output-kwin-virtual.md` with date, commands, outputs, PIDs, and the `virtual` label; update `INTEGRATION_PROCEDURE.md`, `TESTING.md`, and `capability-matrix.md` without promoting to `actual compositor verification`.
- [x] **Step 4: Commit** — `git add docs/evidence docs/INTEGRATION_PROCEDURE.md docs/TESTING.md docs/capability-matrix.md && git commit -m "docs: reproduce two-output virtual KWin display inventory"`.

### Task 6: Multi-output profile restore and negative cases

**Files:**
- Modify: `docs/evidence/p10-two-output-kwin-virtual.md`, `docs/TESTING.md`, `docs/capability-matrix.md`
- Possibly modify: `src/application/activation_service.cpp`, `src/application/layout_compatibility.cpp`, `src/infrastructure/kwin/script/contents/code/main.js` + matching tests, **only if** the real run shows a defect.

**Interfaces:**
- Consumes: profiles saved in the workspace, `restoreWorkspaceLayout()` and `restoreWorkspaceLayoutForProfile()`, `LayoutCompatibility::check()`.
- Produces: real (virtual) evidence of multi-output restore by auto-select and by ID; a minimal fix if multi-output profile identity is wrong.

- [x] **Step 1: Real scenario** — in the two-output virtual compositor, create a context with two test windows, one on each output; capture and save a profile; close **only** those windows; relaunch, get new IDs/PIDs; restore by auto-select and then by ID; record geometry and output before/after.
- [x] **Step 2: Negative cases** — exercise missing output, incompatible resolution/scale, swapped order, missing selector, and ambiguous selector; verify fail-closed and all-or-nothing; confirm that `Weak`/`Probable` never move windows.
- [x] **Step 3: Decide on a fix** — if the multi-output profile is assigned to a single output (identity of the first `rule`) and that prevents a correct restore, apply the minimal fix in `LayoutCompatibility`/`activation_service` to consider all identities present in the rules, with a regression test; if it does not reproduce, do not change code.
- [x] **Step 4: Classify and document** — update `TESTING.md`, `capability-matrix.md`, and `ROADMAP.md` with `virtual` for two outputs; physical screen stays `unverified` for multi-output; screenshots and logs in `docs/evidence/`.
- [x] **Step 5: Commit** — `git add docs && git commit -m "docs: validate virtual multi-output profile restore"`.

### Task 7: Automatic triggers in a real run

**Files:**
- Create: `docs/evidence/p10-automation-triggers.md`
- Modify: `docs/TESTING.md`, `docs/USER_GUIDE.md`
- Possibly modify: `src/application/automation_trigger_dispatcher.cpp` + `tests/tst_automation_triggers.cpp` **only if** a real defect is reproduced.

**Interfaces:**
- Consumes: `registerTriggers(true/false)`, `AutomationEngine::history()`, isolated SQLite database.
- Produces: real evidence for SessionStart/FileAppeared/Timer and consent/dedupe/cooldown behavior.

- [x] **Step 1: SessionStart** — with an isolated profile, save an enabled automation with consent and a `delay` action, close the app normally, relaunch, and confirm exactly one `Completed` run in the SQLite history; open a second instance and confirm it does not fire again; edit and save another automation (`registerTriggers(false)`) and confirm no new fire.
- [x] **Step 2: FileAppeared** — create the watched file, confirm one run; generate repeated notifications and confirm no duplicates; delete and recreate and confirm a new fire; pre-create the file before registering and confirm it does not fire; test missing parent folder, symlink, and consent revocation while running; stop the dispatcher with an active watcher.
- [x] **Step 3: Timer** — with a real minimum interval (60 s), confirm periodic runs, re-registration without accumulation, cooldown/re-entry, and revocation; shut down cleanly.
- [x] **Step 4: Classify** — write `docs/evidence/p10-automation-triggers.md` with commands, times, run IDs, and results; mark each trigger as `actual compositor verification` or `unit-tested`; fix any real defect with a regression test and a separate commit inside this task.
- [x] **Step 5: Commit** — `git add docs && git commit -m "docs: record real automation trigger execution"`.

### Task 8: Real global shortcuts and safe activation

**Files:**
- Create: `docs/evidence/p10t8-global-shortcuts.md`
- Modify: `docs/TESTING.md`, `docs/capability-matrix.md`
- Possibly modify: `src/application/global_shortcut_manager.cpp` if a real defect is observed.

**Interfaces:**
- Consumes: `GlobalShortcutManager::setShortcut()`, `KGlobalAccel`, D-Bus `invokeShortcut`, `settingsModel.confirmBeforeActivate`.
- Produces: real evidence of registration/conflict/idempotence/cleanup and confirmation during shortcut activation.

- [x] **Step 1: Registration and conflict** — in a `dbus-run-session` with an isolated `kglobalacceld` and a disposable sequence, register a shortcut for one workspace; try the same shortcut in a second independent process and confirm it is not silently stolen; confirm the error in the app; repeat the same registration (idempotence) and a duplicate across workspaces; remove the workspace and confirm cleanup.
- [x] **Step 2: Persistence and activation** — restart the app with the same isolated config and confirm the shortcut comes back; trigger via D-Bus with `confirmBeforeActivate=true` and observe the confirmation dialog and the correct workspace; confirm that an old workspace ID does not activate another context.
- [x] **Step 3: External change** — try to observe a change made by kcm while the app is running; if there is no reliable API, document `unverified`/needs refresh or restart. Do not change the user's real shortcuts.
- [x] **Step 4: Document** — write `docs/evidence/p10t8-global-shortcuts.md` and update `TESTING.md`/`capability-matrix.md`; no change to confirmation behavior.
- [x] **Step 5: Commit** — `git add docs && git commit -m "docs: record real KGlobalAccel integration"`.

### Task 9: Themes, AT-SPI, and final doc reconciliation

**Files:**
- Modify: `src/qml/LayoutEditor.qml` (only `Accessible.description` on remove buttons, if missing)
- Modify/README/docs: `README.md`, `docs/ROADMAP.md`, `docs/TESTING.md`, `docs/INTEGRATION_PROCEDURE.md`, `docs/capability-matrix.md`, `docs/SECURITY_AUDIT.md`, `docs/RELEASE_CHECKLIST.md`, `docs/RELEASE_PROCESS.md`, `docs/USER_GUIDE.md`, `docs/RELEASE_NOTES.md`, `docs/superpowers/plans/2026-11-29-release-candidate.md`
- Test/evidence: `docs/evidence/p10-theme-a11y.md`, screenshots in `docs/screenshots/`

**Interfaces:**
- Consumes: evidence from Tasks 1–8 and the doc audit in `/tmp/opencode/p10-docs-audit.md`.
- Produces: an honest theme matrix, AT-SPI coverage for removals, synced Phase 9 tracking, consistent documentation.

- [x] **Step 1: Theme matrix** — in a live session with isolated `XDG_CONFIG_HOME`, test and capture: BreezeLight + `System`, BreezeDark + `System`, one explicit light/dark preference, and one runtime change; record `org.kde.desktop` style (and `Fusion` only if available). Check TextField/SpinBox/ComboBox/buttons/dialogs and empty/populated states; do not claim `Light` is fixed without reproduction.
- [x] **Step 2: AT-SPI** — check names/descriptions/states/focus for the profile and rule remove buttons, confirmation/cancel, and focus after removal; add `Accessible.description` to remove buttons if missing; `qmllint src/qml/*.qml`.
- [x] **Step 3: QuickTest** — check whether `Qt6::QuickTest` integrates without production changes; if it does, add one small stable test for validation/removal and register it in CTest; if not in a reasonable time, document the blocker with the command you tried. Do not use pixel diff.
- [x] **Step 4: Reconciliation** — mark the 47 Phase 9 plan checkboxes based on existing commits and add a sync note; add a Task 8 section to `TESTING.md`; fix the `qmllint` heading/claims, `README.md:191-193`, `INTEGRATION_PROCEDURE.md` date, `RELEASE_NOTES.md` date, "next phase Phase 6", case counts, and "superseded by ADR-0012" notes in old ADRs. Keep historical evidence.
- [x] **Step 5: Verify** — `cmake --build --preset dev`, `ctest --preset dev`, `cmake --build --preset release`, `ctest --preset release`, `git diff --check`, `qmllint`; confirm the updated remote CI (`gh run view`), URL, and counts in the final report.
- [x] **Step 6: Commit** — `git add README.md docs src/qml && git commit -m "docs: reconcile phase 10 evidence and tracking"`.

## Final verification

1. Debug and Release: configure/build/ctest with exact counts.
2. clang-format on changed lines (`git clang-format --diff 87ead69 -- <files>`); `qmllint`; `clang-tidy` when applicable.
3. Whole-branch review by an independent subagent before any merge.
4. Merge to `main` and push only after a clean review; no tag, signing, or Release. Final report A–I with the GitHub Actions URL and explicit classifications.
