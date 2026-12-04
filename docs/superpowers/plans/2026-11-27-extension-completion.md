# Phase 6 — Extensibility completion — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:subagent-driven-development. Steps use checkbox (`- [ ]`) syntax.

**Goal:** Finish configurable global shortcuts, quick actions, and plugin tools/examples without running plugin code.

**Architecture:** Application (`GlobalShortcutManager`) → QML (confirmation/menu) → Infrastructure (KF6 GlobalAccel, plugin CLI). The plugin API stays declarative.

**Tech Stack:** C++20, Qt 6.12, Kirigami/KF6 (`KF6::GlobalAccel`), CMake/Ninja, Qt Test/CTest.

**Spec:** `docs/superpowers/specs/2026-11-27-extension-completion-design.md`

## Global Constraints

- C++20/Qt6/KF6; `QT_NO_KEYWORDS`; no business logic in QML; no new dependencies.
- `KGlobalAccel` with a stable objectName per context; `isGlobalShortcutAvailable` before saving; no silent conflicts and no "stealing" a shortcut.
- A global shortcut goes through the same preview/confirmation flow as normal activation.
- No global shortcut by default; `sync()` removes entries for deleted/archived contexts.
- Plugin API `apiVersion: 1` declarative; **no plugin code is loaded or run**.
- The 17 existing CTest targets stay green in dev/release; clang-format/tidy/clazy/qmllint/validators.
- No Phase 7, no plugin execution, no root/network/shell/telemetry.

## Review Focus

- Global shortcut bypasses confirmation → signal to QML, never call `activateWorkspace()` directly (Task 1).
- Shortcut conflict with another app → `isGlobalShortcutAvailable`, refuse without stealing (Task 1).
- Removed context leaves an orphan shortcut → `sync(workspaceIds)` (Task 1).
- Context menu with a destructive action and no confirmation → reuse the existing dialogs (Task 2).
- `--template` generates an invalid manifest → use `PluginManifest::parse` in the CLI test (Task 3).

---

### Task 1: Global shortcuts

**Files:** Create `src/application/global_shortcut_manager.h/.cpp`; Modify `src/main.cpp`, `src/CMakeLists.txt`, `src/presentation/settings_model.*`, `src/qml/Preferences.qml`, `src/qml/Main.qml`; Test `tests/tst_global_shortcuts.cpp`.

- [ ] **Step 1:** Tests with a unique objectName: register/read/change/remove a sequence; internal duplicate refused; `isGlobalShortcutAvailable` false → refuse without registering; `globalActivationRequested(workspaceId)` emitted; `sync()` removes missing/archived contexts; confirmation is not called in C++. Confirm failure.
- [ ] **Step 2:** Implement the manager with one `QAction` per context, wire the signal and integrate it in main/configuration; QML connects the signal to the same preview flow.
- [ ] **Step 3:** build + ctest up to 18 green targets; clang-format clean.
- [ ] **Step 4:** Commit `feat: configurable global shortcuts with confirmation`.

### Task 2: Quick actions and context menu

**Files:** Modify `src/qml/Main.qml`, `src/presentation/workspace_list_model.*` (if needed); Test via qmlcachegen + real Wayland session with screenshots.

- [ ] **Step 1:** Define the quick action order and reuse existing invokables; no new logic in QML; destructive actions point to the dialogs that already exist.
- [ ] **Step 2:** Context menu on the delegate with activate/capture/restore/favorite/duplicate/archive/remove; `Accessible.name`, focus, themes, long text.
- [ ] **Step 3:** qmllint/qmlcachegen + real Plasma Wayland session with screenshots in `docs/screenshots/`; commit `feat: quick actions and context menu`.

### Task 3: Plugin tools and examples

**Files:** Create `tools/plugin_tool.cpp`, `examples/plugins/*.json`, `docs/PLUGIN_DEVELOPMENT.md`; Modify `CMakeLists.txt`, `tests/CMakeLists.txt`; Test `tests/tst_plugin_tool.cpp`.

- [ ] **Step 1:** CLI tests: `--validate` with a valid manifest (exit 0) and an invalid one (exit 1 + message); `--template org.example.example "Example"` produces JSON that `PluginManifest::parse` accepts; invalid ID fails. Confirm failure.
- [ ] **Step 2:** Implement the CLI by reusing `PluginManifest::parse`, add examples and documentation. No code loading.
- [ ] **Step 3:** build + ctest green + validate the examples with the CLI; commit `feat: plugin development tools and examples`.

### Task 4: Docs and final QA

**Files:** Modify `README.md`, `docs/ROADMAP.md`, `docs/ARCHITECTURE.md`, `docs/SECURITY_AUDIT.md`, `docs/TESTING.md`, `docs/CUSTOMIZATION.md`, `docs/PLATFORM_SUPPORT.md`; Create `docs/decisions/ADR-0010-extensibility.md`.

- [ ] **Step 1:** Document global shortcuts, quick actions, tools/examples, and the decision not to run plugins; mark Phase 6 only with evidence.
- [ ] **Step 2:** Run dev/release, clang-format/tidy/clazy/qmllint/validators; real visual check; record limitations.
- [ ] **Step 3:** Final review of the whole branch and a report with decisions, files, commands, screenshots, limitations, and the next phase (Phase 7 — other environments, only after POCs).
