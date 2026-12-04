# Release Candidate 0.1.0 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

> 2026-11-29 sync: the 47 steps below were marked `[x]` based on commits
> `0ca2740..e8e2268` (work completed); the historical content was not changed.
> **Phase 10/Task 9 update:** the "theme fixed with the evidence obtained" claim in Step 1
> below is **superseded** — the historical symptom did not reproduce and no `Light` theme fix
> is claimed. See `docs/evidence/p10-theme-a11y.md` and ADR-0012 §D.

**Goal:** Make the `0.1.0` technical preview a technical Release Candidate for Plasma 6/Wayland, with atomic persistence, repeat after restart, permissions, Debug+Release CI, a readable UI in the light theme, and honest documentation.

**Architecture:** Fixes stay in the existing layers (SQLite repositories, C++ engine/triggers, Q_INVOKABLE models, presentation QML). No new dependencies, services, native plugins, root, network, signing, or tags. Real validation in KWin/Kirigami is done in the live session with artifacts and an explicit evidence classification.

**Tech Stack:** C++20, Qt 6.12, KDE Frameworks 6, QML/Kirigami, CMake/Ninja presets `dev`/`release`, CTest/Qt Test, clang-format/tidy, qmllint, `kwin-mcp` in live session.

**Spec:** `docs/superpowers/specs/2026-11-29-release-candidate-design.md` (includes the builder-check decisions).

## Global Constraints

- Do not publish a release, create a tag, sign artifacts, or change identity (`Linux Context`, `org.linuxcontext.LinuxContext`, `linuxcontext.org`).
- Do not enable Sway/Hyprland/GNOME adapters in production; keep them `unverified`.
- Do not change the global `umask`; do not require root; do not add telemetry/network/sync.
- Do not promote `Weak`/`Probable` matches; fail closed and all-or-nothing on restore.
- Do not present a fake backend, virtual KWin, or simulated session as proof of a real/physical compositor.
- After each task: `cmake --build --preset dev`, `ctest --preset dev`; changed C++ goes through `clang-format`; changed QML goes through `qmllint`.
- Error messages and visible labels stay in Portuguese, like the rest of the project.
- Separate commits per task, with a short `feat:`/`fix:`/`docs:`/`ci:` message.

## Review Focus

1. **Failure in the middle of a draft:** if the second write fails, none of the earlier writes may persist — test with a SQLite `RAISE(ABORT)` trigger in task 1.
2. **Profile/rule ID from another workspace:** it must not delete or reassign records from another context — isolation test in task 1.
3. **Files and folders with wide permissions or a symlink:** opening must fail or fix only the app's own folder — test in task 2.
4. **Repeat after restart:** old history with no saved source must not be repeatable; revoked consent must block — tests in task 3.
5. **`Light` theme:** text fields/spinboxes must have a light background and dark text; real visual test + `qmllint` in task 6.
6. **CI that "passes" without testing Release:** both matrices must configure, build, and run `ctest` — check in task 8 (local + workflow reading).

---

### Task 1: Atomic layout draft persistence

**Files:**
- Modify: `src/infrastructure/workspace_repository.h` (new public declaration)
- Modify: `src/infrastructure/workspace_repository.cpp` (transactional implementation)
- Modify: `src/presentation/workspace_list_model.cpp:752-767` (`saveLayoutDraft` uses the new method)
- Test: `tests/tst_workspace_repository.cpp`, `tests/tst_workspace_list_model.cpp`

**Interfaces:**
- Consumes: `insertProfile(const LayoutProfile&, const QString&, QString*)`, `insertUserRule(const UserMatchRule&, const QString&, QString*)`, `LayoutProfile`, `UserMatchRule`, `WorkspaceListModel::validateLayoutDraft`.
- Produces: `bool WorkspaceRepository::saveLayoutDraft(const QString& workspaceId, const QList<LayoutProfile>& profiles, const QList<UserMatchRule>& rules, QString* error = nullptr);` — a single transaction; IDs with a different workspace are treated as new (`QUuid`); profiles/rules missing from the draft are **not** deleted.

