# Phase 3.2 — Real-world validation and hardening — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:subagent-driven-development. Steps use checkbox (`- [ ]`) syntax.

**Goal:** Validate Phase 3.1 on real Plasma Wayland usage and fix matching, single-instance, and security risks before Phase 4.

**Architecture:** Domain (`WindowMatcher`) → Application (`InstanceController`, `ActivationService`) → Ports → Infrastructure (KWin v2, SQLite/KConfig, D-Bus). QML only shows and wires `raiseRequested`.

**Tech Stack:** C++20, Qt 6.12, KF6, SQLite, Qt Test/CTest, KWin Scripting API 6, MCP `kwin-mcp`, Node harness.

**Spec:** `docs/superpowers/specs/2026-11-27-real-world-validation-design.md`

## Global Constraints

- C++20/Qt6/KF6; `QT_NO_KEYWORDS`; no business logic in QML; no new dependencies.
- Only `Exact`/`High` allow movement; `Weak`/`Probable`/ambiguous fail without moving anything.
- One `WindowMatch` per selector; nothing is discarded; legacy `legacyWindowId` is preserved.
- D-Bus is local to the user; payloads are limited; peer verification via `QDBusContext`.
- `0600` for SQLite/KConfig; KWin script `0644` documented; no shell/root/network/executed plugins.
- The 14 existing CTest targets stay green in dev and release; clang-format/tidy/clazy/qmllint/validators.
- Real session uses only windows opened by the procedure; never close the user's windows.
- No Phase 4, GNOME/Sway/Hyprland, or plugin execution.

## Review Focus

- Local tie with a single global solution → global matching with a lexicographic profile and rejection of alternative optimal assignments (Task 1).
- Second instance shows "Backend unavailable" → D-Bus guard with an observable `Raise()` (Task 2).
- `PushResult` faked by another process or a giant payload → UID check + limit before parsing (Task 3).
- Local files readable by others → explicit `0600` on SQLite/KConfig (Task 3).
- Two screens/missing monitor → KWin virtual session with 2 outputs, never a mock (Task 5).

---

### Task 1: Global assignment in the matcher

**Files:** Modify `src/application/window_matcher.h/.cpp`; Test `tests/tst_window_matcher.cpp`, `tests/tst_activation_service.cpp`.

**Interfaces:**
- Consumes `WindowSelector`, `MatchConfidence`, `WindowMatch` (ADR-0006).
- Produces `WindowMatcher::match()` with the same contract (one entry per selector), but using global assignment over `Exact`/`High` edges.

- [ ] **Step 1:** Write adversarial tests: (a) two selectors, two windows, local `High` tie on the first but a single global assignment; (b) overlapping selectors with three windows from the same app; (c) two distinct optimal assignments → `Ambiguous` for the selectors involved; (d) `Weak`/`Probable` never promoted; (e) legacy Exact preserved. Confirm current tests fail.
- [ ] **Step 2:** Implement a bipartite graph with `Exact`/`High` edges, deterministic search with pruning (≤256), best lexicographic profile, and uniqueness check. Do not alter the public API.
- [ ] **Step 3:** build + ctest: 14 targets green; `git clang-format --diff HEAD` clean.
- [ ] **Step 4:** Commit `feat: global one-to-one window assignment`.

### Task 2: Single instance and Raise

**Files:** Create `src/application/instance_controller.h/.cpp`; Modify `src/main.cpp`, `src/CMakeLists.txt`, `src/qml/Main.qml`, `tests/CMakeLists.txt`; Test `tests/tst_instance_controller.cpp`.

**Interfaces:**
- Produces `InstanceController` with `tryAcquire()` (bool), `requestRaise()`, and `raiseRequested()` signal.
- Serves `org.linuxcontext.App` `/linuxcontext/app` `org.linuxcontext.App1` with `Raise()` method.

- [ ] **Step 1:** Write a test with a session bus and a unique name per test: first instance acquires; second detects it, calls `Raise()`, and receives the signal; after the first releases, a new instance acquires. Confirm failure.
- [ ] **Step 2:** Implement the guard and wire `raiseRequested` in QML to `root.requestActivate()`; the second instance exits with code 0 without registering `org.linuxcontext.Agent`.
- [ ] **Step 3:** Clean unregister on shutdown and try `unloadScript("linux-context")` without affecting other scripts.
- [ ] **Step 4:** build + ctest + real second-instance check; commit `feat: single-instance policy with raise`.

### Task 3: Security hardening

**Files:** Modify `src/infrastructure/kwin/kwin_window_backend.h/.cpp`, `src/infrastructure/database.cpp`, `src/infrastructure/settings.*`, `src/presentation/settings_model.*`; Test `tests/tst_window_protocol.cpp`, `tests/tst_workspace_repository.cpp`, `tests/tst_settings.cpp`.

- [ ] **Step 1:** Write tests: D-Bus payload >64 KiB rejected before parsing; caller with a different UID refused (when it can be simulated); `0600` permissions on SQLite and KConfig; malformed event still rejected.
- [ ] **Step 2:** Implement the limit and peer verification with `QDBusContext::calledFromDBus()`; apply `0600` after creation/open and `sync()`; document the KWin script exception.
- [ ] **Step 3:** build + ctest: green; commit `fix: harden D-Bus and local file permissions`.

### Task 4: Real close→reopen→restore integration

**Files:** Create `docs/INTEGRATION_PROCEDURE.md`; Modify `docs/TESTING.md`; evidence in `docs/screenshots/`.

- [ ] **Step 1:** Write a reproducible procedure with kwin-mcp: launch only Konsole/Dolphin for the procedure, create a context, capture, close those windows, activate, observe `windowAdded` and final geometry; make success and failure criteria explicit.
- [ ] **Step 2:** Run it in a real Plasma Wayland session, save outputs/screenshots, and record honest results (including failures).
- [ ] **Step 3:** Update TESTING.md with what was actually observed; commit `test: real close-reopen-restore cycle`.

### Task 5: Multi-monitor with virtual KWin

**Files:** Modify `docs/capability-matrix.md`, `docs/PLATFORM_SUPPORT.md`, `docs/TESTING.md`; evidence if available.

- [ ] **Step 1:** Try a virtual KWin session with `output_count=2` via `kwin-mcp session_start`, running the app with `XDG_CURRENT_DESKTOP=KDE`/`XDG_SESSION_TYPE=wayland`.
- [ ] **Step 2:** Check `output.name`/`serialNumber`, removal of the target monitor, and order change; save real outputs. If the session does not support the script/agent, document it as not validated — never simulate success.
- [ ] **Step 3:** Update the matrix and docs to distinguish a real virtual KWin session from physical monitors; commit `test: two-output KWin validation or documented limitation`.

### Task 6: Docs, QA, and final report

**Files:** Modify `README.md`, `docs/ROADMAP.md`, `docs/ARCHITECTURE.md`, `docs/SECURITY_AUDIT.md`, `docs/TESTING.md`, `docs/capability-matrix.md`, `docs/PLATFORM_SUPPORT.md`; Create `docs/decisions/ADR-0007-instance-and-hardening.md`.

- [ ] **Step 1:** Document the disposition of each audit finding, the single-instance policy, global matching, and real/virtual/simulated/unverified results.
- [ ] **Step 2:** Run dev+release, clang-format/tidy/clazy/qmllint, validators; check light/dark themes and available scales.
- [ ] **Step 3:** Final review of the whole branch; report with files, commands, evidence, limitations, and the recommended next phase (Phase 4 — visual layout editor).
