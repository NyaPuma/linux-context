# Phase 5 — Automation completion — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:subagent-driven-development. Steps use checkbox (`- [ ]`) syntax.

**Goal:** Finish the automation engine with variables, conditions, real triggers with consent, per-action permissions, and safe repeat, without running arbitrary code.

**Architecture:** Domain (`AutomationVariable`, `AutomationCondition`, `EngineState`) → Application (`AutomationEngine`, `AutomationTriggerDispatcher`) → Infrastructure (SQLite migration 6, schema 4) → QML editor/history.

**Tech Stack:** C++20, Qt 6.12, Kirigami/KF6, SQLite, Qt Test/CTest, QFileSystemWatcher/QTimer.

**Spec:** `docs/superpowers/specs/2026-11-27-automation-completion-design.md`

## Global Constraints

- C++20/Qt6/KF6; `QT_NO_KEYWORDS`; no business logic in QML; no new dependencies.
- No shell, regex, JavaScript, root, network, executed plugins, or arbitrary expressions.
- Substitution uses only `${name}`; every resolved string is revalidated (characters, `..`, path root).
- Only runs with valid permission and consent fire; `Weak`/low trust applies only to windows, not to automations.
- Repeat only applies to `Completed`; recheck consent/permissions/cooldown; new UUID.
- Migration 6 is transactional with rollback; export `schemaVersion: 4` while accepting 1–4; nothing is discarded.
- The 16 existing CTest targets stay green in dev/release; clang-format/tidy/clazy/qmllint/validators.
- No Phase 6 (global shortcuts/executed plugins); no GNOME/Sway/Hyprland backends.

## Review Focus

- Migrated permissions left empty must not break old automations → `permissionsVersion=0` legacy behavior documented (Task 1).
- Consent revoked by a change → `consentRevisionAtGrant=-1` and refusal (Tasks 1/3).
- `FileAppeared` on a file that does not exist yet → watch the parent folder, show an explicit state (Task 3).
- Repeating a refused run → blocked (Task 2).
- Substitution reintroducing `..` or shell → revalidate the resolved string (Task 2).

---

### Task 1: Model, migration 6, and schema 4

**Files:** Modify `src/domain/automation_action.h`, `src/domain/automation.h`; Create `src/domain/automation_variable.h`, `src/domain/automation_condition.h`; Modify `src/infrastructure/database.cpp`, `src/infrastructure/workspace_repository.*`, `src/application/workspace_serializer.cpp`, tests.

**Interfaces:**
- Produces `AutomationVariable {id,name,kind:Text|Number|Path,value}`, `AutomationCondition {id,automationId,variableName,op:Equals|NotEquals|IsSet|IsUnset,value}`.
- Produces `Automation` fields `variables`, `conditions`, `grantedPermissions`, `permissionsVersion`, `triggerPath`, `triggerIntervalMs`, `consentGiven`, `consentRevision`, `consentRevisionAtGrant`.
- Repository APIs for variables/conditions; `automations` columns updated by migration 6.

- [ ] **Step 1:** Tests: migration 6 creates tables/columns with FK and rollback; v4 automations are kept and marked `permissionsVersion=0`; export v4 round trip; import v1–3 migrates missing fields; v5 rejected; unique condition IDs; name/value validation (Number is numeric, Path is absolute and inside a root). Confirm failure.
- [ ] **Step 2:** Implement the structs, migration 6, APIs, and strict serialization (closed key set, lengths, forbidden characters).
- [ ] **Step 3:** build + ctest: 16 targets green; clang-format clean.
- [ ] **Step 4:** Commit `feat: automation variables, conditions and schema 4`.

### Task 2: Engine — substitution, conditions, permissions, repeat

**Files:** Modify `src/application/automation_engine.h/.cpp`; Test `tests/tst_automation_engine.cpp`, `tests/tst_activation_service.cpp`.

**Interfaces:**
- Produces `EngineState {QString lastRunStatus; qsizetype lastActionIndex;}` with reserved `lc.*` variables.
- Produces `repeat(runId)` with a new UUID; `resolveVariables()` and `evaluateConditions()` are internal but testable through run outcomes.

- [ ] **Step 1:** Tests: `${name}` resolves; unknown placeholder fails; invalid Number/Path fails; a false condition skips the action with a log entry; `lc.*` is read-only; refused permission does not run; legacy (`permissionsVersion=0`) keeps the old behavior with confirmable `setDesktop`; repeating `Completed` creates a new run; repeating `Failed`/`Refused`/`Cancelled` is refused; 5 s cooldown and re-entry by stable key (draft included); revalidation of a resolved string with `..`/shell. Confirm failure.
- [ ] **Step 2:** Implement it in the engine without changing existing public contracts (add overloads).
- [ ] **Step 3:** build + ctest green; commit `feat: variable substitution, conditions and safe repeat`.

### Task 3: Real triggers and consent

**Files:** Create `src/application/automation_trigger_dispatcher.h/.cpp`; Modify `src/main.cpp`, `src/CMakeLists.txt`; Test `tests/tst_automation_triggers.cpp`.

- [ ] **Step 1:** Tests: `SessionStart` fires only with `enabled` and current consent; `FileAppeared` creates a file in the watched folder and fires; a missing direct file does not create a watcher but reports an explicit state; `Timer` fires with a valid interval and limits; changing trigger/path/interval/actions bumps the revision and blocks until new consent; the dispatcher does not fire twice for the same event. Confirm failure.
- [ ] **Step 2:** Implement an async dispatcher (`QFileSystemWatcher` on the parent folder, `QTimer`) with an idempotency key, no GUI blocking, and no duplicate runs.
- [ ] **Step 3:** build + ctest green; commit `feat: real automation triggers with consent`.

### Task 4: UI — editor, permissions, and history

**Files:** Modify `src/qml/AutomationEditor.qml`, `src/presentation/workspace_list_model.*`; Test `tests/tst_workspace_list_model.cpp`.

- [ ] **Step 1:** Tests: invokables for variables/conditions/permissions validate before saving; the UI contains no rules; workspace is isolated; consent is updated when the trigger changes.
- [ ] **Step 2:** Minimal editor extension: sections for variables, conditions, trigger (with consent), permissions, and a Repeat button in history; empty/error/success states, `Accessible.name`, keyboard focus, themes.
- [ ] **Step 3:** build + ctest + qmllint/qmlcachegen + real Wayland session with screenshots; commit `feat: automation editor completion`.

### Task 5: Docs and final QA

**Files:** Modify `README.md`, `docs/ROADMAP.md`, `docs/ARCHITECTURE.md`, `docs/SECURITY_AUDIT.md`, `docs/TESTING.md`, `docs/capability-matrix.md`, `docs/PLATFORM_SUPPORT.md`; Create `docs/decisions/ADR-0009-automation-completion.md`.

- [ ] **Step 1:** Document variables/conditions/triggers/permissions/repeat, schema 4, migration 6, legacy permission mode, and real limitations (no physical monitor, no plugin execution, no global shortcuts).
- [ ] **Step 2:** Run dev/release, clang-format/tidy/clazy/qmllint/validators, and visual check; mark Phase 5 only with evidence.
- [ ] **Step 3:** Final review of the whole branch and a report with decisions, files, commands, screenshots, limitations, and the next phase (Phase 6 — global shortcuts and plugins).