- [x] **Step 1: Write a failing transaction test** in `tests/tst_workspace_repository.cpp`, slot `saveLayoutDraftRollsBackWholeDraftOnFailure()`: create a workspace, seed 1 profile + 1 rule, create a SQLite trigger `BEFORE INSERT ON match_rules ... SELECT RAISE(ABORT, 'inject')`, call `saveLayoutDraft` with 2 new profiles and 2 new rules, verify `false`, non-empty error, and that reading returns exactly the seeded records. Remove the trigger at the end.
- [x] **Step 2: Confirm it fails** — `cmake --build --preset dev && ctest --preset dev -R workspace-repository --output-on-failure`; expected: compile failure because the method does not exist.
- [x] **Step 3: Implement** `WorkspaceRepository::saveLayoutDraft()`: one transaction; for each profile/rule do `DELETE ... WHERE id = :id AND workspace_id = :workspace_id` followed by `insertProfile`/`insertUserRule` with the call's `workspaceId`; rollback on any failure; return SQLite error in `error`.
- [x] **Step 4: Isolation test** in `tests/tst_workspace_list_model.cpp`, slot `saveLayoutDraftKeepsOtherWorkspaceRecords()`: create two workspaces, save profiles/rules in the first, call `saveLayoutDraft` on the second with IDs from the first; confirm the first keeps its records and the second gets new IDs. Adjust `WorkspaceListModel::saveLayoutDraft()` to resolve all IDs once (`resolvedRecordId` with each workspace's existing lists) and call the new repository method.
- [x] **Step 5: Verify** — `cmake --build --preset dev && ctest --preset dev -R 'workspace-repository|workspace-list-model' --output-on-failure`; expected: PASS.
- [x] **Step 6: Commit** — `git add src/infrastructure/workspace_repository.{h,cpp} src/presentation/workspace_list_model.cpp tests/tst_workspace_repository.cpp tests/tst_workspace_list_model.cpp && git commit -m "fix: make layout draft saves atomic"`.

### Task 2: Directory permissions and SQLite sidecars

**Files:**
- Modify: `src/infrastructure/file_permissions.h` (directory helper)
- Modify: `src/infrastructure/database.cpp` (`open`, `restrictFilePermissions`)
- Test: `tests/tst_schema_migrations.cpp`

**Interfaces:**
- Consumes: `FilePermissions::restrictToOwner(const QString&)`, `QFileInfo::isSymLink()`.
- Produces: `bool FilePermissions::ensurePrivateDirectory(const QString& path, QString* error = nullptr)` — rejects a symlink, creates if needed, applies `0700` only to the given directory, returns a readable error.

- [x] **Step 1: Failing tests** in `tests/tst_schema_migrations.cpp`: (a) `databaseFilesAreOwnerOnly()` — after `initialize()`, confirm `QFile::permissions()` on the DB and, if they exist, `-wal`/`-shm` include `ReadOwner|WriteOwner` and do not include group/other bits; (b) `symlinkedDataDirectoryIsRejected()` — create a real directory and a symlink to it, open `Database` on the symlink path, confirm `open/initialize` returns `false` and the error mentions folder/symlink.
- [x] **Step 2: Confirm they fail** — `cmake --build --preset dev && ctest --preset dev -R schema-migrations --output-on-failure`; expected: failure in the new slots.
- [x] **Step 3: Implement** `ensurePrivateDirectory()` in `file_permissions.h`; in `Database::open()`, call it with `QFileInfo(m_path).absolutePath()` before opening, failing with an error; pre-create `-wal`/`-shm` with `QFile` and apply `0600`; keep `restrictFilePermissions()` after `PRAGMA journal_mode = WAL` and after migrations.
- [x] **Step 4: Verify** — `cmake --build --preset dev && ctest --preset dev -R schema-migrations --output-on-failure`; expected: PASS. Confirm no `chmod` is applied to parents of `XDG_DATA_HOME`.
- [x] **Step 5: Commit** — `git add src/infrastructure/file_permissions.h src/infrastructure/database.cpp tests/tst_schema_migrations.cpp && git commit -m "fix: enforce private data directory and SQLite sidecars"`.

### Task 3: Persistent repeat after restart

**Files:**
- Modify: `src/domain/automation_action.h` (`AutomationRun`: two source fields)
- Modify: `src/infrastructure/database.cpp` (migration 7)
- Modify: `src/infrastructure/automation_repository.cpp` (`saveRun`, `history`)
- Modify: `src/application/automation_engine.cpp` (constructor, `repeat`, `runHistory`)
- Test: `tests/tst_automation_engine.cpp`, `tests/tst_schema_migrations.cpp`

**Interfaces:**
- Consumes: `AutomationRepository::history()`, `saveRun()`, `WorkspaceRepository::automations()`, `AutomationEngine::run()`.
- Produces: `AutomationRun::sourceWorkspaceId`, `AutomationRun::sourceAutomationId` (QString, empty for drafts/legacy records); `AutomationEngine::repeat()` now uses the current automation from the DB and **current** consent, never the original run's boolean.

- [x] **Step 1: Failing tests** in `tests/tst_automation_engine.cpp`: (a) slot `repeatWorksAfterEngineRestart()` — save a `manual` automation with a `launch` action, run it, expect `Completed`, destroy the engine, create a new `AutomationEngine` over the same repositories, call `repeat(runId)` and confirm a new UUID, `Completed`, and a new launch; (b) slot `legacyHistoryWithoutSourceIsNotRepeatable()` — manually insert a row into `automation_history` with no source, build an engine and confirm `repeat()` returns empty with an error that explains the missing source; (c) add in `tests/tst_schema_migrations.cpp` a check that migration 7 creates the two columns with `DEFAULT ''` and that a legacy DB with data migrates without loss.
- [x] **Step 2: Confirm they fail** — `cmake --build --preset dev && ctest --preset dev -R 'automation-engine|schema-migrations' --output-on-failure`.
- [x] **Step 3: Migration and persistence** — add 7 to the version list and `runMigration(7)` with `ALTER TABLE automation_history ADD COLUMN source_workspace_id TEXT NOT NULL DEFAULT ''` and `source_automation_id` likewise; `saveRun` writes the two fields; `history()` reads the two columns (`SELECT id, started_at, finished_at, status, log, source_workspace_id, source_automation_id`).
- [x] **Step 4: Engine** — in the constructor, for each run with a non-empty `sourceAutomationId`, fill `m_runSources` with `qMakePair(Automation{id, workspaceId}, false)` and `m_keyByRunId` with the automation id; in `finish()`, copy the source fields from `PendingRun` to the saved `AutomationRun`; in `repeat()`: require a `Completed` run, non-empty source, existing and `enabled` automation; for triggers that require consent, require `consentGiven && consentRevisionAtGrant == consentRevision` on the loaded entity; call `run(stored, stored.id, {}, needsConsent(kind))`; in `runHistory()`, use `sourceAutomationId` for `isDraft`/`repeatable`. Drafts still have an empty source and are not repeatable.
- [x] **Step 5: Review consent** — update `repeatReevaluatesPermissionsAndConsent()` and `repeatRequiresCompletedAndCreatesNewUuid()` for the new contract (current consent, not the old run's consent); confirm `repeatRefusesWhenSourceUnavailable()` still passes.
- [x] **Step 6: Verify** — `cmake --build --preset dev && ctest --preset dev -R 'automation-engine|schema-migrations' --output-on-failure`; then full `ctest --preset dev`.
- [x] **Step 7: Commit** — `git add src/domain/automation_action.h src/infrastructure/database.cpp src/infrastructure/automation_repository.cpp src/application/automation_engine.cpp tests/tst_automation_engine.cpp tests/tst_schema_migrations.cpp && git commit -m "fix: persist automation run source for repeat after restart"`.

### Task 4: Trigger lifecycle hardening

**Files:**
- Modify: `src/application/automation_trigger_dispatcher.cpp` (register and fire `FileAppeared`/`Timer`)
- Test: `tests/tst_automation_triggers.cpp`

**Interfaces:**
- Consumes: `AutomationPathGuard::insideAllowedRoots()`, `AutomationEngine::run()`, `allowedNow()`.
- Produces: registrations with an explicit `status` when the path is not safe; `FileAppeared` always uses the canonicalized parent directory and revalidates the path before firing; `Timer` replaces previous timers in the same `registerTriggers()`.

- [x] **Step 1: Failing tests** in `tests/tst_automation_triggers.cpp`: (a) slot `fileTriggerRejectsParentSymlinkSwap()` — create an allowed file, register the trigger, replace the parent directory with a symlink outside the allowed roots, create a new file and confirm no extra run happens and status becomes `trigger path invalid/unavailable`; (b) slot `timerRebuildReplacesOldTimers()` — with `engine.setCooldownMs(0)`, register a 100 ms timer, change `triggerIntervalMs` to 200 ms, register again and wait 350 ms with `QTRY_VERIFY_WITH_TIMEOUT`; confirm at most 2 runs (one new timer, not the old one accumulated).
- [x] **Step 2: Confirm they fail** — `cmake --build --preset dev && ctest --preset dev -R automation-triggers --output-on-failure`.
- [x] **Step 3: Implement** — in `registerFileAppeared()`, store the canonicalized directory (`QFileInfo(...).absolutePath()` → `QDir::canonicalPath()`), also check `safeTriggerPath()` against the canonicalized directory; in `onDirectoryChanged()`, revalidate `safeTriggerPath(m_paths.value(id))` and the current canonicalized directory before `fire()`, and dedupe repeated events for the same file; in `registerTimer()`, validate limits and ensure one timer per id; report `addPath()` failure with `qCWarning` including the path.
- [x] **Step 4: Verify** — `cmake --build --preset dev && ctest --preset dev -R automation-triggers --output-on-failure`; confirm existing consent-revoked and `SessionStart` tests still pass.
- [x] **Step 5: Commit** — `git add src/application/automation_trigger_dispatcher.cpp tests/tst_automation_triggers.cpp && git commit -m "fix: harden automatic trigger lifecycle"`.

### Task 5: Measure synchronous consent reads

**Files:**
- Test: `tests/tst_automation_triggers.cpp`
- Docs (after real measurement): `docs/TESTING.md`

**Interfaces:**
- Consumes: `AutomationTriggerDispatcher::registeredTriggers()`, `AutomationEngine::consentValid()`.

- [x] **Step 1: Measurement test** — slot `synchronousConsentChecksStayCheap()`: with one saved workspace/automation, measure with `QElapsedTimer` 50 public calls to `AutomationEngine::consentValid()` and 50 reads of `WorkspaceRepository::automations()` (the work `allowedNow()` does), print `qDebug()` with the average and confirm `< 100 ms` total (generous limit, only to catch a pathological regression). `allowedNow()` is private: do not expose it just for the test.
- [x] **Step 2: Verify** — `cmake --build --preset dev && ctest --preset dev -R automation-triggers -V`; record the measured value.
- [x] **Step 3: Decision** — if the value is < 1 ms per call, keep synchronous reads (immediate revocation) and document the measurement in `docs/TESTING.md`; otherwise, stop and record the problem instead of making everything async without evidence.
- [x] **Step 4: Commit** — `git add tests/tst_automation_triggers.cpp docs/TESTING.md && git commit -m "test: measure synchronous consent lookups"`.

### Task 6: Readable `Light` theme in the editor and QML verification

**Files:**
- Modify: `src/qml/Main.qml` (window's shared palette) and/or `src/qml/LayoutEditor.qml` (only if the cause is not global)
- Test/evidence: `qmllint`, real capture in Plasma Wayland

**Interfaces:**
- Consumes: `SettingsModel` properties `textColor`, `backgroundColor`, `highlightColor`, `highlightedTextColor`, `disabledTextColor`, `applicationPalette`.

- [x] **Step 1: Reproduce** — start the app in a real Wayland session with the `Light` theme (isolated profile), open "Editor de disposição", add a profile, and observe background/text in `Controls.TextField`/`SpinBox`. Save a screenshot in `docs/screenshots/` named `p9-light-editor-before.png` (or record the blocker with the command used).
- [x] **Step 2: Fix** — explicit `ApplicationWindow` palette binding in `src/qml/Main.qml` (`palette.window`, `palette.windowText`, `palette.base`, `palette.text`, `palette.button`, `palette.highlight`, `palette.highlightedText`) to the colors exposed by `settingsModel`; if editor controls ignore the window palette, apply the same set once in a shared component inside `LayoutEditor.qml` and use it in the fields, without duplicating bindings on every page.
- [x] **Step 3: Check syntax** — `/usr/lib/qt6/bin/qmllint src/qml/*.qml`; expected: no errors.
- [x] **Step 4: Visual check** — repeat step 1 in `Light` and `Dark` themes; save `p9-light-editor-after.png`/`p9-dark-editor-after.png` and describe the observed contrast in `docs/TESTING.md`. Also check the empty state (no profiles), long content, and that buttons are still keyboard-accessible.
- [x] **Step 5: Commit** — `git add src/qml/Main.qml src/qml/LayoutEditor.qml docs/TESTING.md docs/screenshots/ && git commit -m "fix: make editor fields readable in Light theme"`.

### Task 7: Real restore and profile validation in KWin

**Files:**
- Evidence/docs: `docs/TESTING.md`, `docs/INTEGRATION_PROCEDURE.md`, `docs/capability-matrix.md`, `docs/ROADMAP.md`

**Interfaces:**
- Consumes: the procedure in `docs/INTEGRATION_PROCEDURE.md`, **live** `kwin-mcp` session, `dbus-monitor`.

- [x] **Step 1: Connect live session** with `session_connect(enable_accessibility=true, keep_screenshots=true)`; record initial `window_geometry` for all pre-existing windows. Do not close or move other people's windows.
- [x] **Step 2: Run the cycle** exactly as in procedure steps 2–8 with isolated PIDs and isolated `XDG_DATA_HOME`/`XDG_CONFIG_HOME`. Save D-Bus log, geometries, and screenshots in `/tmp/opencode/` and `docs/screenshots/`.
- [x] **Step 3: Exercise profiles** — with the same context, try `listDisplays` via the real backend and a restore by saved profile; verify geometry before/after. If the session does not allow compositor restart, use a two-screen virtual KWin **labeled as virtual** and keep "profile in real KWin" as `unverified`.
- [x] **Step 4: Classify evidence** — update `docs/TESTING.md` with the date, commands, IDs, geometries, and result; update `docs/capability-matrix.md` and `docs/ROADMAP.md` without promoting `Weak`/`Probable` or faking a physical monitor; clean up with `session_stop`.
- [x] **Step 5: Commit** — `git add docs/TESTING.md docs/INTEGRATION_PROCEDURE.md docs/capability-matrix.md docs/ROADMAP.md docs/screenshots/ && git commit -m "docs: record real KWin RC validation"`.

### Task 8: Full CI (Debug + Release) and static checks

**Files:**
- Modify: `.github/workflows/ci.yml`

**Interfaces:**
- Consumes: `dev`/`release` presets, `/usr/lib/qt6/bin/qmllint`, `tools/plugin_tool.cpp`, examples in `docs/PLUGIN_DEVELOPMENT.md`.

- [x] **Step 1: Check current state** — read the workflow and confirm only `dev` configure/build/test exists and there is no `qmllint` step.
- [x] **Step 2: Add matrix/steps** — also configure, build, and test `release` (`cmake --preset release && cmake --build --preset release && ctest --preset release --output-on-failure`); add a `qmllint` step over `src/qml/*.qml` with `qmllint` or `/usr/lib/qt6/bin/qmllint`; validate all example plugin manifests with `plugin_tool --validate` (checking the real CLI syntax in `tools/plugin_tool.cpp`); keep format, clang-tidy, AppStream, desktop-file, gettext, JSON/YAML.
- [x] **Step 3: Validate locally** — run the new commands locally on `dev` and `release` presets; confirm the workflow commands exist in the Arch image used (or install the package explicitly in the right step).
- [x] **Step 4: Commit** — `git add .github/workflows/ci.yml && git commit -m "ci: build and test both dev and release presets"`.

### Task 9: Consistent docs and ADR-0012

**Files:**
- Modify: `README.md`, `docs/ROADMAP.md`, `docs/TESTING.md`, `docs/SECURITY_AUDIT.md`, `docs/RELEASE_CHECKLIST.md`, `docs/RELEASE_PROCESS.md`
- Create: `docs/decisions/ADR-0012-release-candidate.md`
- Modify (short cross-references): `docs/decisions/ADR-0007-instance-and-hardening.md`, `ADR-0008-layout-rules.md`, `ADR-0009-automation-completion.md`

**Interfaces:**
- Consumes: results from tasks 1–8 and the spec decisions.

- [x] **Step 1: Fix false claims** — in README, the layout editor line must stop saying "without deleting profiles/rules in the UI; `saveLayoutDraft` is not transactional; dark fields in the `Light` theme" and instead describe the real state (removal available, atomic draft, theme fixed with the evidence obtained). Update the "21 CTest targets" list if the number changed.
- [x] **Step 2: Semantics and restart** — document that `SessionStart` = the app starting (not system login), that `repeat()` uses the current automation from the DB (including consent), and that legacy history with no source is not repeatable; explain the difference between saved data and drafts in the automations/TESTING section.
- [x] **Step 3: ADR-0012** — record decisions A1 (single transaction without deleting omitted items), A2 (0700/0600 without a global umask), B1 (migration 7 + current consent), B2/B3 (triggers and measured synchronous read), D/E (theme and CI scope). Add a short reference line in ADR-0007/0008/0009 without rewriting their content.
- [x] **Step 4: Release state** — `RELEASE_CHECKLIST.md` and `RELEASE_PROCESS.md` must classify each blocker as `verified`, `partial`, or `blocked` with evidence from task 7; keep identity and version `0.1.0` technical preview, with no tag and no publication.
- [x] **Step 5: Verify** — `git diff --check`, confirm no document claims validated support for other compositors or two physical monitors.
- [x] **Step 6: Commit** — `git add README.md docs && git commit -m "docs: reconcile RC documentation and add ADR-0012"`.

## Final verification (after the 9 tasks)

1. `cmake --preset dev && cmake --build --preset dev && ctest --preset dev --output-on-failure`.
2. `cmake --preset release && cmake --build --preset release && ctest --preset release --output-on-failure`.
3. `clang-format --dry-run --Werror` on changed `.cpp`/`.h` files; `clang-tidy` for changed targets; `/usr/lib/qt6/bin/qmllint src/qml/*.qml`.
4. Final review of the whole branch (`git diff main...HEAD`) by an independent subagent before any merge.
5. Only after the review: merge to `main` and push, then the A–H report requested by the user. No tag, signing, or GitHub Release.
