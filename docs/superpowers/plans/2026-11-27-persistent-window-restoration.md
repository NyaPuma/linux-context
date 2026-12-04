# Phase 3.1 — Reliable window restore — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:subagent-driven-development. Steps use checkbox (`- [ ]`) syntax.

**Goal:** Replace the volatile `windowId` identity with persistent selectors, using deterministic matching and a bounded wait for windows after startup, with no fake success.

**Architecture:** Pure domain (`WindowSelector`, `WindowMatcher`) → Application (`WindowStartupTracker`, `ActivationService`) → Ports (`WindowManagerBackend`) → Infrastructure (KWin v2 script + SQLite migration 4). QML only shows state.

**Tech Stack:** C++20, Qt 6.12, Kirigami/KF6, SQLite, CMake/Ninja, Qt Test/CTest, KWin Scripting API 6.

**Spec:** `docs/superpowers/specs/2026-11-27-persistent-window-restoration-design.md`

## Global Constraints

- C++20/Qt6/KF6; `QT_NO_KEYWORDS` (`Q_EMIT`, `Q_SIGNALS`, `Q_SLOTS`); no business logic in QML.
- Use only documented KWin 6 API properties: `desktopFileName`, `resourceClass`, `resourceName`, `windowRole`, `caption`, `normalWindow`, `transient`, `pid`, `output.name`, `output.serialNumber`, `windowAdded`, `windowRemoved`.
- `internalId` and PID can **never** be the only persisted key; the legacy `windowId` is only an Exact hint in the current session.
- Confidence: `None`/`Weak`/`Probable` do not allow movement; ambiguity blocks everything; restore is all-or-nothing.
- Protocol `org.linuxcontext.kwin.v2`, `kVersion = 2`; strict validation in both directions; `PushState` is separate from results.
- Export `schemaVersion: 2`; import accepts 1 and 2 with migration; future versions are rejected with an explanation.
- SQLite: migration 4 is transactional with rollback; keep all old data.
- No shell, sudo, root, telemetry, network, or executed plugins; D-Bus only on the local session.
- `cmake --build --preset dev` + `ctest --preset dev`, release build, clang-format, clang-tidy/clazy, metadata validators; real Plasma Wayland session for visual verification.
- Isolated worktree; one change per task; TDD; docs and roadmap updated only with real evidence.

## Review Focus

- Dynamic title changes between capture and restore → use `titleKey` as a `Probable` signal, never move on it alone (Task 2).
- Two windows from the same app with the same `resourceClass` → ambiguity detected, none moved (Task 2).
- An expected window appears late → the tracker waits for events with timeout/cancel, without blocking the GUI (Task 4).
- Target monitor disappears → `unavailable` with name/serial, no window moved (Tasks 3 and 6).
- Old schema 1 export → migrate to selectors without losing geometry (Task 5).

---

### Task 1: Persistent identity model

**Files:**
- Create `src/domain/window_identity.h`
- Modify `src/domain/ports/window_manager_backend.h`
- Test `tests/tst_window_identity.cpp`

**Interfaces:**
- Produces `struct WindowSelector {QString desktopFileName, resourceClass, resourceName, windowRole, normalizedTitle, titleKey, outputName, outputSerial, legacyWindowId, userRuleId; bool normalWindow=true; bool transient=false; int ordinal=-1;}` — `userRuleId` is reserved for user-defined rules (no logic in this phase).
- Produces `enum class MatchConfidence {None, Weak, Probable, High, Exact}`, `struct WindowMatch {int ruleIndex=-1; int windowIndex=-1; QString matchedWindowId; MatchConfidence confidence=MatchConfidence::None; QString reason;}` — `matchedWindowId` is assigned after a successful match (session identity, not persisted as a key), `QString normalizeTitle(const QString&)`.
- Consumes/extends `WindowInfo` with `desktopFileName, resourceClass, resourceName, windowRole, normalWindow=true, transient=false, pid=-1, outputName, outputSerial` (all with safe defaults).

