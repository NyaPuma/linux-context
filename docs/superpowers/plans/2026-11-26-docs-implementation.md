# Linux Context — full documentation implementation

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:subagent-driven-development. Steps use checkbox (`- [ ]`) syntax.

**Goal:** Implement every functional and quality requirement described in `docs/*.md`, in verifiable phases, while keeping the prototype building and passing tests after each phase.

**Architecture:** Domain → Application/Ports → Infrastructure → Presentation layers. SQLite is the source of truth, with versioned migrations; QML is for presentation only. Compositor integrations go through adapters that report explicit capabilities and results, never fake success.

**Tech Stack:** C++20, Qt 6.12, Kirigami/KF6, CMake+Ninja, Qt Test/CTest, KWin Script (QML/JS).

**Spec:** `docs/PRODUCT_SPEC.md`, `docs/ARCHITECTURE.md`, `docs/ROADMAP.md`, `docs/CUSTOMIZATION.md`, `docs/SECURITY.md`, `docs/PLATFORM_SUPPORT.md`, `docs/TESTING.md`, `docs/OPENCODE_START_PROMPT.md`, `docs/decisions/ADR-0001..0003.md`. The other docs provide environment/quality context and should be kept up to date.

## Global Constraints

- C++20; Qt 6; QML; Kirigami; KDE Frameworks 6; CMake and Ninja. Follow `cmake --preset dev`, `cmake --build --preset dev`, `ctest --preset dev`.
- `QT_NO_KEYWORDS`: use `Q_SIGNALS:`, `Q_SLOTS:`, `Q_EMIT`. Include the Qt headers you use explicitly.
- QML is presentation only; rules, persistence, and integration live in C++.
- SQLite: versioned migrations; UTC ISO 8601 dates; UUID IDs; transactions for multi-step operations; never change tables without a migration.
- `QProcess` with a separate executable and arguments; never `sh -c`/`bash -c` with user data.
- No `sudo`, root, telemetry, cloud, required account, or remote service.
- Backends declare capabilities; when something is missing they return `Unsupported`/`Unavailable`/`PermissionRequired`/`Failed`, never a fake success.
- Slow operations must not block the GUI thread; cancellation and timeouts are part of the contracts.
- Import validates size, version, types, paths, arguments, and actions before touching the database; reject dangerous unknown fields; never run imported scripts.
- One goal per phase; each phase ends with build + tests + clang-format and an update to the relevant docs/roadmap.

## Review Focus

- Context with an empty description / null strings → create it with `description = ""`, never violate `NOT NULL` (Task 1, test `createsWorkspaceWithoutDescription`).
- Malicious or invalid import (large JSON, future version, wrong type, `../` in paths, shell metacharacters in arguments) → reject it without changing the database (Task 4).
- Arguments/paths with spaces and special characters → run them exactly as data, with no shell (Task 5).
- Compositor missing a capability or missing the script → show an explicit state in the UI, never "success" (Tasks 6, 11).
- Cancellation/timeout during execution and window movement → `Cancelled`/`Failed` result, with no UI blocking (Tasks 5, 9).

---

### Task 1: Fix the test baseline (empty description)

**Files:** Modify `src/infrastructure/workspace_repository.cpp`, `tests/tst_workspace_repository.cpp`.

- [ ] **Step 1:** Write the `createsWorkspaceWithoutDescription()` test: create with `QString()` and confirm `listAll()` returns `description == ""`.
- [ ] **Step 2:** Run `cmake --build --preset dev && ctest --preset dev --output-on-failure`; confirm the current failure (`NOT NULL constraint failed: workspaces.description`) and that the new test fails.
- [ ] **Step 3:** In `create()`, use `description.trimmed().isNull() ? QStringLiteral("") : description.trimmed()` before bindValue.
- [ ] **Step 4:** Run build + `ctest --preset dev --output-on-failure`: all tests pass.
- [ ] **Step 5:** `clang-format -i` on the changed C++ files; commit `fix: allow empty workspace description`.

