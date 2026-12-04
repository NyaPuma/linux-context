# Phase 4 — Layouts and rules — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:subagent-driven-development. Steps use checkbox (`- [ ]`) syntax.

**Goal:** Make layouts editable with profiles per output/resolution, explicit user rules, mapping to virtual desktops, and safe refusal of incompatible layouts.

**Architecture:** Domain (`LayoutProfile`, `UserMatchRule`) → Application (`WindowMatcher`, `LayoutCompatibility`, services) → Ports (`listDisplays`) → Infrastructure (SQLite migration 5, KWin script, schema 3). QML is only forms and states.

**Tech Stack:** C++20, Qt 6.12, Kirigami/KF6, SQLite, Qt Test/CTest, KWin Scripting API 6.

**Spec:** `docs/superpowers/specs/2026-11-27-layout-editor-design.md`

## Global Constraints

- C++20/Qt6/KF6; `QT_NO_KEYWORDS`; no business rules in QML; no new dependencies.
- Only `Exact`/`High` move windows; `Weak`/`Probable`/ambiguous still block.
- No partial layout application; incompatibility = explicit failure with reasons.
- Profiles belong to the workspace; recapture never deletes other profiles; nothing is silently discarded.
- Export `schemaVersion: 3` while accepting 1/2; SQLite migration 5 is transactional with rollback.
- No shell/root/network/executed plugins; D-Bus validated; user data is treated as untrusted.
- The 15 existing CTest targets stay green in dev/release; clang-format/tidy/clazy/qmllint/validators.
- No GNOME/Sway/Hyprland backends; no drag-and-drop canvas; no claim of two physical monitors.

## Review Focus

- Recapture deletes existing profiles → FK to the workspace, not to the layout row (Task 1).
- User rule with multiple candidates → no `High` edge, fail safe (Task 2).
- `desktopCount` invented → comes from `workspace.desktops.length` via `listDisplays` (Task 3).
- Incompatible profile but with a valid screen index → do not move a window to the wrong monitor (Task 3).
- Empty serial → serial→name→legacy index identity, documented (Tasks 1/3).

---

### Task 1: Model, migration 5, and schema 3

**Files:** Create `src/domain/layout_profile.h`, `src/domain/user_match_rule.h`; Modify `src/infrastructure/database.cpp`, `src/infrastructure/workspace_repository.*`, `src/application/workspace_serializer.cpp`, `tests/tst_schema_migrations.cpp`, `tests/tst_workspace_serializer.cpp`.

**Interfaces:**
- Produces `LayoutProfile {id, workspaceId, name, outputKey, outputSerial, width, height, scalePercent, isDefault, QList<WindowRule> rules}`.
- Produces `UserMatchRule {id, workspaceId, desktopFileName, resourceClass, windowRole, normalizedTitle, outputName, enabled}`.
- Produces repository APIs `profiles(workspaceId)`, `saveProfile(...)`, `removeProfile(id)`, `userRules(workspaceId)`, `saveUserRule(...)`, `removeUserRule(id)`.

- [ ] **Step 1:** Write tests: migration 5 creates tables with `ON DELETE CASCADE` FK, rolls back on failure, loses no v4 data; export v3 round trip with profiles/rules; import v1/v2 migrates; version 4 rejected with a message; profiles from other workspaces stay intact after recapture. Confirm failure.
- [ ] **Step 2:** Implement the structs, migration 5, repository APIs, and v3 validation/serialization (closed key set, integers, limited strings, boolean `enabled`).
- [ ] **Step 3:** build + ctest: 15 targets green; clang-format clean.
- [ ] **Step 4:** Commit `feat: layout profiles, user rules and schema 3`.

### Task 2: User rules in the matcher

**Files:** Modify `src/application/window_matcher.h/.cpp`; Test `tests/tst_window_matcher.cpp`, `tests/tst_activation_service.cpp`.

**Interfaces:**
- Consumes `UserMatchRule` (Task 1).
- Produces `WindowMatcher::match(selectors, windows, const QList<UserMatchRule>& userRules = {})` with the two-argument contract unchanged.

