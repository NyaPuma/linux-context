# Hardware & API Gaps 0.1.0 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Close the three gaps from Phase 10 — external shortcut sync, automated QuickTest, and truly observed AT-SPI — and confirm the physical hardware blocker without promoting virtual evidence.

**Architecture:** `GlobalShortcutManager` starts listening to KGlobalAccel D-Bus signals and mirrors the stored state without mutating the daemon; a `Qt6::QuickTest` harness with real context properties exercises the editor with no pixel diff; a versioned `pyatspi` script observes the real app in an isolated KWin session. No business logic goes into QML and no other compositor adapter is enabled.

**Tech Stack:** C++20, Qt 6.12 (Core/DBus/Quick/QuickTest), KF6 GlobalAccel/Kirigami, QML, CMake/Ninja presets `dev`/`release`, CTest, pyatspi, `dbus-run-session` + `kwin_wayland --virtual`, `qdbus6`/`busctl`, clang-format/tidy, `/usr/lib/qt6/bin/qmllint`.

**Spec:** `docs/superpowers/specs/2026-11-30-hardware-and-api-design.md`

## Global Constraints

- Do not publish/tag/sign; identity `Linux Context`, `org.linuxcontext.LinuxContext`, `linuxcontext.org` and version `0.1.0` technical preview stay unchanged.
- Do not enable GNOME/Sway/Hyprland, native plugins, root, network, telemetry, accounts, or polling.
- Keep the four evidence levels: `unit-tested`, `simulated backend`, `actual compositor verification`, `unverified`. Virtual KWin is never proof of a physical monitor.
- Do not kill, move, or change the user's windows/shortcuts/config; use isolated XDG dirs and your own PIDs.
- The external-change handler **never writes** to KGlobalAccel; it only mirrors the stored value.
- `SessionStart` = the app starting; timer limits and matching thresholds stay unchanged.
- After each task: build `dev`, `ctest --preset dev`, clang-format on changed C++, qmllint on changed QML, separate commit.

## Review Focus

1. **Daemon mirror:** when KGlobalAccel clears a key externally, the app must reflect `""` without deleting the daemon entry — seam test in Task 1.
2. **External duplicate:** if the new value conflicts with another local context, the app must keep the mirror and warn, not remove the daemon entry — test in Task 1.
3. **Late daemon:** if `org.kde.kglobalaccel` appears after startup, state must update without polling — `QDBusServiceWatcher` in Task 1.
4. **QML without wiring:** the QuickTest harness must provide `i18n`, `settingsModel`, `workspaceModel`, and `activationService` without changing production QML — Task 3.
5. **AT-SPI without killing the user's app:** the script must run in an isolated session and stop after one retry if the worker dies — Task 4.

---

### Task 1: External shortcut sync via D-Bus

**Files:**
- Modify: `src/application/global_shortcut_manager.h`, `src/application/global_shortcut_manager.cpp`
- Modify: `tests/tst_global_shortcuts.cpp`
- Create: `docs/decisions/ADR-0013-shortcut-runtime-sync.md`

**Interfaces:**
- Consumes: `yourShortcutGotChanged(QStringList, int[])` and `yourShortcutsChanged(QStringList, ...)` signals from `org.kde.KGlobalAccel`; existing `storedShortcut(QAction*)`.
- Produces: public, idempotent `void GlobalShortcutManager::refreshShortcuts()`; `shortcutChanged(id, seq)` and `contextsChanged()` signals; no daemon writes in the handler.

- [ ] **Step 1: Failing seam tests** in `tests/tst_global_shortcuts.cpp`:
  - `externalKeyRemovalIsMirroredWithoutWritingDaemon()`: with `SeamManager`, save sequence F40, change the seam to return no stored value, call `refreshShortcuts()`, confirm `shortcut(id).isEmpty()`, one `shortcutChanged` with `""`, and that `removeStoredShortcuts` was **not** called (counter in the seam).
  - `externalDuplicateIsMirroredAndReported()`: save F41 in workspace A; in the seam, make A's action return F42 and B's action return F42; call `refreshShortcuts()`; confirm both contexts show F42 and that `errorMessage()` mentions a conflict — without deleting the seam entry.
