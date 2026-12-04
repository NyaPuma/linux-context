# Design — Phase 10: Real Desktop Integration & Multi-Output Reliability

- Date: 2026-11-29
- Status: accepted for autonomous execution (the user approved moving forward after the approach summary)
- Related: ADR-0007..0012, docs/ROADMAP.md, TESTING.md, INTEGRATION_PROCEDURE.md, capability-matrix.md, RELEASE_CHECKLIST.md

## Goal and why

Make the integrations that are already built behave predictably in real conditions: multiple KWin outputs, automatic triggers, global shortcuts, themes/accessibility, and CI itself. This is not a new-features phase. Phase 9 left a technical RC with real single-screen evidence; Phase 10 needs to close the gaps that still make it hard to trust behavior when windows, screens, shortcuts, and triggers interact.

## Pre-audit (observed facts)

- `main` at `e8e2268`, clean; baseline Debug 21/21 and Release 21/21; CI for commit `46283717225` finished with 19/19 steps `success` (`https://github.com/NyaPuma/linux-context/actions/runs/46283717225`).
- KWin 6.8.3 accepts `--virtual` and `--output-count <count>`; there is a single physical screen `eDP-1` 1920x1080@60. `kwin-mcp` became available again after the session change.
- Defects confirmed by reading the code: `Refused` runs consume the 5 s cooldown (`automation_engine.cpp:247-263`); `setShortcut()` accepts the cached sequence without reading KGlobalAccel again (`global_shortcut_manager.cpp:90-94`); `userRuleId` is free text with no validation; removing a rule in the editor reloads and drops unsaved edits; `saveProfile`/`saveUserRule`/`saveAutomation` delete by ID without filtering by workspace.
- Evidence gaps: no real `listDisplays()` test; JS atomicity harness outside CTest; no automatic trigger fired in a real session; real shortcut conflicts and external changes through kcm still need checking; theme/AT-SPI combinations have no conclusive matrix.
- Tracking is out of date: the 47 checkboxes in the Phase 9 plan are still unchecked even though all the work was committed; `TESTING.md` has no Task 8 section and says `qmllint` is unavailable; `README.md:191-193` contradicts the real `listDisplays()`/profile evidence.

## Goals

1. An isolated, reproducible KWin environment with two virtual outputs; `listDisplays()` with multiple outputs; multi-output profile restore (auto and by ID) with observed geometry/output.
2. SessionStart/FileAppeared/Timer triggers fired in the real app with isolated data and a deterministic result (SQLite history), including revocation, dedupe, and re-registration.
3. Real `KGlobalAccel` registration/conflict, idempotency, cleanup when a workspace is removed, and activation always going through the confirmation dialog.
4. Theme matrix (global KDE × app preference × runtime × style) and AT-SPI/keyboard checks for removals and confirmations.
5. Fix the confirmed defects with regression tests and add `listDisplays`/JS coverage to CTest when possible.
6. Reconcile tracking/docs without rewriting historical evidence.

## Non-goals

Publish/tag/sign; change identity/version; enable GNOME/Sway/Hyprland; native plugins; root/network/telemetry; visual redesign; migrate the SQLite schema unless there is a concrete need; promote `Weak`/`Probable`; repeat Phase 9 work that is already correct.

## Approaches considered

| Area | Choice | Rejected alternative |
|---|---|---|
| A1 environment | `dbus-run-session` + `kwin_wayland --virtual --output-count 2`, evidence labeled `virtual`; live single-screen session as a no-regression check | Use `kwin-mcp session_start(output_count)` without confirming the parameter (it already failed in Phase 9) |
| A2/A3 inventory and profile | Call `listDisplays()` on the real backend; observe geometry/output through logs and D-Bus; C++ tests for field/order validation | Assume the backend compiles and infer behavior |
| A4 hardware | One real physical screen; two physical screens stay `blocked`/`unverified` | Label virtual screens as physical |
| B triggers | SQLite history as the deterministic marker; harmless `delay`/`launch` actions with isolated data | Launch arbitrary user apps |
| C shortcuts | Isolated KConfig data and a throwaway sequence; D-Bus `invokeShortcut` for verification; external kcm changes stay `unverified` if there is no reliable API | Change the user's real shortcuts |
| D QML | AT-SPI first, screenshots as a complement; fix only observed validation/a11y defects | Pixel-diff or a new UI testing framework |
| E/CI | Add tests to CTest only if dependencies exist; otherwise document the manual command | Hide warnings or weaken checks |