### Task 2: Domain model and versioned migrations

**Files:** Create `src/infrastructure/database.h/.cpp`, `src/domain/launch_entry.h`, `src/domain/window_layout.h`, `src/domain/automation.h`, `tests/tst_schema_migrations.cpp`; Modify `src/infrastructure/workspace_repository.*`, `src/CMakeLists.txt`, `tests/CMakeLists.txt`, `docs/ARCHITECTURE.md`.

**Interfaces:**
- Produces: `Database::open(QString* error) -> bool`, `Database::database() -> QSqlDatabase`, `Database::path() -> QString`.
- Produces: `Workspace` extended with `iconName`, `accentColor`, `tags` (`QStringList`), `favorite` (bool), `archived` (bool), `sortOrder` (int), `updatedAt` (`QDateTime`).
- Produces structs `LaunchEntry {id, workspaceId, desktopId, path, arguments: QStringList, workingDirectory, type, sortOrder}`, `WindowLayout {id, workspaceId, name, windows: QList<WindowRule>}`, `Automation {id, workspaceId, name, trigger, enabled, actions: QList<AutomationAction>}`.
- Produces: `schema_migrations(version INTEGER PRIMARY KEY, applied_at TEXT)` table; v1=original, v2=columns/new tables; `Database::initialize()` applies pending migrations inside a transaction.

- [ ] **Step 1:** Write `tst_schema_migrations.cpp` with tests: a hand-made v1 database migrates to v2 without losing data; migration is idempotent; `launch_entries`, `window_layouts`, `automations` tables exist after migration; new `workspaces` columns have defaults.
- [ ] **Step 2:** Run the test (the new target has no code yet) and confirm the expected compile/link failure.
- [ ] **Step 3:** Implement `Database` with a named `QSqlDatabase` per connection (UUID), `PRAGMA foreign_keys=ON`, `journal_mode=WAL`, `schema_migrations`, and `applyMigrations()` with a versioned `INSERT` inside a transaction; adapt `WorkspaceRepository` to take `Database*` (while keeping the path constructor for test compatibility) and map the new fields in `listAll()`/`create()`.
- [ ] **Step 4:** Run build + `ctest --preset dev --output-on-failure`: old and new tests pass.
- [ ] **Step 5:** clang-format; update `docs/ARCHITECTURE.md` (Database/migrations layer); commit `feat: versioned schema and extended domain model`.

### Task 3: Full CRUD and context organization

**Files:** Modify `src/infrastructure/workspace_repository.*`, `src/presentation/workspace_list_model.*`, `tests/tst_workspace_repository.cpp`, `src/qml/Main.qml`, `docs/ROADMAP.md`.

**Interfaces:**
- Consumes: `Database`, `Workspace` (Task 2).
- Produces in the repository: `update(const Workspace&, QString*) -> bool`, `duplicate(const QString& id, QString*) -> std::optional<Workspace>`, `setArchived(const QString&, bool, QString*) -> bool`, `setFavorite(const QString&, bool, QString*) -> bool`, `reorder(const QStringList& ids, QString*) -> bool`, `search(const QString& text, bool includeArchived, QString*) -> QList<Workspace>`.

- [ ] **Step 1:** Write tests for edit, duplicate (new UUID, copied fields), archive (hidden by default), favorite, manual ordering, and search by name/description/tags (case-insensitive).
- [ ] **Step 2:** Run the test and confirm it fails because the methods are missing.
- [ ] **Step 3:** Implement the methods in the repository with prepared statements; `update()` writes `updatedAt = UTC now`; `duplicate()` copies tags inside a transaction; `listAll()` sorts by `sortOrder, created_at` and excludes archived by default (`includeArchived` parameter). Expose in the model: `updateWorkspace`, `duplicateWorkspace`, `archiveWorkspace`, `toggleFavorite`, `moveWorkspace`, `setSearchFilter`, roles `iconName/accentColor/tags/favorite/archived/sortOrder`.
- [ ] **Step 4:** Run build + all tests; validate QML with `qmllint` if available (otherwise document that it is missing).
- [ ] **Step 5:** Update the minimal UI for edit/duplicate/archive/favorite/search (no import/export yet); mark the completed Phase 1 items in the roadmap; clang-format; commit `feat: full workspace CRUD and organization`.