- [ ] **Step 2: Check RED** — `cmake --build --preset dev && ctest --preset dev -R global-shortcuts --output-on-failure`; expected: compile or assertion failure.
- [ ] **Step 3: Implement** — add `QDBusServiceWatcher* m_daemonWatcher` built in the constructor with `sessionBus()`, `setWatchMode(WatchForNameCreated)`, `addWatchedService("org.kde.kglobalaccel")`; connect `serviceCreated` to `refreshShortcuts()`; connect the two D-Bus signals with `QDBusConnection::sessionBus().connect("org.kde.kglobalaccel", "/kglobalaccel", "org.kde.KGlobalAccel", "yourShortcutGotChanged", ...)` and the equivalent for `yourShortcutsChanged`, ignoring action IDs that do not start with `linux-context-workspace-`; in `refreshShortcuts()`, for each action, re-read `storedShortcut`, update `m_sequences`, detect local duplicates for errorMessage, and emit only when the value changes. Do not call `isGlobalShortcutAvailable`, `registerShortcut`, or `removeStoredShortcuts`.
- [ ] **Step 4: Check GREEN** — `cmake --build --preset dev && ctest --preset dev -R global-shortcuts --output-on-failure`; confirm the 13 existing tests still pass; then `ctest --preset dev`.
- [ ] **Step 5: ADR-0013** — record the decision, signals used, rejection of polling, and mirror limitations; cross-reference ADR-0010.
- [ ] **Step 6: Commit** — `git add src/application/global_shortcut_manager.{h,cpp} tests/tst_global_shortcuts.cpp docs/decisions && git commit -m "feat: sync global shortcuts with KGlobalAccel changes"`.

### Task 2: Real evidence of an external D-Bus change

**Files:**
- Create: `docs/evidence/p11-shortcut-external-change.md`
- Create (if needed): `docs/evidence/p11-shortcut-probe.cpp` (small KF6/KGlobalAccel client) with a documented CMake recipe
- Modify: `docs/TESTING.md`, `docs/capability-matrix.md`

**Interfaces:**
- Consumes: `org.kde.KGlobalAccel.setShortcut`, signals from Task 1, app with isolated config.
- Produces: manual evidence with commands/IDs/keys/D-Bus responses; `virtual` classification for the isolated session.

- [ ] **Step 1: Prepare session** — `dbus-run-session` + `kwin_wayland --virtual --socket p11-kwin`, isolated XDG dirs; confirm `qdbus6 org.kde.kglobalaccel /kglobalaccel org.kde.KGlobalAccel.allComponents` and record PID/bus.
- [ ] **Step 2: Change externally** — with the app open, use the probe (or `qdbus6 ... setShortcut`) to change a test workspace key to a disposable sequence; capture the D-Bus response and app state before/after (`contexts`/`shortcutChanged` observed through log or AT-SPI). Repeat with key clearing (empty list) and confirm the mirror goes to `""`.
- [ ] **Step 3: Document** — write `docs/evidence/p11-shortcut-external-change.md` with raw commands, component/action names, PIDs, and result; update `TESTING.md`/`capability-matrix.md` with `virtual` (not `actual compositor verification`) and do not promote hardware.
- [ ] **Step 4: Commit** — `git add docs/evidence docs/TESTING.md docs/capability-matrix.md && git commit -m "docs: record external KGlobalAccel change evidence"`.

### Task 3: Stable QuickTest in CTest

**Files:**
- Create: `tests/qml/tst_layout_editor.cpp`, `tests/qml/CMakeLists.txt` (or a block in `tests/CMakeLists.txt`)
- Modify: `tests/CMakeLists.txt`
- Possibly modify: `CMakeLists.txt` (only if `Qt6::QuickTest` needs an explicit `find_package`)

**Interfaces:**
- Consumes: `LayoutEditor.qml`, `WorkspaceListModel`, `WorkspaceRepository`, `Settings`, `SettingsModel`, `i18n` via context property.
- Produces: CTest target `qml-layout-editor` with validation/removal/error tests; no pixel diff.

- [ ] **Step 1: Harness** — create `tests/qml/tst_layout_editor.cpp` with `QTEST_MAIN`, `QQmlEngine`, `WorkspaceRepository` over `QTemporaryDir`, real `WorkspaceListModel`, real `Settings`/`SettingsModel`; provide context properties `workspaceModel`, `settingsModel`, `activationService` (a minimal QObject with the methods used by LayoutEditor) and an `i18n` object with `Q_INVOKABLE QString i18n(const QString&)`; load `LayoutEditor.qml` by a relative path passed through a compile macro (`P11_QML_DIR`), never an absolute path.
- [ ] **Step 2: Tests** — slots: `editorLoadsEmptyState()`, `removeProfileButtonUsesAccessibleName()` (checks `Accessible.name`/`description` and that `workspaceModel.removeProfile` is called when the button is activated via `QMetaObject::invokeMethod` or a `QQuickItem` signal), `danglingUserRuleIdShowsError()`. If one of these cannot be stable, document the exact reason and keep only the stable ones.
- [ ] **Step 3: Register in CTest** — add `add_subdirectory(qml)` in `tests/CMakeLists.txt`, `find_package(Qt6 COMPONENTS QuickTest REQUIRED)` when `BUILD_TESTING`, `qt_add_executable`, link `Qt6::QuickTest` and the model sources needed; `add_test(NAME qml-layout-editor ...)`, `ENVIRONMENT QT_QPA_PLATFORM=offscreen`.
- [ ] **Step 4: Verify** — `cmake --build --preset dev && ctest --preset dev -R qml-layout-editor --output-on-failure`; then `ctest --preset dev` (new count) and `cmake --preset release && cmake --build --preset release && ctest --preset release`.
- [ ] **Step 5: Commit** — `git add tests/CMakeLists.txt tests/qml CMakeLists.txt && git commit -m "test: add QML editor coverage with Qt Quick Test"`.