- [ ] **Step 1:** Write `tst_window_identity.cpp`: `normalizeTitle` does NFKC + casefold + trim + whitespace collapse; `titleKey` gets the prefix before `" — "` and `" - "`; selectors with an empty `legacyWindowId` are not invalid.
- [ ] **Step 2:** Run the new target (no code yet) and confirm the compile failure.
- [ ] **Step 3:** Implement `window_identity.h` and extend `WindowInfo` with the documented fields and defaults.
- [ ] **Step 4:** Wire the target in `tests/CMakeLists.txt`; build + ctest: all tests pass.
- [ ] **Step 5:** clang-format; commit `feat: persistent window identity model`.

### Task 2: Deterministic matching engine

**Files:** Create `src/application/window_matcher.h/.cpp`; Test `tests/tst_window_matcher.cpp`.

**Interfaces:**
- Consumes `WindowSelector`, `WindowInfo`, `MatchConfidence`, `WindowMatch` (Task 1).
- Produces `namespace WindowMatcher { QList<WindowMatch> match(const QList<WindowSelector>& selectors, const QList<WindowInfo>& windows); }`.

- [ ] **Step 1:** Write tests covering: (1) same `legacyWindowId` → Exact; (2) `desktopFileName`+`windowRole`+class → High; (3) same normalized title, single pair → High; (4) same `titleKey` with a different title → Probable; (5) two windows with the same best score → `None`/`Ambiguous`, none moved; (6) `transient`/`!normalWindow` excluded; (7) missing/duplicate ordinal does not promote to High; (8) missing app → `None` with reason; (9) several windows of the same app with different roles → distinct deterministic matches.
- [ ] **Step 2:** Run the test and confirm it fails.
- [ ] **Step 3:** Implement pure scoring in order: Exact → High → Probable → Weak; candidates tied at the best level produce `None` with reason `ambiguous`; never use PID as a key.
- [ ] **Step 4:** build + ctest: all pass.
- [ ] **Step 5:** clang-format; commit `feat: deterministic window matching engine`.

### Task 3: KWin v2 protocol and lifecycle events

**Files:** Modify `src/infrastructure/window_protocol.h/.cpp`, `src/infrastructure/kwin/kwin_window_backend.h/.cpp`, `src/infrastructure/kwin/script/contents/code/main.js`; Test `tests/tst_window_protocol.cpp`.

**Interfaces:**
- Consumes the extended `WindowInfo`; `WindowTarget`.
- Produces `WindowProtocol::kVersion = 2`, `kName = "org.linuxcontext.kwin.v2"`; `WindowTarget` with `outputName`/`outputSerial`; `WindowProtocolSession::windowEvents` signal with `(WindowInfo info, bool added)`; `PushState` routed to events, not to `complete()`.

- [ ] **Step 1:** Write tests: v2 serialization of commands/results with the new fields; v1 rejected; `PushState` with `windowAdded` emits `windowEvents` and does **not** complete a pending request; `resultFromJson` with the new fields; size/character limits kept.
- [ ] **Step 2:** Run and confirm failure.
- [ ] **Step 3:** Implement v2 in the protocol and the script: `snapshot()` includes all documented properties; `windowAdded`/`windowRemoved` publish `PushState`; `applyTargets` resolves the monitor by `outputSerial`/`outputName` before the index and returns `unavailable` when the target does not exist; no external commands.
- [ ] **Step 4:** build + ctest + `node --check` on the script: all pass.
- [ ] **Step 5:** clang-format; commit `feat: KWin protocol v2 with lifecycle events`.

### Task 4: Startup tracking

**Files:** Create `src/application/window_startup_tracker.h/.cpp`; Test `tests/tst_window_startup_tracker.cpp`; Modify `src/domain/ports/window_manager_backend.h`, `src/infrastructure/kwin/kwin_window_backend.cpp`.

**Interfaces:**
- Consumes `WindowManagerBackend` (with `virtual void subscribeWindowEvents(std::function<void(WindowInfo,bool)>) {}` by default), `WindowMatcher`.
- Produces `class WindowStartupTracker : QObject` with `start(const QList<WindowSelector>&, int timeoutMs=20000)`, `cancel()`, signals `progress(int matched,int total)`, `finished(bool success, QString message, QList<WindowMatch> matches)`.

