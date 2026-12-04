# Design — Phase 11: Hardware & API gaps

- Date: 2026-11-30
- Status: accepted (the user chose approach 1: close the Phase 10 blockers with the tools now available)
- Worktree: `phase11-hardware-api` from `7cb38d5`
- Related: ADR-0007..0012, docs/ROADMAP.md, TESTING.md, capability-matrix.md, RELEASE_CHECKLIST.md, RELEASE_PROCESS.md

## Goal and why

Phase 10 validated virtual multi-output, triggers, and shortcuts, but left three gaps because of missing tools: automated QuickTest, syncing shortcuts changed externally, and live AT-SPI (the worker died). Phase 11 closes those gaps using the capabilities now available and confirms what still depends on hardware.

Facts observed in the recon:

- Real Wayland session, but **a single physical screen** `eDP-1`, 1920x1080@60; `kscreen-doctor -o` shows one output.
- `kwin-mcp` was intermittently available in this session; it is not treated as a dependency. `pyatspi`, `org.a11y.Bus`, `wtype`, `ydotool`, `grim`, `qdbus6`, `busctl`, and `Qt6QuickTest` (`/usr/lib/cmake/Qt6QuickTest`) exist.
- Real introspection: `org.kde.KGlobalAccel` exposes `yourShortcutGotChanged(QStringList, int[])` and `yourShortcutsChanged(QStringList, ...)` — there is a notification API, so Phase 10 can be improved without polling.
- `qmllint` is not in PATH but exists at `/usr/lib/qt6/bin/qmllint`.
- The Phase 10 CI (`https://github.com/NyaPuma/linux-context/actions/runs/46306674576`) finished `success` with 19/19 steps; the docs still describe it as `unverified`.

## Goals

1. Subscribe to KGlobalAccel external-change signals and update app state at runtime, with no polling, with seam tests and one real D-Bus test.
2. Integrate `Qt6::QuickTest` into CTest with a harness that provides the context properties (`settingsModel`, `workspaceModel`, `activationService`, `i18n`) and tests stable editor behavior (validation, removal, error), with no pixel diffs and no production changes.
3. Validate AT-SPI in a live Plasma Wayland session using `pyatspi`, with isolated data/config; record names, descriptions, states, and focus for removal buttons and dialogs.
4. Confirm and document the hardware blocker (two physical monitors, mixed scaling, serial, dynamic topology) without promoting virtual evidence.
5. Reconcile docs/roadmap/ADRs with the real evidence from Phase 10 and this phase, including the green CI and the new shortcut-sync decision.

## Non-goals

Publish/tag/sign; change identity or version; enable GNOME/Sway/Hyprland; native plugins; root/telemetry/network/accounts; visual redesign; repeat Phases 9/10; schema migration; promote `Weak`/`Probable`; change timer limits or `SessionStart` semantics.

## Approaches

| Area | Choice | Rejected alternative |
|---|---|---|
| External shortcuts | Subscribe to `yourShortcutGotChanged`/`yourShortcutsChanged` through `QDBusConnection::sessionBus()`, plus a public `refreshShortcuts()` for explicit refresh | Polling — no evidence it is needed and the user forbade it |
| QuickTest | Test harness with context properties and a real model backed by a temporary SQLite DB; validation/removal tests | Full model stub (less value) and pixel diff (brittle) |
| Live AT-SPI | Versioned `pyatspi` script, connected to `org.a11y.Bus`, with an isolated app | Depend on `kwin-mcp` (not reliably available) |
| Hardware | Confirm one physical output and keep `unverified`; do not simulate a physical monitor | Label virtual outputs as physical |

## Implementation decisions

