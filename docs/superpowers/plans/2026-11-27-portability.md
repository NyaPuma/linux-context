# Phase 7 — Portability research — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:subagent-driven-development. Steps use checkbox (`- [ ]`) syntax.

**Goal:** Research and implement read-only adapters for Sway/Hyprland and an explicit GNOME adapter, without claiming support that has not been validated.

**Architecture:** Domain port (`WindowManagerBackend`) → Infrastructure adapters (local Sway/Hyprland IPC) → Application compatibility matrix. No factory/wiring in production until a real POC exists.

**Tech Stack:** C++20, Qt 6.12 (`QLocalSocket`/`QLocalServer` in tests), CMake/Ninja, Qt Test/CTest.

**Spec:** `docs/superpowers/specs/2026-11-27-portability-design.md`

## Global Constraints

- C++20/Qt6/KF6; `QT_NO_KEYWORDS`; no new dependencies; QML untouched.
- No shell/root/remote network; local Unix sockets with a validated path.
- No window is moved; `restoreLayout()` returns `Unsupported` outside validated KWin.
- `CompositorBackends::capabilities()` stays empty for non-Plasma; the UI keeps showing "to be validated".
- Window IDs from other compositors are session-only, never a persisted key.
- Tests with fake IPC are not evidence of a real compositor; docs must say `unverified`.
- The 19 existing CTest targets stay green; clang-format/tidy/clazy/qmllint/validators.
- No Phase 8, no compositor installation, no VMs.

## Review Focus

- Hyprland framing mixed up → follow the verified `hyprctl` contract (Task 2).
- Backend not wired to the UI but returning `Supported` → empty matrix and `captureLayout` Unsupported (Tasks 1/4).
- Unreadable version accepted → `Unavailable` (Tasks 1/2).
- Window ID persisted as a key → session string only (Tasks 1/2).
- Docs claiming support → four evidence levels and `unverified` (Task 4).

---

### Task 1: Port and Sway adapter

**Files:** Modify `src/domain/ports/window_manager_backend.h`; Create `src/infrastructure/sway/sway_backend.h/.cpp`; Test `tests/tst_sway_backend.cpp`.

- [ ] **Step 1:** Tests with fake i3 IPC (`GET_VERSION=7`, `GET_OUTPUTS=3`, `GET_WORKSPACES=1`, `GET_TREE=4`): `i3-ipc` framing, version read, windows mapped, outputs mapped, invalid payload/timeout rejected, unreadable version => Unavailable, `captureLayout`/`restoreLayout` Unsupported. Confirm failure.
- [ ] **Step 2:** Add virtual default `backendVersion()` and implement `SwayBackend` as read-only.
- [ ] **Step 3:** Wire the new target in `tests/CMakeLists.txt`; build + ctest up to 20 green targets; clang-format.
- [ ] **Step 4:** Commit `feat: read-only Sway IPC backend`.

### Task 2: Hyprland adapter

**Files:** Create `src/infrastructure/hyprland/hyprland_backend.h/.cpp`; Test `tests/tst_hyprland_backend.cpp`.

- [ ] **Step 1:** Tests with fake Hyprland IPC: raw command `j/clients`, `j/monitors`, `j/workspaces`, `j/version`; one connection per command; read to EOF; `error:` => failure; timeouts; field mapping; unreadable version; restore Unsupported. Confirm failure.
- [ ] **Step 2:** Implement `HyprlandBackend` as read-only with `QLocalSocket`, JSON validation, and limits.
- [ ] **Step 3:** build + ctest up to 21 green targets; clang-format.
- [ ] **Step 4:** Commit `feat: read-only Hyprland IPC backend`.

### Task 3: GNOME adapter and matrix

**Files:** Create `src/infrastructure/gnome/gnome_backend.h/.cpp`; Modify `src/infrastructure/compositor_backends.cpp`/`.h`, `tests/tst_desktop_environment.cpp`; docs `docs/capability-matrix.md`.

- [ ] **Step 1:** Tests: GNOME returns `Unsupported` with a message without trying D-Bus; the matrix stays empty for all non-Plasma after adding adapters; backend version is visible only through `backendVersion()`.
- [ ] **Step 2:** Implement the explicit GNOME adapter and update the matrix with evidence levels.
- [ ] **Step 3:** build + ctest green; commit `feat: explicit GNOME unsupported backend and matrix`.

### Task 4: Docs and final QA

**Files:** Modify `README.md`, `docs/ROADMAP.md`, `docs/ARCHITECTURE.md`, `docs/PLATFORM_SUPPORT.md`, `docs/SECURITY_AUDIT.md`, `docs/TESTING.md`, `docs/capability-matrix.md`; Create `docs/decisions/ADR-0011-portability.md`.

- [ ] **Step 1:** Document the investigated APIs, read-only adapters, lack of a real POC, the per-compositor/version/capability matrix, and next steps for a POC.
- [ ] **Step 2:** Run dev/release, clang-format/tidy/clazy/qmllint/validators; record limitations.
- [ ] **Step 3:** Final review of the whole branch and a report with decisions, files, commands, limitations, and the next phase (Phase 8 — release, only after POCs).