- [ ] **Step 1:** Write tests with a fake backend: window already exists (immediate success), window arrives after a delay (event), timeout with reason, cancellation with no late callbacks, monotonically increasing progress, all-or-nothing when one selector is missing.
- [ ] **Step 2:** Run and confirm failure.
- [ ] **Step 3:** Implement an async tracker with event subscription + initial `listWindows`; no sleeps in the GUI; central timeout and cancellation; expose matches only when all are `High`/`Exact`.
- [ ] **Step 4:** build + ctest: all pass.
- [ ] **Step 5:** clang-format; commit `feat: bounded startup tracking with cancellation`.

### Task 5: v4 persistence and schema 2 export

**Files:** Modify `src/infrastructure/database.cpp`, `src/infrastructure/workspace_repository.cpp`, `src/application/workspace_serializer.cpp`, `tests/tst_schema_migrations.cpp`, `tests/tst_workspace_serializer.cpp`.

**Interfaces:**
- Consumes `WindowSelector`, `WindowLayout`, migrations v1-v3.
- Produces migration 4 (`identity_version` in `window_layouts`, safe rewrite of old JSON), export `schemaVersion: 2` with a `selector` per window, import v1/v2.

- [ ] **Step 1:** Write tests: a v3 database with an old layout migrates to v4 without loss; rollback on failure; v2 export round trip with selectors; old v1 import migrates; `schemaVersion: 3` rejected with an actionable message; legacy `windowId` preserved.
- [ ] **Step 2:** Run and confirm failure.
- [ ] **Step 3:** Implement transactional migration 4 and symmetric v2 validation/serialization.
- [ ] **Step 4:** build + ctest: all pass.
- [ ] **Step 5:** clang-format; commit `feat: layout identity migration and export schema 2`.

### Task 6: Integration in ActivationService

**Files:** Modify `src/application/activation_service.h/.cpp`, `src/presentation/workspace_list_model.*` (progress property only), `src/qml/Main.qml` (progress label), `tests/tst_activation_service.cpp`.

**Interfaces:**
- Consumes `WindowStartupTracker`, `WindowMatcher`, migration 4, protocol v2.
- Produces `layoutProgress` (QString) and restore that applies selectors, not just `windowId`.

- [ ] **Step 1:** Write the 14 acceptance cases with a fake backend/simulated events, including: original instance still exists, relaunched app, several windows, dynamic title, ambiguity, missing app/window, late startup, cancellation, missing monitor, v1 import, migration, success only if all matched.
- [ ] **Step 2:** Run and confirm failure.
- [ ] **Step 3:** Implement selector capture and restore through the tracker with progress/cancellation and an all-or-nothing result; keep a safe legacy fallback.
- [ ] **Step 4:** build + ctest; validate QML through qmlcache and a real Wayland session, light/dark screenshots and 100%/150%.
- [ ] **Step 5:** clang-format; commit `feat: reliable workspace window restoration`.

### Task 7: Docs and final verification

**Files:** Modify `README.md`, `docs/ROADMAP.md`, `docs/ARCHITECTURE.md`, `docs/capability-matrix.md`, `docs/PLATFORM_SUPPORT.md`, `docs/SECURITY_AUDIT.md`, `docs/TESTING.md`; Create `docs/decisions/ADR-0006-window-identity.md`.

- [ ] **Step 1:** Document persistent identity, confidence, protocol v2, schema 2, migration 4, and real limitations (multi-monitor to be validated, transient/GTK/XWayland to be validated).
- [ ] **Step 2:** Mark only Phase 3/4 items with real evidence; do not start the visual layout editor.
- [ ] **Step 3:** Run dev + release, ctest, clang-format/tidy/clazy, qmlcachegen, appstreamcli/desktop-file-validate; repeat the real test on Plasma Wayland and save screenshots.
- [ ] **Step 4:** Final review of the whole branch and a report with decisions, files, results, limitations, and the recommended next phase.