### Task 4: Versioned JSON import/export

**Files:** Create `src/application/workspace_serializer.h/.cpp`, `tests/tst_workspace_serializer.cpp`; Modify `src/infrastructure/workspace_repository.*`, `src/presentation/workspace_list_model.*`, `src/qml/Main.qml`, `docs/ROADMAP.md`, `docs/SECURITY.md`.

**Interfaces:**
- Consumes: `Workspace`, `LaunchEntry`, `WindowLayout`, `Automation` (Task 2).
- Produces: `WorkspaceSerializer::exportWorkspace(const Workspace&, QList<LaunchEntry>, std::optional<WindowLayout>, QList<Automation>) -> QJsonObject` with `{"format":"org.linuxcontext.workspace","schemaVersion":1,"workspace":{...}}`.
- Produces: `WorkspaceSerializer::validate(const QByteArray& data, QString* error) -> bool` (max 1 MiB, `schemaVersion == 1`, exact `format`, required types, paths absolute or relative without `..`, arguments without `;`/`|`/`` ` ``/`$()`; reject unknown keys at the root level).
- Produces: `WorkspaceSerializer::importWorkspace(const QByteArray&, WorkspaceRepository* repo, QString* error) -> std::optional<Workspace>` — transactional, leaves data unchanged on failure.

- [ ] **Step 1:** Write tests: export→validate→import round trip; JSON with `schemaVersion: 2` rejected; >1 MiB rejected; unknown field rejected; path `../../etc/passwd` rejected; argument `foo; rm -rf /` rejected; database unchanged after failure.
- [ ] **Step 2:** Run the test and confirm it fails.
- [ ] **Step 3:** Implement the serializer/validator and `importWorkspace()` with a repository transaction; wire Export/Import buttons in QML with `FileDialog` and error/success messages.
- [ ] **Step 4:** build + ctest + (if available) qmllint; confirm the database does not change on error.
- [ ] **Step 5:** clang-format, update docs, commit `feat: versioned workspace import/export`.

### Task 5: Safe launching of apps, files, and URLs

**Files:** Create `src/domain/ports/application_launcher.h`, `src/infrastructure/xdg_desktop_entry.h/.cpp`, `src/infrastructure/process_launcher.h/.cpp`, `src/application/activation_service.h/.cpp`, `tests/tst_activation_service.cpp`; Modify `src/CMakeLists.txt`, `tests/CMakeLists.txt`, top-level `CMakeLists.txt`, `src/qml/Main.qml`, `docs/ROADMAP.md`.

**Interfaces:**
- Consumes: `LaunchEntry` (Task 2).
- Produces: `enum class LaunchStatus { Launched, MissingApplication, InvalidEntry, Failed, Cancelled, TimedOut }`; `struct LaunchResult { LaunchStatus status; QString message; }`.
- Produces: `class ApplicationLauncher` (port) with `virtual void launch(const LaunchEntry&, std::function<void(LaunchResult)>) = 0`, `virtual void cancel() = 0`.
- Produces: `ProcessLauncher : ApplicationLauncher` with `QProcess`, `start(program, arguments)`, 30 s timeout, `cancel()`; `XdgDesktopEntry::find(const QString& desktopId) -> std::optional<XdgDesktopEntry>` reading XDG_DATA_DIRS + `~/.local/share/applications`, parsing `Exec`/`Icon`/`Name`/`NoDisplay`/`TryExec`, expanding `%f/%F/%u/%U` with **validated paths** and rejecting unknown `%` codes.
- Produces: `ActivationService::preview(workspaceId) -> QStringList` and `activate(workspaceId, std::function<void(LaunchResult, int index)> callback) -> void` async; open URLs with `QDesktopServices::openUrl` and files/folders with existing paths.
- NEVER use `sh -c`; an `Exec` that contains `sh -c` must be rejected with `InvalidEntry`.

- [ ] **Step 1:** Write tests: entry with a missing desktopId → `MissingApplication`; `Exec=sh -c ...` → `InvalidEntry`; path with spaces and quotes → arguments preserved; missing file → `Failed`; cancellation and timeout → `Cancelled`/`TimedOut` (use a fake launcher in service tests, real launcher only in a manual integration test).
- [ ] **Step 2:** Run the test and confirm it fails.
- [ ] **Step 3:** Implement the port, XDG parser, QProcess launcher, async service, and preview in QML with an action list and per-item results.
- [ ] **Step 4:** build + ctest; manually test with a real `.desktop` file (e.g., konsole) and record the result in the report.
- [ ] **Step 5:** clang-format, update the roadmap, commit `feat: safe async activation pipeline`.

### Task 6: KWin / Plasma Wayland backend and capabilities

**Files:** Create `src/domain/ports/window_manager_backend.h`, `src/infrastructure/kwin/kwin_window_backend.h/.cpp`, `src/infrastructure/kwin/script/*` (`metadata.json`, `contents/code/main.js`), `src/infrastructure/window_protocol.h/.cpp`, `tests/tst_window_protocol.cpp`, `docs/capability-matrix.md`; Modify `CMakeLists.txt`, `src/CMakeLists.txt`, `tests/CMakeLists.txt`, `docs/PLATFORM_SUPPORT.md`, `docs/ROADMAP.md`, `docs/decisions/ADR-0004-window-backend.md`.

**Interfaces:**
- Consumes: `WindowLayout`/`WindowRule` (Task 2).
- Produces: `enum class Capability { EnumerateWindows, MoveResizeWindows, SwitchVirtualDesktop, MoveWindowBetweenDesktops, IdentifyDisplays }`; `enum class CapabilityStatus { Supported, Unsupported, Unavailable, PermissionRequired, Failed }`; `struct WindowInfo { QString id, appId, title; QRect geometry; int desktop, screen; }`; `struct BackendResult { CapabilityStatus status; QString message; QList<WindowInfo> windows; }`.
- Produces: `class WindowManagerBackend` port with `backendId()`, `capabilities()`, `listWindows(callback)`, `captureLayout(callback)`, `restoreLayout(const WindowLayout&, callback)`; all async.
- Produces: a versioned local protocol (`org.linuxcontext.kwin.v1`) between the app and the script, with commands `list`, `capture`, `restore`, `move`, `switchDesktop`; user-level script installation in `$XDG_DATA_HOME/kwin/scripts/linux-context/` with no root; the script validates requests and does not run external commands.

- [ ] **Step 1:** Check the official KWin documentation (develop.kde.org) to confirm the available API/DBus; write protocol tests: command/result serialization and deserialization, version error, missing window, missing capability → `Unsupported`, timeout → `Failed`.
- [ ] **Step 2:** Run the tests and confirm they fail.
- [ ] **Step 3:** Implement the port, KWin backend with session/compositor/version detection, a versioned script, and a user-level installer; `captureLayout`/`restoreLayout` tolerate late windows and return an explicit state for windows that cannot be moved.
- [ ] **Step 4:** build + ctest; check D-Bus objects with `busctl --user` and run the app in a real Wayland session, capturing logs; if the environment does not allow real control, document the limitation with evidence (without faking success).
- [ ] **Step 5:** clang-format, write the capability matrix and ADR-0004; commit `feat: KWin backend with explicit capabilities`.

### Task 7: Complete management UI and visual states

**Files:** Modify `src/qml/Main.qml`, `src/presentation/workspace_list_model.*`, `src/application/activation_service.h/.cpp`; Create `tests/tst_workspace_list_model.cpp`, `docs/screenshots/README.md`.

- [ ] **Step 1:** Write C++ model tests: new roles, search filter, favorite, archive/duplicate, `countChanged`/`errorMessageChanged` signals, action preview.
- [ ] **Step 2:** Run and confirm they fail.
- [ ] **Step 3:** Wire QML: edit dialog with name/description/icon/color/tags, duplicate/archive/favorite buttons, search, activation preview and results, compositor capabilities panel; empty/loading/error/success states, keyboard navigation, and `Accessible.name`.
- [ ] **Step 4:** build + ctest + qmllint (if available); open the app on Wayland and check light/dark themes, long text, and scaling; save screenshots in `docs/screenshots/` when possible.
- [ ] **Step 5:** clang-format, update `docs/TESTING.md` with results, commit `feat: complete management UI and visual states`.

### Task 8: Personalization and preferences

**Files:** Create `src/infrastructure/settings.h/.cpp`, `src/presentation/settings_model.h/.cpp`, `src/qml/Preferences.qml`, `tests/tst_settings.cpp`; Modify `CMakeLists.txt`, `src/CMakeLists.txt`, `tests/CMakeLists.txt`, `src/main.cpp`, `docs/CUSTOMIZATION.md`, `docs/ROADMAP.md`.

**Interfaces:**
- Consumes: KF6::ConfigCore/ConfigGui, KF6::GlobalAccel (when available).
- Produces: `Settings` with `theme()` (`System`/`Light`/`Dark`), `density()`, `viewMode()` (`List`/`Grid`), `confirmBeforeActivate()`, `shortcut()`; persistence via `KConfigGroup`; `SettingsModel` exposes properties and `Q_INVOKABLE` setters to QML.

- [ ] **Step 1:** Write tests for persistence/default values and for changing theme, density, and shortcut with a temporary file (`KConfig::openConfig` with an isolated path).
- [ ] **Step 2:** Run and confirm they fail.
- [ ] **Step 3:** Implement Settings/SettingsModel, apply theme (Kirigami/Qt Quick Controls palette), density, and grid/list in QML, a Preferences page with per-action confirmation and a configurable shortcut; wire it in `main.cpp`.
- [ ] **Step 4:** build + ctest + visual check on Wayland with light/dark theme; record results.
- [ ] **Step 5:** clang-format, update docs, commit `feat: user preferences and customization`.

### Task 9: Automation engine

**Files:** Create `src/domain/automation_action.h`, `src/application/automation_engine.h/.cpp`, `src/infrastructure/automation_repository.h/.cpp`, `tests/tst_automation_engine.cpp`, `src/qml/AutomationEditor.qml`; Modify `src/CMakeLists.txt`, `tests/CMakeLists.txt`, `src/qml/Main.qml`, `docs/ROADMAP.md`, `docs/SECURITY.md`.

**Interfaces:**
- Consumes: `Automation`, `AutomationAction`, `LaunchEntry` (Tasks 2, 5), `ActivationService`.
- Produces: `enum class TriggerKind { Manual, SessionStart, FileAppeared, Timer }`; `struct AutomationRun { QString id; QDateTime startedAt, finishedAt; QString status; QStringList log; }`; `AutomationEngine::run(const Automation&, callback)`, `cancel(runId)`, `history() -> QList<AutomationRun>`; typed actions (`launch`, `delay`, `setDesktop`, `openUrl`) with validation and confirmation for destructive ones; triggers require `consentGiven` for `FileAppeared`/`Timer`.

- [ ] **Step 1:** Write tests: a sequence with a delay runs in order; cancellation stops and records `Cancelled`; an unknown action records a failure without running; a trigger without consent is refused; history is persisted and limited.
- [ ] **Step 2:** Run and confirm they fail.
- [ ] **Step 3:** Implement the async engine (QTimer + callbacks, no GUI blocking), the history repository, and the QML editor with an action list, delays, triggers, and consent.
- [ ] **Step 4:** build + ctest + manual flow check; record logs.
- [ ] **Step 5:** clang-format, update docs, commit `feat: auditable automation engine`.

### Task 10: Plugin API and trust

**Files:** Create `src/domain/plugin_manifest.h`, `src/infrastructure/plugin_registry.h/.cpp`, `tests/tst_plugin_registry.cpp`, `src/qml/Plugins.qml`; Modify `CMakeLists.txt`, `src/CMakeLists.txt`, `tests/CMakeLists.txt`, `src/main.cpp`, `docs/CUSTOMIZATION.md`, `docs/SECURITY.md`, `docs/ROADMAP.md`.

**Interfaces:**
- Consumes: KF6::I18n, QJson.
- Produces: `PluginManifest::parse(const QByteArray&, QString*) -> std::optional<PluginManifest>` with `id` reverse-DNS, `name`, `version`, `author`, `license`, `apiVersion`, `capabilities` (`QStringList`), `description`; `PluginRegistry::discover()`, `trust(id)`, `untrust(id)`, `setEnabled(id, bool)`, `trusted()`, `available()`; discovery in `$XDG_DATA_HOME/linuxcontext/plugins/*.json`; no code is loaded.

- [ ] **Step 1:** Write tests: valid manifest; invalid ID rejected; incompatible `apiVersion` rejected; unknown capability rejected; an untrusted plugin stays disabled; trusting and enabling is persisted.
- [ ] **Step 2:** Run and confirm they fail.
- [ ] **Step 3:** Implement the parser, a registry with a trust file in `$XDG_CONFIG_HOME`, and a list UI with source/author/capabilities and a warning before trusting; document that native plugins are not loaded in this phase (declarative API only).
- [ ] **Step 4:** build + ctest + visual check; record results.
- [ ] **Step 5:** clang-format, update docs, commit `feat: versioned plugin metadata and trust`.

### Task 11: Other compositor detection and matrix

**Files:** Create `src/infrastructure/desktop_environment.h/.cpp`, `src/infrastructure/compositor_backends.h/.cpp`, `tests/tst_desktop_environment.cpp`; Modify `docs/PLATFORM_SUPPORT.md`, `docs/capability-matrix.md`, `docs/ROADMAP.md`, `docs/decisions/ADR-0005-portability.md`, `src/CMakeLists.txt`, `tests/CMakeLists.txt`.

**Interfaces:**
- Produces: `enum class Compositor { PlasmaWayland, PlasmaX11, GnomeWayland, Sway, Hyprland, Unknown }`; `DesktopEnvironment::detect() -> Compositor`; `CompositorBackends::capabilities(Compositor) -> QSet<Capability>`; detect only from environment variables/available services; no window action outside the validated backend.

- [ ] **Step 1:** Write tests with simulated environments (XDG_CURRENT_DESKTOP, WAYLAND_DISPLAY, XDG_SESSION_TYPE, HYPRLAND_INSTANCE_SIGNATURE, SWAYSOCK) and an explicit capability mapping.
- [ ] **Step 2:** Run and confirm they fail.
- [ ] **Step 3:** Implement detection and the matrix; the UI shows "unsupported/to be validated" with real values; document that GNOME/Sway/Hyprland have no POC and must not be advertised as fully supported.
- [ ] **Step 4:** build + ctest; confirm detection in the real session (`XDG_SESSION_TYPE=wayland`, Plasma).
- [ ] **Step 5:** clang-format, update docs/ADR, commit `feat: compositor detection and honest capability matrix`.

### Task 12: Packaging, release, and final audit

**Files:** Create `org.linuxcontext.LinuxContext.metainfo.xml`, `src/qml/icons/` or `icons/hicolor/scalable/apps/org.linuxcontext.LinuxContext.svg`, `flatpak/org.linuxcontext.LinuxContext.yaml`, `.github/workflows/ci.yml`, `po/linux-context.pot`, `docs/SECURITY_AUDIT.md`; Modify `CMakeLists.txt`, `README.md`, `docs/RELEASE_CHECKLIST.md`, `docs/ROADMAP.md`, `docs/REFERENCES.md`.

- [ ] **Step 1:** Check the checklist requirements: valid metainfo (`appstreamcli validate`), icon, base translations, Flatpak manifest, CI with configure/build/test/format/lint, and an audit of subprocesses and paths.
- [ ] **Step 2:** Implement the files and wire CMake install; update README/roadmap with the real state (mark only what has code and tests as done).
- [ ] **Step 3:** Run `cmake --preset dev && cmake --build --preset dev && ctest --preset dev --output-on-failure`, `clang-format --dry-run -Werror` on changed files, `clang-tidy` when feasible; validate metainfo and JSON/YAML.
- [ ] **Step 4:** Final review of the whole branch by a subagent; fix critical/important findings; final report with decisions, files, tests, limitations, and risks.
- [ ] **Step 5:** Commit `feat: packaging, CI and release documentation`.

---

### Task 13: Close the final minor issues, validate Release and static checks

**Files:** Modify `src/qml/Main.qml`, `src/application/automation_engine.cpp`, `tests/tst_automation_engine.cpp`, `docs/RELEASE_CHECKLIST.md`, `docs/ROADMAP.md`, `docs/TESTING.md` (as real evidence allows).

**Interfaces:**
- Consumes: `AutomationEngine::saveAutomation(workspaceId, id, name, trigger, enabled, actions)` (Task 9); `activationService.layoutStatus` (Task 12).
- Produces: nothing new — only fixes and verification.

- [ ] **Step 1:** Fix the two minor issues from the final re-review: (a) the "Capture windows" / "Restore windows" buttons in `Main.qml` must not open the modal results dialog — the real state is already in `activationService.layoutStatus`; (b) `saveAutomation()` must reject a non-empty `target` on `delay` actions, matching the serializer validation, with a test in `tst_automation_engine.cpp`.
- [ ] **Step 2:** Run `cmake --preset release && cmake --build --preset release && ctest --preset release --output-on-failure`; record the exact result.
- [ ] **Step 3:** Run the available static checks (`clang-tidy` with the filtered compile DB as in CI; `clazy` if compatible) and metadata validators; record the output. `qmllint` and `flatpak-builder` are not installed — document that without inventing success.
- [ ] **Step 4:** Update `RELEASE_CHECKLIST.md`, `ROADMAP.md`, and `TESTING.md` only for verified items; keep items that need external environment/credentials (Flatpak, GitHub Actions, signing, third-party licenses, XWayland, GNOME/Sway/Hyprland backends) as pending with a factual note. Do not mark phases 7-8 as complete.
- [ ] **Step 5:** `git clang-format --diff HEAD` clean, commit `fix: close residual findings and verify release build`.

---

### Task 14: Final documentation accuracy

**Files:** Modify `docs/RELEASE_CHECKLIST.md`, `docs/TESTING.md`.

- [ ] **Step 1:** State clearly that `clang-tidy`/`clazy-standalone` analyzed `src/*.cpp` only (17 files, same scope as CI), not `tests/*.cpp`; replace "nenhum aviso novo veio das linhas alteradas" with a scope-qualified claim.
- [ ] **Step 2:** Document that `activationService.layoutStatus` persists until the next capture/restore (accepted UX behavior; the stale *results* dialog was removed in Task 13).
- [ ] **Step 3:** Verify `ctest --preset dev`, `ctest --preset release`, `git clang-format --diff HEAD`, commit `docs: clarify static-analysis scope and layout status`.

---

### Task 15: Translate the layoutStatus note

**Files:** Modify `docs/TESTING.md`.

- [ ] **Step 1:** Translate the sentence in `docs/TESTING.md:131` to European Portuguese, keeping the `activationService.layoutStatus` identifier and the "Task 13" reference.
- [ ] **Step 2:** Confirm `ctest --preset dev` and `ctest --preset release` (11/11) and `git clang-format --diff HEAD`; commit `docs: translate layout status note`.