### Task 4: AT-SPI observed in an isolated session

**Files:**
- Create: `tests/qml/p11_atspi_probe.py`, `docs/evidence/p11-atspi.md`
- Modify: `docs/TESTING.md`, `docs/capability-matrix.md`

**Interfaces:**
- Consumes: `org.a11y.Bus`, `pyatspi`, app isolated in virtual KWin.
- Produces: manual evidence with a raw AT-SPI tree, names/descriptions/states, and a stop rule.

- [ ] **Step 1: Check the bus** — confirm `busctl --user list | grep a11y`; create a new `XDG_RUNTIME_DIR=/tmp/opencode/p11-atspi-runtime` and confirm the `at-spi/bus_0` socket is different from the user's session; if not, stop and classify as `blocked`.
- [ ] **Step 2: Script** — write `tests/qml/p11_atspi_probe.py` that connects to the bus, finds the `Linux Context` application, lists windows/elements with `name`, `description`, `role`, `states`, looks for the "Remover perfil"/"Remover regra" buttons, and writes the raw tree to stdout; no clicks on other people's windows; external `timeout` of 60 s.
- [ ] **Step 3: Run** — one attempt; if the worker dies (`-6`), retry at most once with a new runtime dir; then classify as `blocked`. Save stdout/stderr in `docs/evidence/p11-atspi-tree.log`.
- [ ] **Step 4: Document** — `docs/evidence/p11-atspi.md` with commands, results, and the `virtual` label; update `TESTING.md`/`capability-matrix.md`; do not claim AT-SPI in the user's session.
- [ ] **Step 5: Commit** — `git add tests/qml/p11_atspi_probe.py docs/evidence docs/TESTING.md docs/capability-matrix.md && git commit -m "test: observe editor accessibility via pyatspi"`.

### Task 5: Hardware, docs, and closeout

**Files:**
- Modify: `README.md`, `docs/ROADMAP.md`, `docs/TESTING.md`, `docs/INTEGRATION_PROCEDURE.md`, `docs/capability-matrix.md`, `docs/SECURITY_AUDIT.md`, `docs/RELEASE_CHECKLIST.md`, `docs/RELEASE_PROCESS.md`, `docs/USER_GUIDE.md`, `docs/RELEASE_NOTES.md`, `docs/decisions/ADR-0010-extensibility.md`
- Create/Modify: hardware evidence in `docs/evidence/p11-hardware.md`

**Interfaces:**
- Consumes: results from Tasks 1–4; green CI `https://github.com/NyaPuma/linux-context/actions/runs/46306674576` (19/19).
- Produces: consistent docs, Phase 11 in the roadmap, explicit classifications.

- [ ] **Step 1: Hardware** — run `kscreen-doctor -o` and `wayland-info` in the real session, save raw output in `docs/evidence/p11-hardware.md`; confirm one physical output and mark two monitors, mixed scale, serial, and dynamic topology as `unverified`/`blocked`. Do not create extra virtual outputs to fake hardware.
- [ ] **Step 2: Reconciliation** — update docs with shortcut sync (including D-Bus signals and no polling), QuickTest now in CTest (if stable), AT-SPI observed/blocked as the result shows, green CI with URL and 19/19, and Phase 11 in the roadmap; fix the claim that Phase 10 CI was `unverified`.
- [ ] **Step 3: Verify** — `git diff --check`, `ctest --preset dev` and `ctest --preset release` with final counts, `qmllint`, `clang-format --diff`; confirm no document claims publication, signing, another compositor, or dual physical monitors.
- [ ] **Step 4: Commit** — `git add README.md docs && git commit -m "docs: reconcile phase 11 evidence and status"`.

## Final verification

1. Debug and Release: configure/build/ctest with exact counts.
2. clang-format, qmllint, clang-tidy when applicable; `git diff --check`.
3. Whole-branch review by an independent subagent and a single fix wave if needed.
4. Merge to `main` and push only after a clean review; no tag, signing, or Release. Final report with explicit classifications and CI URL.