- [ ] **Step 1:** Tests: an active unambiguous rule produces `High` with reason `user-rule`; a disabled/incomplete rule is ignored; a rule with two candidates does not promote; `userRuleId` is echoed back; legacy `legacyWindowId` is still `Exact`; no `Weak`/`Probable` moves. Confirm failure.
- [ ] **Step 2:** Integrate the rules into the existing graph, only `Exact`/`High` edges, without changing the global assignment or the cost guard.
- [ ] **Step 3:** build + ctest green; commit `feat: explicit user match rules`.

### Task 3: listDisplays and compatibility

**Files:** Modify `src/domain/ports/window_manager_backend.h`, `src/infrastructure/window_protocol.h/.cpp`, `src/infrastructure/kwin/script/contents/code/main.js`, `src/infrastructure/kwin/kwin_window_backend.*`; Create `src/application/layout_compatibility.h/.cpp`; Test `tests/tst_window_protocol.cpp`, `tests/tst_layout_compatibility.cpp`.

- [ ] **Step 1:** Tests: `listDisplays` command serializes `{name, serialNumber, width, height, scale, desktopCount}`; invalid version/command rejected; outdated script → `unsupported`; compatibility with missing output, different resolution, desktop out of range, rules with no application, empty serial uses name; nothing moves on incompatibility. Confirm failure.
- [ ] **Step 2:** Implement the command in the protocol/script with the documented API (`workspace.screens`, `devicePixelRatio`, `workspace.desktops.length`), the `listDisplays` port, and pure `LayoutCompatibility::check()`.
- [ ] **Step 3:** build + ctest + `node --check`; commit `feat: display inventory and layout compatibility`.

### Task 4: Services and presentation model

**Files:** Modify `src/application/activation_service.h/.cpp`, `src/presentation/workspace_list_model.h/.cpp`; Test `tests/tst_activation_service.cpp`, `tests/tst_workspace_list_model.cpp`.

- [ ] **Step 1:** Tests: capture creates/updates the current output profile without deleting others; auto restore picks a compatible profile; an incompatible profile fails with reasons and `restoreCount == 0`; `restoreWorkspaceLayoutForProfile()` works after editing; desktop mapping is applied; automatic activation does not block. Confirm failure.
- [ ] **Step 2:** Implement invokables and progress/state, reusing the tracker and backend; pass user rules to the matcher.
- [ ] **Step 3:** build + ctest green; commit `feat: profile-aware restore services`.

### Task 5: Visual editor

**Files:** Create `src/qml/LayoutEditor.qml`; Modify `src/qml/Main.qml`, `src/CMakeLists.txt`; Test via qmlcachegen + real Wayland session + screenshots in `docs/screenshots/`.

- [ ] **Step 1:** Write C++ validation for the editor fields (app/class/role/title/output/desktop/geometry) before any save; unit tests for rejection.
- [ ] **Step 2:** Implement the dialog with rule lists, profiles, and user rules; editing, validation, save/cancel, empty/error/success states, accessible names, keyboard, light/dark themes; QML is presentation only.
- [ ] **Step 3:** build + ctest + qmllint/qmlcachegen + real session with screenshots; commit `feat: visual layout editor`.

### Task 6: Docs and final QA

**Files:** Modify `README.md`, `docs/ROADMAP.md`, `docs/ARCHITECTURE.md`, `docs/capability-matrix.md`, `docs/PLATFORM_SUPPORT.md`, `docs/SECURITY_AUDIT.md`, `docs/TESTING.md`; Create `docs/decisions/ADR-0008-layout-rules.md`.

- [ ] **Step 1:** Document profiles, rules, compatibility, schema 3, migration 5, and limitations (two physical monitors, mixed scaling, GTK/XWayland to be validated).
- [ ] **Step 2:** Mark Phase 4 only with real evidence; run dev/release, static checks, validators, and visual verification.
- [ ] **Step 3:** Final review of the whole branch and a report with decisions, files, commands, screenshots, limitations, and the next phase.