1. **Shortcut sync:** `GlobalShortcutManager` hooks both KGlobalAccel D-Bus signals to the same read path used by `sync()` — reread the saved value per action, update `m_sequences`, emit `shortcutChanged`/`contextsChanged`, and clear stale errors. It never writes to KGlobalAccel in response to the signal; it only reacts. Tests: a seam to simulate an external value and one real test that changes the key through D-Bus and checks the update.
2. **Explicit refresh:** `refreshShortcuts()` is public and idempotent; useful when the app does not receive the signal (for example, the daemon started later). Activation still goes through `Main.qml:activateWorkspace()` and the confirmation preference.
3. **QuickTest:** tests use a real `WorkspaceListModel` backed by a temporary DB and minimal stubs only for `settingsModel`/`activationService`/`i18n`. No business logic is duplicated in QML test code. If a test cannot be made stable, it is documented as a blocker, not forced.
4. **AT-SPI:** the test script is versioned in `tests/qml/` or `docs/evidence/` with commands and raw output; worker failure is reported as `blocked`, not hidden.
5. **ADR-0013** records the D-Bus signal sync decision and the rejection of polling.
6. **Evidence:** the four levels stay; two-physical-screen hardware remains `unverified`/`blocked`; Phase 10 CI is cited as `success` with URL and 19/19.

## Builder-check decisions

1. **Live vs virtual AT-SPI:** use `dbus-run-session` + `kwin_wayland --virtual` with an isolated `XDG_RUNTIME_DIR` and XDG dirs, and label it as `virtual`. Never stop the user's real instance: the `InstanceController` would raise the existing window and the isolated app would exit. Before retrying, check whether `org.a11y.Bus`/`at-spi-bus-laun` still share the same `at-spi/bus_0`; with an isolated `XDG_RUNTIME_DIR` the socket changes. Cost: AT-SPI in the user's session stays `unverified`.
2. **External-change handler:** mirror only the value saved by the daemon — never write to KGlobalAccel in response to the signal. If the daemon clears the key, remove the local value and emit `shortcutChanged(id, "")`; if the new value duplicates another local context, keep the mirror (the daemon is the truth) and report an informational error without deleting the daemon entry. Do not clear the global `m_errorMessage` in the handler (it may belong to another operation). Cost: two contexts may temporarily show the same key, but the state is truthful and non-destructive.
3. **Who calls `refreshShortcuts()`:** public API + `QDBusServiceWatcher` on `org.kde.kglobalaccel`, connected to `refreshShortcuts()` when the daemon appears; no new QML control. Cost: small watcher and race handling, no new UI surface.
4. **Real external-change test:** manual evidence in `docs/evidence/` with `dbus-run-session`, isolated KWin, and `org.kde.KGlobalAccel.setShortcut` called by an independent process; CTest keeps only the seam test for the handler, with `QSKIP` when there is no daemon. Cost: the real test does not run in CI, and that is documented explicitly.
5. **`pyatspi` script:** versioned manual evidence, not registered in CTest (avoids failure in headless CI). Stop rule: one attempt; if the worker dies (`-6`) or the bus is not accessible, retry at most once with a new `XDG_RUNTIME_DIR` and then classify as `blocked`. Cost: no AT-SPI coverage in CI.

## Planned verification

- Debug/Release: configure + build + `ctest` before and after; QuickTest registered in CTest and therefore in both presets and CI.
- clang-format on changed C++, `qmllint` on all QML, `clang-tidy` when applicable.
- Real shortcut test: `dbus-run-session` with isolated KWin, change sequence through `org.kde.KGlobalAccel.setShortcut` from an independent process, and watch the app update.
- Live AT-SPI: `pyatspi` with an isolated app, without killing unrelated windows; screenshots if possible.
- Docs: ROADMAP Phase 11, TESTING, capability-matrix, SECURITY_AUDIT, RELEASE_CHECKLIST/PROCESS, USER_GUIDE, README, and ADR-0013; no release claim.

## Known risks

- The D-Bus signal may arrive with an action ID from another component; the handler filters by the app's action name.
- QuickTest with Kirigami may need `QQmlApplicationEngine` or styles; if the harness becomes unstable, the blocker is documented with the exact command.
- Live AT-SPI already failed once with worker `-6`; the new attempt is limited and honest.