## Implementation decisions

1. **Cooldown:** `createPending(..., countAsStart)` only counts as a start when the run actually starts; refusals because of `enabled`/consent do not consume cooldown. Regression test with a non-zero cooldown.
2. **Shortcuts:** `setShortcut()` stops trusting the cache to accept an equal sequence; it checks `KGlobalAccel::isGlobalShortcutAvailable()` again and reads back the saved value. External changes while the app is running still have no notification: record this as `unverified`/needs refresh or restart, with no polling.
3. **Editor:** validate `userRuleId` against rules in the same workspace in `saveLayoutDraft()`; keep `validateLayoutDraft()` as a shape validation. Removal buttons get an `Accessible.description`. Removing a saved record still reloads the list (existing behavior); the risk of losing unsaved edits is documented, not redesigned in this phase.
4. **Repository:** `saveProfile`, `saveUserRule`, and `saveAutomation` limit `DELETE` by `workspace_id`, using the entity's workspace; same direction already used by `saveLayoutDraft()`.
5. **Multi-output:** do not change the profile schema. If validation shows a profile with rules for several outputs is treated as belonging to one output, adjust compatibility to consider all identities present in the rules, without promoting weak matches or making up information.
6. **Evidence:** keep the four levels (`unit-tested`, `simulated backend`, `actual compositor verification`, `unverified`). KWin virtual with two outputs is always `virtual`; only the current physical screen gives `actual compositor verification`.
7. **Tracking:** mark the 47 Phase 9 plan steps based on existing commits; add a note that the checkboxes were synced on 2026-11-29, without changing the historical content.

## Builder-check decisions

1. **Theme matrix:** axes = (a) global KDE scheme in an isolated `kdeglobals` (`BreezeLight`/`BreezeDark`), (b) app preference (`System`/`Light`/`Dark`), (c) `runtime` = change the preference in the UI while the app is open, (d) `style` = Qt Quick Controls style, default `org.kde.desktop`, with `Fusion` only as a comparison if installed. Required real coverage: one pair per global scheme with `System` preference, one with an explicit light/dark preference, and one runtime change; real screenshots of those cases, not all nine combinations. The global scheme is changed **only** in an isolated `XDG_CONFIG_HOME` before launching the app, never in the user's config — cost: unsampled combinations stay `unverified`.
2. **Global-shortcut confirmation:** this is a verification condition, not a behavior change. Set `confirmBeforeActivate=true` in the isolated profile and watch the dialog when the shortcut fires. `Main.qml` keeps honoring the user's preference; when it is false the shortcut activates directly, as the existing contract — cost: no product change; the false-preference behavior stays documented.
3. **Real `KGlobalAccel` conflict:** show (a) a conflict with another independent process using a throwaway sequence inside `dbus-run-session` with an isolated `kglobalacceld`, and (b) a duplicate between workspaces in the same app (already `unit-tested`). In the live session only the app's own shortcut is invoked with isolated config; real user shortcuts are not changed. External changes through kcm while the app is running stay `unverified`/need refresh or restart — cost: needs an extra harness for the independent process; without it, inter-process conflict is reported as `blocked`.

## Planned verification

- Debug/Release: configure + build + `ctest` before and after changes.
- New tests: refusal cooldown, shortcut cache, invalid `userRuleId`, workspace-scoped delete, real `listDisplays` (skipped in CI), JS harness in CTest if `node` exists.
- Virtual KWin session with two outputs: `listDisplays`, capture/restore with two windows, auto and by ID, negatives (missing output, incompatible resolution/scale, swapped order, missing/ambiguous selector).
- Live single-screen session: Phase 9 cycle as a no-regression check; automatic triggers; global shortcut.
- QML: theme matrix with real screenshots; AT-SPI for removal/confirmation; `qmllint`.
- CI: run the steps locally and confirm the latest remote run; URL and counts in the final report.
