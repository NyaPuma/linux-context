# Testing and validation

> The most recent evidence sections are at the end of this file: Phase 9 (Task 7), Phase 10
> (Tasks 5–9), Phase 11 (Tasks 1–5), Phase 12, and Phase 13. The sections before that are the
> history of phases 0–6; the final Phase 6 QA is in the "Phase 6 — extensibility completion" section.

## Test layers

### C++ unit tests

Use Qt Test for entities, validation rules, repositories, serialization, and services. Each test should be independent and use temporary data.

The included test covers creating, listing, empty-name validation, and removing contexts through a temporary SQLite database.

### QML

Use Qt Quick Test for:

- empty state;
- opening/closing dialogs;
- form validation;
- error display;
- accessibility and keyboard focus;
- adaptation to different sizes.

Avoid putting complex business rules in JavaScript functions inside QML; test the C++ layer whenever possible.

### KDE/Wayland integration

Run in a real session, with different setups:

- one monitor and two monitors;
- 100%, 125%, 150%, and 200% scaling;
- supported Plasma Wayland version;
- native Wayland apps and XWayland apps;
- maximized, minimized, fullscreen, and dialog windows;
- monitor changes during a session;
- monitor disconnect/reconnect;
- multiple virtual desktops.

Window automation must be tested with real KWin. Do not accept success based only on mocks.

## Criteria for a visual change

- [x] Light and dark theme (Phase 9 Task 6; Phase 10 Task 9 — no claim is made that `Light` is fully correct).
- [ ] Long text and larger translations — long text exercised; alternative translations `unverified`.
- [ ] UI scaling and small screen — 150% and small screen not revalidated.
- [x] Full keyboard navigation (36 `Tab` steps measured in Phase 10 Task 9).
- [x] Consistent tab order — 36 `Tab` steps with accessible names observed via AT-SPI in a virtual KWin session (Task 9).
- [ ] Visible focus indicator on each step — `unverified` (not measured; the tab order above does not imply a confirmed visible focus).
- [x] Accessible names/descriptions/states read via AT-SPI in a virtual KWin session (Task 9) — includes the descriptions added to the removal buttons.
- [ ] Physical screen reader — `unverified`; only the AT-SPI tree was inspected, with no real screen reader.
- [x] Empty, loading, error, and success states (screenshots `p9-*`, `p10t9-*`; loading/error in earlier phases).
- [x] No clipping or overlap (a 61-character long name was read in full).
- [x] Screenshot saved for comparison when useful (`docs/screenshots/`).

## How to run

```bash
cmake --build --preset dev
ctest --preset dev --output-on-failure
```

## Performance

Measure before optimizing. Use `perf` for CPU, `heaptrack` for allocations, and the Qt Creator profiler for Qt/QML apps. Avoid micro-optimizations without a reproducible measurement.

## Full management validation (2026-11-26)

### C++ tests (TDD)

Tests were added first in `tests/tst_workspace_list_model.cpp` and
`tests/tst_activation_service.cpp`, before the implementation:

- roles `iconName`, `accentColor`, `tags`, `favorite`, `archived`, `sortOrder`;
- appearance editing with rejection of an invalid color and of an icon name containing a path;
- signals `countChanged` (only when the count changes), `errorMessageChanged`,
  `statusMessageChanged`, and `showArchivedChanged`;
- search by description and tags, ignoring whitespace, plus an empty state;
- favorite, archive/restore, duplicate, and export with a success message;
- preview with `empty`, `ready`, and `error` states, without launching applications;
- capability panel with a fake backend: `checking`, `supported`, `unavailable`,
  an error message, and the real capability list; with no backend, never `supported`.

**RED** (before the implementation): `cmake --build --preset dev` failed with
`no matching function for call to 'WorkspaceListModel::updateWorkspace(...)'` and
`'class ActivationService' has no member named 'refreshBackendStatus'`.

**GREEN** (after the implementation):

```text
100% tests passed out of 7
Total Test time (real) = 0.94 sec
```

### Syntax and formatting

- `cmake --build --preset dev` — OK, including `qmlcachegen` for `Main.qml`.
- `qmllint` — historical Phase 5 statement: `command -v qmllint` could not find the executable.
  **Fixed and verified later:** `/usr/lib/qt6/bin/qmllint` exists and was run in
  Phase 9 (Task 6) and Phase 10 (Task 9); see "Limitations" below and the evidence sections.
- `git clang-format HEAD -- '*.cpp' '*.h'` — applied only to the changed lines.

### UI in real Plasma Wayland

Native session `XDG_SESSION_TYPE=wayland`, `WAYLAND_DISPLAY=wayland-1`,
`XDG_CURRENT_DESKTOP=KDE`, KWin 6.8.3. `grim` fails with
`compositor doesn't support the screen capture protocol`; screenshots were
obtained with the `screenshot2` backend of the `kwin-mcp` MCP (see `docs/screenshots/`).

- [x] Dark theme and light theme (`BreezeLight` with an isolated `XDG_CONFIG_HOME`).
- [x] 150% scale (`QT_SCALE_FACTOR=1.5`), with no clipping or overlap.
- [x] Long text: name elided on the card, description and tags wrapped.
- [x] Empty states (no contexts and no actions), loading (backend probe),
      error (invalid color/icon in the dialog; backend failure), and success (saved edit,
      supported capabilities).
- [x] Keyboard navigation: `Tab` moves from "Search contexts" to "Archived";
      buttons with `activeFocusOnTab` and `Accessible.name` verified in the AT-SPI tree.
- [x] The capability panel showed `kwin-wayland` with the five real capabilities
      returned by the backend — no simulated success.
- [x] Preview of a context with no actions keeps "Run actions" disabled.
- [ ] Full screen reader (only AT-SPI names/states were inspected).
- [ ] Multiple monitors, mixed scaling, and multiple virtual desktops — outside the scope of this change.

## Release verification and static analysis (2026-11-26, Task 13)

Two fixes were closed in this phase, with real evidence:

- `src/qml/Main.qml`: the "Capture windows" and "Restore windows" buttons now call only
  `captureWorkspaceLayout()` / `restoreWorkspaceLayout()`; they no longer open `activationDialog`,
  so they do not hide or replace the page's accessible `activationService.layoutStatus` label.
  Normal activation still opens the results dialog.
- `src/application/automation_engine.cpp`: `saveAutomation()` now rejects a non-empty `target` on
  `delay` actions, aligning with `WorkspaceSerializer::validateAutomation()` on import.
  The `delayActionRejectsTarget()` test in `tests/tst_automation_engine.cpp` verifies the rejection and
  that `delay||100` still saves: `PASS`, with `Totals: 10 passed, 0 failed` in the binary.

`activationService.layoutStatus` persists until the next capture/restore; Task 13 removed the obsolete activation-results dialog from those buttons, but the status text itself is intentionally not cleared automatically.

Commands and results (exit 0 unless noted):

```text
cmake --preset release && cmake --build --preset release && ctest --preset release --output-on-failure
  100% tests passed out of 11   (Total Test time (real) = 3.80 sec)
cmake --build --preset dev && ctest --preset dev --output-on-failure
  100% tests passed out of 11   (5.12 sec)
clang-tidy -p /tmp/compile-db --quiet --warnings-as-errors=   (over find src -name '*.cpp')
  17 files, 149 warnings, 0 errors; compile DB filtered with -mno-direct-extern-access removed
clazy-standalone -p /tmp/compile-db                            (same 17 files)
  34 unique warnings, 0 compilation errors; -Wlogical-op noise (GCC-only flag)
```

`clang-tidy` and `clazy-standalone` analyzed only the 17 `src/*.cpp` files (the same
scope as CI), not `tests/*.cpp`: 149 warnings/0 errors in clang-tidy and 34 unique warnings/0
compilation errors in clazy-standalone. No new warnings came from the changed lines in that scope
(`src/*.cpp`); the static-warning state of `tests/*.cpp` was not measured.

```text
appstreamcli validate --no-net ...metainfo.xml     -> "Validation was successful: pedantic: 1"
desktop-file-validate ...desktop                    -> no output
msgfmt --check --check-header -o /dev/null ...pot  -> 4 header warnings
python3 JSON check (CMakePresets.json)             -> OK
git clang-format --diff HEAD                        -> "clang-format did not modify any files"
```

Limitations verified, not assumed on that date: `qmllint` and `flatpak-builder` were not
installed (`command -v` could not find the executables) — `qmllint` later became available
at `/usr/lib/qt6/bin/qmllint` and was run with 0 errors in Phase 9/Task 6 and Phase 10/Task 9;
`flatpak-builder` is still missing; the `clazy` 1.17 wrapper does not accept `-p`/`--quiet`
(`unsupported option '-p'`), so `clazy-standalone` was used; the Python `yaml` module is not
available locally (`ModuleNotFoundError`), so YAML files were not parser-validated on this machine; GitHub Actions, Flatpak build, artifact signing, and third-party license review were not run (they require an environment, a decision, or credentials). On that date roadmap phases 7-8 were open; **both were later closed** — see `docs/ROADMAP.md`
("Phase 7 — portability" and "Phase 8 — release preparation"). Publication remains blocked.

## Phase 3.1 — reliable window restore (2026-11-27)

### 14 acceptance cases

The cases below are executed by C++ tests with a fake backend and a simulated compositor, in a
deterministic way. Behavior in a real KWin session was verified separately (next section);
**it is not** claimed that each of the 14 cases was repeated with real relaunched windows.

| # | Acceptance case | Test(s) | Result |
|---:|---|---|---|
| 1 | Restore a window after the previous instance was closed | `tst_activation_service.cpp::restoreAfterOriginalWindowClosed` | PASS |
| 2 | Restore after the application was relaunched | `tst_activation_service.cpp::restoreAfterApplicationRelaunched` | PASS |
| 3 | Restore several windows of the same application | `tst_activation_service.cpp::restoreSeveralWindowsOfSameApp`; `tst_window_matcher.cpp::sameAppDistinctRolesMatchDeterministically` | PASS |
| 4 | Handle dynamic titles | `tst_activation_service.cpp::restoreWithDynamicTitleUsesStableRole`; `tst_window_matcher.cpp::titleKeyWithDifferentTitleScoresProbable` | PASS |
| 5 | Resolve deterministic matches | `tst_activation_service.cpp::matchingIsDeterministic`; `tst_window_matcher.cpp::identityTripleScoresHigh`, `uniqueNormalizedTitleScoresHigh`, `ordinalNeverPromotesToHigh`, `normalizeTitleNfkcCasefoldTrimAndCollapse` | PASS |
| 6 | Reject ambiguous matches safely | `tst_activation_service.cpp::ambiguousMatchIsRejectedWithoutMovingWindows`, `weakAndProbableMatchesDoNotMoveWindows`; `tst_window_matcher.cpp::tieAtBestLevelIsAmbiguous`, `ordinalNeverPromotesToHigh`; `tst_window_startup_tracker.cpp::allOrNothingWhenSelectorMissing` | PASS |
| 7 | Report a missing application | `tst_activation_service.cpp::missingApplicationIsReportedExplicitly`; `tst_window_matcher.cpp::missingApplicationReturnsNoneWithReason` | PASS |
| 8 | Report a missing window | `tst_activation_service.cpp::missingWindowIsReportedExplicitly`; `tst_window_protocol.cpp::missingWindowIsNeverSuccess`; `tst_window_startup_tracker.cpp::timeoutReportsMissingSelector` | PASS |
| 9 | Handle late application startup | `tst_activation_service.cpp::lateWindowStartIsTrackedWithoutBlocking`; `tst_window_startup_tracker.cpp::delayedWindowArrivesViaEvent`, `eventBeforeListSnapshotIsKept`, `removalBeforeListSnapshotIsHonoured` | PASS |
| 10 | Cancel restore while waiting | `tst_activation_service.cpp::cancelStopsSequence`, `cancelWhileWaitingClearsReasonAndProgress`; `tst_window_startup_tracker.cpp::cancelIgnoresLateCallbacks` | PASS |
| 11 | Handle a monitor that no longer exists | `tst_activation_service.cpp::missingMonitorIsReportedExplicitly`; `tst_window_protocol.cpp::unavailableMonitorIsNeverSuccess`, `outputResolutionPrefersIdentityThenIndex`, `restoreTargetsCarryOutputIdentity` | PASS |
| 12 | Import old schema 1 exports | `tst_workspace_serializer.cpp::importsSchema1LegacyLayoutMigratingSelector`; `tst_activation_service.cpp::schema1ImportRestoresViaLegacyIdentity`; `tst_workspace_serializer.cpp::exportsSchema2WithSelectorsAndRoundTrips` | PASS |
| 13 | Validate SQLite migration and rollback | `tst_activation_service.cpp::migration4AddsSelectorsAndRollsBack`; `tst_schema_migrations.cpp::migration4RollsBackOnFailure`, `migratesLegacyLayoutToV4WithoutDataLoss` | PASS |
| 14 | Preserve current behavior when the original instance exists | `tst_activation_service.cpp::originalInstanceKeepsLegacyBehaviour`; `tst_window_matcher.cpp::legacyWindowIdWinsExactly` | PASS |

Additional v2 protections verified in the same targets: `v2EnvelopeIsUsed`, `v1EnvelopeIsRejected`,
`versionMismatchIsRejected`, `pushStateEmitsWindowEventWithoutCompleting`,
`pushStateRejectsMalformedEvents`, `destroyedTrackerIgnoresWindowEvents`,
`rejectsUnknownSelectorKeysAndWrongTypes`, `rejectsFutureSchemaVersionWithActionableMessage`,
`allUnavailableMonitorsAreReported`, `reentrantRestoreDoesNotReportPreviousCancellation`.
KWin script atomicity is exercised separately by
`node tests/js/kwin-restore-atomicity.cjs` (simulated workspace/callDBus; not a CTest target).

### Real commands and results (2026-11-27)

```text
cmake --preset dev && cmake --build --preset dev && ctest --preset dev --output-on-failure
   14/14 aprovados (appstreamtest, workspace-repository, workspace-list-model,
   workspace-serializer, schema-migrations, activation-service, window-protocol,
   settings, automation-engine, plugin-registry, desktop-environment,
   window-identity, window-matcher, window-startup-tracker)
   Total Test time (real) = 2.56 sec
cmake --preset release && cmake --build --preset release && ctest --preset release --output-on-failure
   14/14 aprovados; build completo de 136 passos; Total Test time (real) = 4.46 sec
git clang-format --diff HEAD                  -> "no modified files to format"
clang-tidy -p /tmp/opencode/compile-db --quiet --warnings-as-errors=   (19 ficheiros src/*.cpp)
   154 avisos, 0 erros; compile DB filtrada para remover -mno-direct-extern-access, como no CI
   (novos: window_matcher.cpp: complexidade cognitiva 30; window_startup_tracker.cpp: 2 avisos
   performance-unnecessary-value-param — nenhum erro)
clazy-standalone -p /tmp/opencode/compile-db (19 ficheiros src/*.cpp)
   0 erros; avisos conhecidos (range-loop-detach, qgetenv, empty-qstringliteral, etc.)
   The first attempt with --quiet failed (option not supported); it was repeated without that option.
qmllint 6.12.1 (/usr/lib/qt6/bin/qmllint, not in PATH) -E src/qml/*.qml
   0 erros de sintaxe; 468 avisos (466 unqualified access de propriedades injectadas por
   QQmlContext, 1 missing-property, 1 Quick.layout-positioning) — exit 0
qmlcachegen (/usr/lib/qt6/qmlcachegen, via Qt6 QmlTools no CMake)
   cache gerada para Main.qml, Preferences.qml, LaunchEditor.qml, AutomationEditor.qml e
   Plugins.qml nos presets dev e release; build sem erros
appstreamcli validate --no-net ...metainfo.xml  -> "Validation successful: redundant: 1"
desktop-file-validate ...desktop                 -> sem saída (exit 0)
msgfmt --check --check-header -o /dev/null ...pot -> exit 0, 4 avisos de cabeçalho predefinido
python3 JSON check (CMakePresets.json)          -> OK
```

`qmllint` and `qmlcachegen` are not on `PATH`, but they exist at `/usr/lib/qt6/bin/qmllint` and
`/usr/lib/qt6/qmlcachegen`; the old statement that `qmllint` was not installed was
out of date. `qmllint -E` does not know C++-injected properties, hence the volume of
`unqualified` warnings; the definitive validation is cache compilation and real execution.
`flatpak-builder`, GitHub Actions, and artifact signing remain outside the local scope.

### Visual evidence in real Plasma Wayland

Native session `XDG_SESSION_TYPE=wayland`, `WAYLAND_DISPLAY=wayland-1`,
`XDG_CURRENT_DESKTOP=KDE`, KWin 6.8.3. The executable used was `build/dev/bin/linux-context`.
`grim` fails in this session (`compositor doesn't support the screen capture protocol`); screenshots
were obtained with the `screenshot2` backend of the `kwin-mcp` MCP, with full coverage.

| Screenshot | What it shows |
|---|---|
| `docs/screenshots/p3-dark-main.png` | Dark theme, main window with a long context name elided, the "Compositor capabilities: kwin-wayland backend ready" bar, and action/capture/restore buttons. Real backend statand, in thet simulated success. |
| `docs/screenshots/p3-light-preferences.png` | Light theme selected in Preferences and applied to the window (light background, dark text with no overlap), with `Comfortable` density and `List` presentation. After the screenshot, the theme was reset to `System`. |
| `docs/screenshots/p3-light-150-scale.png` | `QT_SCALE_FACTOR=1.5`, light theme, readable layout with no clipping. The bar says "Backend unavailable": this window was a **second simultaneous instance** captured **before** the Phase 3.2 single-instance policy. Today the second instance raises the first via `Raise()` and exits with code 0 (ADR-0007). The image is historical — it is not proof of restore or of current behavior. |

Additional verification repeated in this task: with no instance running, starting
`build/dev/bin/linux-context` registered `org.linuxcontext.Agent` on the session bus (confirmed
by `org.freedesktop.DBus.ListNames`) and the v2 script installed at
`$XDG_DATA_HOME/kwin/scripts/linux-context/contents/code/main.js` contains
`const PROTOCOL = "org.linuxcontext.kwin.v2"` / `const VERSION = 2`. The process was terminated at the end.

### Unverified limitations

- [x] Real restore with the application closed and relaunched **in the compositor** — see section
      "Real close→reopen→restore integration" below (cycle C: success with evidence in
      `docs/screenshots/p32c-08-restore-success.png`).
- [x] Resolution with two screens in a **real virtual KWin** — see the section below and `docs/evidence/`.
- [ ] Two **physical** monitors, mixed scaling, screen change/disconnect, and multiple
      virtual desktops: not exercised. `outputSerial` is empty on the virtual screens and only has
      unit-test coverage; `outputName` has real coverage in virtual KWin.
- [ ] GTK, XWayland, transient, and maximized/minimized/fullscreen windows in a real session.
- [ ] Full screen reader (only AT-SPI names/states inspected).
- [x] Single instance with `org.linuxcontext.App.Raise()`: the second instance raises the first and exits with code 0, with no "Backend unavailable" (Phase 3.2; see the final section and ADR-0007).
- [ ] Active window change by `Raise()` on Wayland: KWin may refuse focus transfer; what is guaranteed is the signal + `show`/`raise`.
- [ ] Signed artifacts, Flatpak, GitHub Actions, and formal third-party license review.

## Real close→reopen→restore integration (2026-11-27, Phase 3.2)

Reproducible procedure: `docs/INTEGRATION_PROCEDURE.md`. **Live** Plasma Wayland session,
KWin 6.8.3, 1920x1080 screen. The `build/dev/bin/linux-context` binary was already up to date:
`cmake --build --preset dev` returned `ninja: no work to do` (no rebuild).
App data isolated in `/tmp/opencode/lc-integration-{data,config}`; pre-existing user windows (Chromium `{8129af29-d1b2-48e5-9a3f-15621d79a7be}` and OpenCode
`{a9e42604-82a8-40d8-929b-e35863f54991}`, both `0,0 1920x1034`) **were not closed,
moved, or resized** — verified before and after. `grim` still has no capture
protocol; the images came from the `screenshot2` backend of `kwin-mcp`.

Real compositor events were observed with
`dbus-monitor --session` (filter `interface=org.linuxcontext.Agent1; member=PushState`):
the `windowAdded`/`windowRemoved` events contain the window `id`, `desktopFileName`, `title`, `pid`, and geometry.
The filtered logs are in `docs/screenshots/p32-cycleA-windowevents.log` and
`docs/screenshots/p32-cycleC-windowevents.log`. The script was found to emit **three**
events per window (previous KWin script instances/connections); the protocol does `upsert`
by ID, so the effect is idempotent.

| Cycle | Setup | Observed result | Evidence |
|---|---|---|---|
| A | Context created via the UI with two `.desktop` entries; Konsole `{195acdf4…}` and Dolphin `{b4eb7a5c…}` moved to `(80,80 740x560)` and `(1000,420 760x520)`; layout of 5 windows captured; only PIDs 36715/36716 closed | Apps relaunched with new IDs `{605a32cd…}`/`{0661644b…}`; Konsole kept its title, Dolphin changed from `linux-context-starter — Dolphin` to `Pasta Pessoal — Dolphin`. Status (literal UI output): `Falha ao repor janelas: tempo esgotado (20000 ms): janelas em falta: org.kde.dolphin (linux-context-starter — dolphin)`. No windows moved. | `p32a-01…` to `p32a-04…`, log A |
| B | Context imported with `workingDirectory` on Dolphin | Dolphin ignored the working directory (uses `PWD=/home/puma`) and opened `Pasta Pessoal`; same explicit failure as cycle A. | `p32b-05-import-dialog.png` |
| C | Context imported with argument `/tmp/opencode/linux-context-starter` on Dolphin; stable titles | **Real success**: new IDs `{8597db2a…}` (Konsole, PID 38252) and `{c4f5f77b…}` (Dolphin, PID 38254); `windowAdded` observed on D-Bus; status (literal UI output): `Disposição reposta: 5 janela(s) [backend: supported]`; final geometry exactly `(80,80 740x560)` and `(1000,420 760x520)`. The captured/final geometry and the fact that pre-existing windows were unchanged were revalidated in a cycle replay on 2026-11-27 16:03–16:07 UTC. | `p32c-06…`, `p32c-07…`, `p32c-08…`, log C, `p32c-final-geometry.log` (replay with `window_geometry` baseline/final and timestamps) |
| D | Context imported with `org.kde.nao-existe.desktop` (no layout) | Observed literal UI output: `Aplicação em falta: Aplicação não encontrada: org.kde.nao-existe.desktop` and `Falha ao repor janelas: não existe disposição guardada.` | `p32d-09-missing-application.png` |
| E | Two Konsole windows of the same app with identical title, at `(120,120 600x400)` and `(800,200 600x400)` | After close and relaunch, new geometry `(660,317 600x400)` / `(700,339 600x400)` — **not restored**. Status (literal UI output): `Falha ao repor janelas: tempo esgotado (20000 ms) … (Correspondência ambígua: org.kde.konsole …)`. All-or-nothing behavior confirmed in the compositor. | `p32e-10-ambiguous-same-app.png` |

Phase 3.2 acceptance cases exercised in a real session: **windows closed and relaunched (C)**,
**dynamic title (A/B/C)**, **missing application (D)**, **multiple windows of the same
application (E)**, and **pre-existing windows during capture/restore (all cycles)**.
Not exercised in a live session with a physical monitor: **late startup** (the applications appeared in < 1 s; the
case is still covered by `tst_window_startup_tracker.cpp`), multiple screens/virtual desktops,
GTK/XWayland, and full screen reader.

Main commands executed: `session_connect(enable_accessibility=true)`, `launch_app`,
`window_geometry`, `window_set_geometry`, `find_ui_elements`/`accessibility_tree`,
`invoke_ui_action`, `mouse_click`, `screenshot`, `dbus-monitor --session`,
`kill -TERM <procedure PID>`, `session_stop`. Not all terminal output from the original run was saved to a file — for example the full IDs in free text and the
`/proc/<pid>/environ` used to explain Dolphin's `workingDirectory`. The screenshots and
filtered D-Bus logs are in `docs/screenshots/`; the auditable replay with timestamps and
`window_geometry` baseline/final (as well as the `environ` of the relaunched processes) is in
`docs/screenshots/p32c-final-geometry.log`. Final cleanup: only the PIDs launched by the
procedure were terminated; a later `window_geometry` showed only the two original pre-existing windows.

Operational limitations observed (not assumed): Qt Quick dialogs report offset AT-SPI rects
(use the screenshot coordinates to click "Close"); a file dialog can stay open behind the main window and block clicks; `keyboard_type` turned a leading `/` into `-` and `keyboard_type_unicode` was needed; the screenshot includes all normal windows, including the user's, although restore assigns them their existing geometry (no change observed); after the app's `SIGTERM` the KWin script remains loaded (`isScriptLoaded` = true), so the next launches reuse the instance.

## Multi-monitor validation in virtual KWin (2026-11-27, Phase 3.2 Task 5)

Evidence grades, to avoid mixing them up: **unit-tested** (fake backend/simulated compositor),
**JS simulation** (`tests/js/kwin-restore-atomicity.cjs`), **real virtual KWin** (real compositor and
script, virtual screens), and **physical monitor** (user's live session, 1 screen). Only the
last two exercise real window code; only the last one has physical monitors.

The installed `kwin-mcp` MCP does not accept `output_count` in `session_start`: the call is accepted but
silently ignored (`wayland_info` showed 1 `wl_output`, 1920x1080 screenshot). To get
two real screens, `kwin_wayland --virtual --output-count 2 --width 1280 --height 800` was started
in an isolated `dbus-run-session` and connected with `session_connect`. Observed results:

- `wayland-info -i wl_output`: `Virtual-0` at (0,0) and `Virtual-1` at (1280,0), both 1280x800,
  scale 1; `screenshot`: 2560x800 workspace, full coverage.
- Temporary observation KWin script (`console.log` only, unloaded at the end): `workspace.screens`
  with `count=2`, `name=Virtual-0|Virtual-1`, `serial=` (empty), geometries above.
- Application launched with `XDG_CURRENT_DESKTOP=KDE`/`XDG_SESSION_TYPE=wayland`: `org.linuxcontext.Agent`
  registered, `isScriptLoaded` = true, "kwin-wayland backend ready" UI — real KWin, virtual
  screens (`p32-two-outputs-backend-ready.png`).
- With the real v2 script and only the **command source** replaced by a Python client
  (`p32-two-outputs-mock-agent.py`), `list` returned two windows with correct `screen`/`outputName`;
  `move` with `outputName="Virtual-DOES-NOT-EXIST"` returned `unavailable` with
  `unavailableMonitors=["Virtual-DOES-NOT-EXIST"]` and without moving windows; `move` with
  `outputName="Virtual-0"` with coordinates `x=1400,y=100` (inside Virtual-1) returned `ok`,
  and real `window_geometry` confirmed the window at `(120,100 640x420)` on screen 0 — the name,
  not the coordinates, decided the screen. Auditable replay with timestamps, screen geometry,
  full `window_geometry` output, and post-reorder result in
  `docs/evidence/p32-two-outputs-final-geometry.log`.

**Spatial** reordering was exercised in the isolated session with
`kscreen-doctor output.Virtual-0.position.1280,0 output.Virtual-1.position.0,0`:
`wayland-info` confirmed `Virtual-0` at (1280,0) and `Virtual-1` at (0,0), and a new
`move` by name still respected `outputName="Virtual-0"`. The numeric index
(`screen`) did not change, so that part of reordering remains unverified.
Not verified: two physical monitors, non-empty `outputSerial`, mixed scaling,
change in numeric screen order, disconnect/reconnect, and a full app restore cycle with a multi-screen layout. The `session_stop` command was called and the isolated KWin removed at the end.

## Phase 3.2 final QA (Task 6, 2026-11-27)

Commands executed on this branch (`phase32-real-validation`, HEAD `25ee669`), with real output —
nothing below is extrapolated from a previous run. The four evidence grades used in the
report are `unit-tested`, `simulated backend`, `actual compositor verification`, and
`unverified`, defined in `docs/decisions/ADR-0007-instance-and-hardening.md`.

### Build and tests (`unit-tested` graph)

```text
cmake --preset dev && cmake --build --preset dev && ctest --preset dev --output-on-failure
  exit 0; 15/15 alvos aprovados; Total Test time (real) = 2.92 sec
  (later real runs: 3.76 sec; verification for this fix wave: 2.94 sec — always 15/15)
  1/15 appstreamtest, 2/15 workspace-repository, 3/15 workspace-list-model,
  4/15 workspace-serializer, 5/15 schema-migrations, 6/15 activation-service,
  7/15 window-protocol, 8/15 settings, 9/15 automation-engine, 10/15 plugin-registry,
  11/15 desktop-environment, 12/15 window-identity, 13/15 window-matcher,
  14/15 window-startup-tracker, 15/15 instance-controller
cmake --preset release && cmake --build --preset release && ctest --preset release --output-on-failure
  exit 0; 15/15 alvos aprovados; Total Test time (real) = 4.79 sec
  (verification for this fix wave: 2.59 sec — 15/15)
  build completo: [142/142] Linking CXX executable bin/tst_window_startup_tracker
```

Phase 3.2 tests include: local tie with unique global assignment, dense and
symmetric graphs with fast failure, `Raise()` and name conflict, unload by the loaded path,
64 KiB limit, peer UID (including `NextCommand`), `0600` on SQLite/KConfig, the
single-instance service and the `Exact`/`High` tie-break with one contested window. Additional real-session coverage is in the sections above and in the
Task 6 do SDD.

### Static analysis and validators

```text
git clang-format --diff HEAD        -> exit 0; "no modified files to format"
git diff --check                    -> exit 0
clang-tidy -p /tmp/opencode/p32qa/compile-db --quiet --warnings-as-errors=  (20 ficheiros src/*.cpp)
  exit 0; 174 diagnósticos "warning:", 0 erros
  compile DB filtrada como no CI: removido -mno-direct-extern-access (96 entradas)
clazy-standalone -p /tmp/opencode/p32qa/compile-db  (20 ficheiros src/*.cpp)
  exit 0; 0 erros; 249 linhas de aviso (39 únicos), incluindo ruído conhecido
  -Wunknown-warning-option (-Wlogical-op é flag GCC) e range-loop-detach preexistente
/usr/lib/qt6/bin/qmllint -E src/qml/*.qml
  exit 0; 0 erros de sintaxe; 469 avisos (467 unqualified, 1 missing-property,
  1 Quick.layout-positioning). qmllint is not in PATH; the real path is /usr/lib/qt6/bin/qmllint
appstreamcli validate --no-net org.linuxcontext.LinuxContext.metainfo.xml
  exit 0; "✔ Validation successful: redundant: 1"
desktop-file-validate org.linuxcontext.LinuxContext.desktop
  exit 0; sem saída
msgfmt --check --check-header -o /dev/null po/linux-context.pot
  exit 0; 4 avisos de cabeçalho predefinido
python3 JSON check (CMakePresets.json) -> OK
clang-format --dry-run -Werror em todo o src  -> 74 violações preexistentes em 8 ficheiros
  (configured LLVM/Attach style vs old Allman code). I did not reformat: the changed lines
  estão limpas segundo git clang-format --diff HEAD.
```

`clang-tidy`/`clazy-standalone` analyzed only the 20 `src/*.cpp` files (the CI scope),
not `tests/*.cpp`. The counts above are from LLVM tools version 23.1.5 installed on this
machine; different versions may produce different numbers.

### Visual verification (real screenshots already saved)

Current session: `XDG_SESSION_TYPE=wayland`, `WAYLAND_DISPLAY=wayland-1`,
`XDG_CURRENT_DESKTOP=KDE`; `kscreen-doctor -o` reports a single physical screen `eDP-1`,
1920x1080, `Scale: 1`. Reinspeccionei as screenshots existing em `docs/screenshots/` e
`docs/evidence/`; **no** new screenshots were created in this task.

| Screenshot | Observed verification |
|---|---|
| `docs/screenshots/p3-dark-main.png` | Dark theme: main window showing "Backend kwin-wayland pronto" (literal UI), long name elided, with no overlap; full-screen screenshot at 100%. |
| `docs/screenshots/p3-light-preferences.png` | `Light` theme applied in Preferences (light background, readable dark text), `Comfortable` density and `List` view; with no clipping. |
| `docs/screenshots/p3-light-150-scale.png` | `QT_SCALE_FACTOR=1.5`: readable text and buttons with no clipping. This is a historical image of a second instance before the `Raise()` policy; it does not represent current behavior. |
| `docs/screenshots/p32c-08-restore-success.png` | Real cycle with the "Activation finished" box visible; the success label is partially hidden in this screenshot. The full text confirmation and final geometry are in `docs/screenshots/p32c-final-geometry.log`. |
| `docs/screenshots/p32a-04-restore-failed-dynamic-title.png` | Safe, explicit failure due to a dynamic title, with no windows moved. |
| `docs/screenshots/p32e-10-ambiguous-same-app.png` | Safe failure due to ambiguity with two windows of the same application. |
| `docs/evidence/p32-two-outputs-backend-ready.png` and `p32-two-outputs-after-move-by-name.png` | **Virtual** KWin with two screens (2560x800 workspace): backend ready and two real windows, one per screen, after movement by `output.name`. |

Scale available on the physical screen: 100% (observed in screenshots and `kscreen-doctor`); 150% was
exercised via `QT_SCALE_FACTOR=1.5`. 125% and 200% were **not** exercised. Light and
dark themes were verified in the real screenshots; full screen reader and keyboard navigation
were verified only in part (AT-SPI names/states), as in earlier sections.

### Real evidence and Phase 3.2 limitations

- `actual compositor verification`: close→reopen→restore cycle in a live session with windows
  launched only by the procedure (`docs/INTEGRATION_PROCEDURE.md`, logs and screenshots in
  `docs/screenshots/`); `Raise()` reached the QML handler via `busctl`, and `dbus-monitor` captured
  `unloadScript(<full path>)` on clean shutdown, without affecting other scripts (Task 2 and 4 reports).
- `actual compositor verification` with a simulated command source: virtual KWin with two screens,
  v2 script and real windows; the Python client only replaces the command source
  (`docs/evidence/p32-two-outputs-final-geometry.log`). Physical monitors were not used.
- `unverified`: real foreign UID in a D-Bus call (without `CAP_SETUID`), active window after
  `Raise()` (KWin focus policy), two physical monitors, mixed scaling, numeric screen order,
  disconnect/reconnect, GTK/XWayland/transient windows, and Flatpak/CI execution.
- The disposition of each security finding, including those that remain accepted or not
  verified, is in `docs/SECURITY_AUDIT.md` (section "Final disposition of residual risks").

## Phase 4 — profiles, rules, and editor (final QA, 2026-11-27)

Commands executed on this branch (`phase4-layout-editor`, HEAD `b024551` before the documentation),
with real output. No line below is extrapolated from previous runs. Os quatro graus de
evidence grades remain `unit-tested`, `simulated backend`, `actual compositor verification`, and
`unverified`, defined in ADR-0007 and applied without change of meaning in ADR-0008 and in
`docs/capability-matrix.md`.

### Configure, build, and tests (`unit-tested` graph)

```text
cmake --preset dev && cmake --build --preset dev -j 4 && ctest --preset dev --output-on-failure
  exit 0; -- Configuring done (1.0s); -- Generating done (0.2s)
  build dev: ninja: no work to do. (o "[151/151] Linking CXX executable bin/linux-context"
    appears in the release build, not in dev; see release.log in /tmp/opencode/phase4qa/)
  100% tests passed out of 16; Total Test time (real) =   3.88 sec
    1/16 appstreamtest, 2/16 workspace-repository, 3/16 workspace-list-model,
    4/16 workspace-serializer, 5/16 schema-migrations, 6/16 activation-service,
    7/16 window-protocol, 8/16 layout-compatibility, 9/16 settings,
    10/16 automation-engine, 11/16 plugin-registry, 12/16 desktop-environment,
    13/16 window-identity, 14/16 window-matcher, 15/16 window-startup-tracker,
    16/16 instance-controller
cmake --preset release && cmake --build --preset release -j 4 && ctest --preset release --output-on-failure
  exit 0; -- Configuring done (3.6s); -- Generating done (0.1s)
  100% tests passed out of 16; Total Test time (real) =   6.30 sec
```

The `layout-compatibility` target (15 cases) and the editor/profile/schema 3 cases are included in the
16 targets. Phase 4 coverage includes: migration 5 with rollback, schema 3 with import of
schemas 1/2 and rejection of future versions, user rules in the matcher (including the
`userRuleId` label without trust promotion), `listDisplays`/`desktopCount`, compatibility reasons,
capture that preserves profiles, fail-closed auto-selection, manual retry per profile, and
draft validation/save with isolation between workspaces.

### Formatting, static analysis, and validators

```text
git clang-format --diff HEAD            -> exit 0; "no modified files to format"
git diff --check                        -> exit 0
clang-tidy -p /tmp/opencode/phase4qa/compile-db --quiet --warnings-as-errors=
  (21 ficheiros src/*.cpp; compile DB filtrada como no CI: -mno-direct-extern-access removido)
  exit 0; 204 avisos, 0 erros; maioria de estilo pré-existente (trailing comma,
  complexidade cognitiva, conversões implícitas em loops, parâmetros por valor)
clazy-standalone -p /tmp/opencode/phase4qa/compile-db (mesmos 21 ficheiros)
  exit 0; 0 errors; 304 lines with "warning:" in total, of which 118 are noise from
  -Wunknown-warning-option (-Wlogical-op é flag GCC) e 186 avisos clazy pré-existentes
  (the old count of 118 was only the noise, not the total)
/usr/lib/qt6/bin/qmllint -E src/qml/*.qml
  exit 0; 0 erros de sintaxe; 587 avisos (585 unqualified, 1 missing-property em
  Main.qml:52, 1 Quick.layout-positioning em Main.qml:230); 115 dos avisos
  unqualified warnings are from LayoutEditor.qml, all from C++-injected context properties
appstreamcli validate --no-net org.linuxcontext.LinuxContext.metainfo.xml
  exit 0; "✔ Validation successful: redundant: 1"
desktop-file-validate org.linuxcontext.LinuxContext.desktop -> exit 0; sem saída
msgfmt --check --check-header -o /dev/null po/linux-context.pot
  exit 0; 4 avisos de cabeçalho predefinido
node --check src/infrastructure/kwin/script/contents/code/main.js -> exit 0
python3 JSON check (CMakePresets.json) -> OK
```

`clang-tidy` e `clazy-standalone` analyzed the 21 `src/*.cpp` files (CI scope), not the
tests. `qmllint` and `qmlcachegen` are not on `PATH`; the real paths are
`/usr/lib/qt6/bin/qmllint` e `/usr/lib/qt6/qmlcachegen` (the latter ran in the dev/release builds
e gerou a cache de `LayoutEditor.qml`). `flatpak-builder` is not installed on this machine e o
the Python `yaml` module is not available (`ModuleNotFoundError`), so YAML files were not
were validados por parser. GitHub Actions, build Flatpak, signature de artefactos, fuzzing e
third-party license review were not run locally.

### Visual evidence (screenshots already saved; no new screenshots in this task)

Real session: `XDG_SESSION_TYPE=wayland`, `WAYLAND_DISPLAY=wayland-1`,
`XDG_CURRENT_DESKTOP=KDE`, KWin 6.8.3, physical screen `eDP-1` 1920x1080. **In this Task 6 the application was not
opened and no new visual verification was performed**: the images below were
reinspected and are screenshots taken in earlier phases. Field reading and navigation
in Task 5 were done via the AT-SPI tree (`pyatspi`), with `ydotool` only for pointer movement;
synthetic keyboard input did not reach the app and `wtype` is not supported by the compositor.

| Screenshot | What it shows (and what it does not show) |
|---|---|
| `docs/screenshots/task5-editor-empty-dark.png` | Editor opened in a context with no profiles/rules; empty states and `Cancel`/`Validate`/`Save` buttons. |
| `docs/screenshots/task5-editor-error-dark.png` | Invalid profile name (`x;rm -rf /tmp`) rejected by C++ validation with "Invalid profile name."; nothing saved. |
| `docs/screenshots/task5-editor-success-dark.png` | One profile and **one user rule** (zero window rules) loaded from SQLite, with "Draft valid. Nothing was saved." after `Validate`. It does **not** show "Layout saved." (literal UI) — no screenshot of that message exists. |
| `docs/screenshots/task5-editor-light.png` | `Light` theme on the editor page; fields with the dark KDE style palette (pre-existing limitation). Theme reset to `System` after the screenshot. |
| `docs/screenshots/p3-dark-main.png`, `p3-light-preferences.png`, `p3-light-150-scale.png` | Main/Preferences UI in light/dark themes and `QT_SCALE_FACTOR=1.5` scale. `p3-light-150-scale.png` is historical (a second instance before the `Raise()` policy). |
| `docs/screenshots/p32c-08-restore-success.png`, `p32a-04-restore-failed-dynamic-title.png`, `p32e-10-ambiguous-same-app.png` | Real Phase 3.2 cycle: success with stable title and explicit failures with dynamic title/ambiguity; **legacy** restore, not Phase 4 profile restore. |
| `docs/evidence/p32-two-outputs-backend-ready.png`, `p32-two-outputs-after-move-by-name.png` | **Virtual** KWin with two screens: backend ready and movement by `output.name` with real windows; these are not physical monitors. |

As screenshots `task5-*` were obtidas with `spectacle -b -n -o docs/screenshots/<nome>.png` (exit 0);
`grim` fails in this session with `compositor doesn't support the screen capture protocol`. The real Wayland run
proves the editor interface, **not** profile restore, the
`listDisplays` inventory in the compositor, nor the "Layout saved." (literal UI) message (observed and confirmed in
SQLite in Task 5, but not captured).

### Phase 4 evidence grades and remaining work

- `unit-tested`: 16/16 em dev e release; profiles, rules, compatibilidade, `listDisplays`, scheme 3
  and migration 5.
- `simulated backend`: `tests/js/kwin-restore-atomicity.cjs` e backend falso nos tests C++; without
  compositor.
- `actual compositor verification`: only an interface do editor em Wayland real (screenshots
  `task5-*`) e, das fases anteriores, o cycle legado e o KWin virtual de two screens.
- `unverified`: `listDisplays` in real KWin, profile restore in the compositor, two physical
  monitors, mixed scaling, GTK/XWayland/transient windows with profiles, real desktop switching, the
  new buttons (restore/removal and `userRuleId` field) revalidated via AT-SPI in real Wayland, and the
  "Layout saved." state in a screenshot.

> Update (2026-11-29, Task 7, section at the end of this file): `listDisplays`, profile restore,
> the **Restore this profile** button, and the "Layout saved." state gained
> evidence in real KWin with one physical screen. The remaining items in this list stay as
> described for Phase 4; two physical monitors remain `unverified`.

Functional limitations recorded at Phase 4 close (ADR-0008): removal buttons and profile restore
were wired in C++/QML with `unit-tested` coverage, without AT-SPI revalidation in
real Wayland; `saveLayoutDraft` was not transactional and could leave a partial write; a recapture
replaces the current profile's rules and reports that in `layoutStatus`; in the `Light` theme the fields
kept the dark KDE style palette. Outcome in Phase 9: `saveLayoutDraft` became atomic
(Task 1), profile restore and `listDisplays` gained real KWin evidence on one screen (Task 7), and
the `Light` symptom did not reproduce in this session (Task 6). The removal buttons and the
`userRuleId` field still lack AT-SPI revalidation. See the Phase 9 sections and ADR-0012.

## Phase 5 — automation completion (final QA, 2026-11-28)

Commands executed on this branch (`phase5-automation`, HEAD `5afdaf8`; initial Phase 5 QA in
`ee21b49`, final correction round, times and counts below in `5afdaf8`; Phase 5 code in
`64da716..bbdb209`), with real output — nothing below is extrapolated from previous runs. The four evidence grades keep the meaning
defined in ADR-0007 and applied without change in ADR-0008 and ADR-0009.

### Configure, build, and tests (`unit-tested` graph)

```text
cmake --preset dev && cmake --build --preset dev -j 4 && ctest --preset dev --output-on-failure
  exit 0; -- Configuring done; -- Generating done
  100% tests passed out of 17; Total Test time (real) =   6.90 sec
    1/17 appstreamtest,  2/17 workspace-repository, 3/17 workspace-list-model,
    4/17 workspace-serializer, 5/17 schema-migrations, 6/17 activation-service,
    7/17 window-protocol, 8/17 layout-compatibility, 9/17 settings,
   10/17 automation-engine, 11/17 plugin-registry, 12/17 desktop-environment,
   13/17 window-identity, 14/17 window-matcher, 15/17 window-startup-tracker,
   16/17 instance-controller, 17/17 automation-triggers
cmake --preset release && cmake --build --preset release -j 4 && ctest --preset release --output-on-failure
  exit 0; 100% tests passed out of 17; Total Test time (real) =   6.54 sec
```

Direct counts from the binaries in `build/dev/bin` (`Totals:` output): `tst_automation_engine`
**32 passed, 0 failed**, `tst_automation_triggers` **12 passed, 0 failed**,
`tst_workspace_serializer` **30 passed, 0 failed**, and `tst_schema_migrations` **20 passed, 0 failed**.
The full outputs of the four counts were saved in
`docs/evidence/p5-final-binary-totals.log`.
New coverage includes valid/unknown/malformed substitution, revalidation after substitution,
the four condition operators and reserved `lc.*`, v0/v1 permissions, confirmation, repeat of
`Completed` with a new UUID, cooldown/reentrancy, draft refusal, consent revocation,
editor validation and isolation, migration 6 with rollback, schema 4 with import of 1–4 and
rejection of orphan references, and file/timer watchers with revoked consent.

### Formatting, static analysis, and validators

```text
git clang-format --diff HEAD            -> exit 0; "no modified files to format"
git diff --check                        -> exit 0
clang-tidy -p /tmp/opencode/phase5qa/compile-db --quiet --warnings-as-errors=
  (22 ficheiros src/*.cpp; compile DB filtrada como no CI: -mno-direct-extern-access removido)
  exit 0; 260 linhas "warning:", 0 erros (101 mensagens únicas, maioria estilo/complexidade
  pré-existente: trailing comma, parâmetros por valor, complexidade cognitiva)
clazy-standalone -p /tmp/opencode/phase5qa/compile-db (mesmos 22 ficheiros src/*.cpp)
  exit 0; 373 lines with "warning:", 0 errors (14 unique messages; 130 lines are noise
  -Wunknown-warning-option / -Wlogical-op de flag GCC)
/usr/lib/qt6/bin/qmllint -E src/qml/*.qml
  exit 0; 0 linhas "Error:"; 736 avisos (734 `unqualified` de context properties injectadas
  por C++, 1 `missing-property`, 1 `Quick.layout-positioning`); a contagem de 22 linhas com
  the word "error" is only code such as `clearError`/`errorMessage`, not diagnostics
  (`qmllint` is not in PATH; the real path is /usr/lib/qt6/bin/qmllint)
appstreamcli validate --no-net org.linuxcontext.LinuxContext.metainfo.xml
  exit 0; "✔ Validation successful: redundant: 1"
desktop-file-validate org.linuxcontext.LinuxContext.desktop -> exit 0; sem saída
msgfmt --check --check-header -o /dev/null po/linux-context.pot
  exit 0; 4 avisos de cabeçalho predefinido
node --check src/infrastructure/kwin/script/contents/code/main.js -> exit 0
python3 JSON check (CMakePresets.json) -> OK

# Checking the cause of exit code 1 with the original compile DB:
clang-tidy -p build/dev --quiet --warnings-as-errors= src/main.cpp
  exit 1; único "error:" é "unknown argument: '-mno-direct-extern-access'
  [clang-diagnostic-error]" (GCC-only flag). With the filtered DB, this file
  e os restantes 21 terminam sem erros.
```

### Evidence visual (screenshots da Task 4; none screenshot new in this task)

Task 4 session: `XDG_SESSION_TYPE=wayland`, `WAYLAND_DISPLAY=wayland-1`,
`XDG_CURRENT_DESKTOP=KDE`, KWin 6.8.3, acessibilidade ligada, with `XDG_DATA_HOME`/`XDG_CONFIG_HOME`
isolated. **In this Task 5 the application was not opened and no new visual verification was performed**;
the four images below are copies of the real screenshots taken in Task 4 and now stored in
`docs/screenshots/` so they do not depend on temporary directories.

| Screenshot (origem em `/tmp/kwin-mcp-screenshots-*`) | What it shows |
|---|---|
| `docs/screenshots/p5-automation-editor-fixwave.png` (`ipfun3m2/screenshot_20261128_134317.png`) | **Automations** page with sections for variables, conditions, trigger/consent, granted and per-action permissions, empty states, and buttons disabled until there is an action. |
| `docs/screenshots/p5-automation-condition-ids.png` (`ipfun3m2/screenshot_20261128_134741.png`) | `alvo` variable, two conditions with full UUIDs, and the condition IDs field in the action, loaded from SQLite. |
| `docs/screenshots/p5-automation-trigger-selection.png` (`ipfun3m2/screenshot_20261128_135535.png`) | Trigger selection (literal UI values: `Manual`, `Início de sessão`, `Ficheiro criado`, `Temporizador`) with a variable and condition loaded. |
| `docs/screenshots/p5-automation-saved-run-history.png` (`b8v4v372/screenshot_20261128_130334.png`) | "Automation saved." (literal UI: `Automatização guardada.`), consent review, an item in the list, and history with one `Completed` run and a **Repeat** button. |

Task 4 also verified in real Wayland (via AT-SPI, with `ydotool` only for the pointer)
the Light/Dark toggle on the editor page and the full flow: create context, open
automations, add variable/action, save, run draft and saved automation, and load the
history; "Repeat" created a new run (`13:06:10.634Z`) from a saved completed run.
A trigger change followed by consent in the same save revoked consent
(warning message and checkbox reset); a second save recorded
`consentRevisionAtGrant`. No error remained in the application log in these flows. Screenshots additional
from Task 4: `/tmp/kwin-mcp-screenshots-b8v4v372/screenshot_20261128_125155_000_700ms.png` (editor,
light theme/empty states) and `.../screenshot_20261128_131054.png` (dark theme). These temporary paths
are not versioned copies; the four images copied to `docs/screenshots/` are the
stable reference.

### Phase 5 evidence grades and remaining work

- `unit-tested`: 17/17 targets in dev and release; engine, triggers, migration 6, schema 4, permissions,
  consent by revision and repeat.
- `simulated backend`: fake launcher/repository in the C++ engine and dispatcher tests, with
  temporary SQLite databases, real folders, and `QTimer`.
- `actual compositor verification`: only the automation editor interface and the
  save/repeat flow in real Plasma Wayland (screenshots above, taken in Task 4). No automatic trigger
  was fired in the compositor in this phase.
- `unverified`: automatic firing of `SessionStart`/`FileAppeared`/`Timer` in Plasma Wayland,
  repeat after engine restart, two physical monitors, mixed scale, GTK/XWayland/transient windows,
  executed plugins. None of this is advertised as validated support.

Limitations documented in ADR-0009 and the final disposition in `docs/SECURITY_AUDIT.md`:
orphan condition IDs in legacy records are refused on re-save (no cleanup migration), the consent
warning is imprecise for a new automation, `consentValid()` does a SQLite read on the UI thread,
`repeat()` does not work for runs from earlier engine sessions and refuses drafts
by security decision, `setDesktop` still has no backend, and `clang-tidy` with the original compile DB
fails only because of the GCC-only `-mno-direct-extern-access` flag (0 code errors).

> Update (2026-11-29, Phase 9): the text above records the Phase 5 state. The limitation about
> `repeat()` after restart was superseded by migration 7, which persists the run source and re-reads the
> current automation and consent from the DB; drafts and legacy history without a source
> remain not repeatable. See the Phase 9 section in this file and ADR-0012. The remaining historical items
> remain as a record of that phase.

## Phase 6 — extensibility completion (final QA, 2026-11-28)

Commands executed in this worktree (`phase6-extensibility`, HEAD `c5dda0a` plus the QA fixes below),
with real output — nothing is extrapolated from previous runs. The QA round fixed two carry-forwards:
the `unregisterAll()` comment (clears sequences, keeps `QAction`; used only in tests) and the CLI
mismatch (the 256 KiB limit became the shared `PluginManifest::maxManifestBytes` constant, applied
before `readAll()`, with a new test).

### Configure, build, and tests (`unit-tested` graph)

```text
cmake --preset dev && cmake --build --preset dev -j 4 && ctest --preset dev --output-on-failure
  exit 0; 100% tests passed out of 19; Total Test time (real) =   7.06 sec
   1/19 appstreamtest,  2/19 workspace-repository, 3/19 workspace-list-model,
   4/19 workspace-serializer, 5/19 schema-migrations, 6/19 activation-service,
   7/19 window-protocol, 8/19 layout-compatibility, 9/19 settings,
  10/19 automation-engine, 11/19 plugin-registry, 12/19 desktop-environment,
  13/19 window-identity, 14/19 window-matcher, 15/19 window-startup-tracker,
  16/19 instance-controller, 17/19 automation-triggers,
  18/19 global-shortcuts (10 casos), 19/19 plugin-tool
cmake --preset release && cmake --build --preset release -j 4 && ctest --preset release --output-on-failure
  exit 0; build completo [176/176]; 100% tests passed out of 19; Total Test time (real) =   6.76 sec
```

Adding `validateRejectsOversizedManifest` increases the `plugin-tool` cases to 6; the number
of CTest targets remains 19. `global-shortcuts` covers register/read/remove, internal conflict and
seam conflict, idempotency, empty read-back, persistence after destroying the manager, D-Bus dispatch via
`getComponent`/`invokeShortcut`, and removal via `sync()`. The conflict, idempotency,
validation, and removal cases now use an in-memory register/read seam (`storedShortcut`,
`autoloadShortcut` e `removeStoredShortcuts` are virtuais protegidos) e correm same without daemon;
the two cases that require the real service (`dbusDispatchRequestsActivation` and
`restoredShortcutPersistsWithoutConflict`) detect `org.kde.kglobalaccel` in
`ListNames` and end with `QSKIP` when the service does not exist. The target has 10 slots: without a daemon,
8 pass and 2 are skipped (`dbus-run-session -- build/dev/bin/tst_global_shortcuts`:
`Totals: 10 passed, 0 failed, 2 skipped` — the `10 passed` includes `initTestCase` and
`cleanupTestCase`); with a daemon, `Totals: 12 passed, 0 failed, 0 skipped` (10 slots + the two
harness entries).

### Formatting, static analysis, and validators

```text
clang-format --dry-run --Werror src/application/global_shortcut_manager.h src/domain/plugin_manifest.h \
  src/infrastructure/plugin_registry.cpp tests/tst_plugin_tool.cpp tools/plugin_tool.cpp   -> exit 0
git clang-format --diff HEAD   -> exit 0; "clang-format did not modify any files"
git diff --check               -> exit 0
compile DB filtrada (/tmp/opencode/phase6qa/compile-db/compile_commands.json, 119 entradas):
  removido -mno-direct-extern-access (flag exclusiva do GCC), como no CI
clang-tidy -p <db> --quiet --warnings-as-errors= src/*.cpp
  exit 0; 4 linhas "warning:" (todas de src/main.cpp), 0 erros
clang-tidy -p <db> --quiet --warnings-as-errors= tools/plugin_tool.cpp tests/tst_plugin_tool.cpp
  exit 0; 19 linhas "warning:", 0 erros
clazy-standalone -p <db> src/*.cpp                    -> exit 0; 4 "warning:", 0 erros
clazy-standalone -p <db> tools/plugin_tool.cpp tests/tst_plugin_tool.cpp
  exit 0; 7 "warning:", 0 erros
per-file verification (so it does not depend on multi-file tool behavior):
  instance_controller.cpp 1 warning, automation_trigger_dispatcher.cpp 13,
  layout_compatibility.cpp 3, window_startup_tracker.cpp 2 — todos exit 0, 0 erros;
  automation_engine.cpp 34 warnings, 0 errors in an isolated run.
/usr/lib/qt6/bin/qmllint -E src/qml/Main.qml src/qml/Preferences.qml src/qml/LaunchEditor.qml \
  src/qml/AutomationEditor.qml src/qml/Plugins.qml
  exit 0; 0 erros; 645 avisos (principalmente `unqualified access` de context properties
  injected by C++ and `i18n`); qmllint is not in PATH, the real path is /usr/lib/qt6/bin/qmllint
appstreamcli validate --no-net org.linuxcontext.LinuxContext.metainfo.xml
  exit 0; "✔ Validation successful: redundant: 1"
desktop-file-validate org.linuxcontext.LinuxContext.desktop   -> exit 0, sem saída
msgfmt --check --check-header -o /dev/null po/linux-context.pot
  exit 0; 4 avisos de cabeçalho predefinido
node --check src/infrastructure/kwin/script/contents/code/main.js -> exit 0
build/dev/bin/plugin_tool --validate examples/plugins/automation.json
  exit 0; "plugin_tool: manifesto válido: ... (org.linuxcontext.exemplo.automacao)"
build/dev/bin/plugin_tool --validate examples/plugins/read-only.json
  exit 0; "plugin_tool: manifesto válido: ... (org.linuxcontext.exemplo.leitura)"
```

`clang-tidy` e `clazy-standalone` with a compile DB **original** continuam a falhar only por
`unknown argument: '-mno-direct-extern-access'` (flag do GCC); with a DB filtrada terminam without erros
of code. The counts above are from LLVM tools version 23.1.5 installed on this machine. **Observed
methodological limitation:** a run with several files at once reported only the warnings from the
first file, and the `src/*.cpp` glob only catches `src/main.cpp` (sources are in subdirectories).
Isolated per-file runs were therefore made; the exhaustive total was **not** completed because
each translation unit takes tens of seconds on this 4-core machine, and it is not presented as a
complete measurement. The real exit codes, warnings, and errors are in
`/tmp/opencode/phase6qa/` (local logs, not versioned artifacts); an excerpt of the outputs from
ctest, validadores e CLI was cometido em `docs/evidence/phase6-final-qa.log`.

### Evidence visual (screenshots das Tasks 1 e 2; none screenshot new)

Real session: `XDG_SESSION_TYPE=wayland`, `WAYLAND_DISPLAY=wayland-1`, `XDG_CURRENT_DESKTOP=KDE`,
KWin 6.8.3. Only a **startup smoke test** was run with isolated XDG directories
(`timeout -s TERM 8s env XDG_DATA_HOME=/tmp/opencode/phase6qa/smoke-data
XDG_CONFIG_HOME=/tmp/opencode/phase6qa/smoke-config build/dev/bin/linux-context`): output vazia em
stdout/stderr, terminado por timeout ao fim de 8 s (exit 124), without erros de runtime. **Was not
performed a new visual verification or UI interaction**: the screenshots below are from Task 2,
reused as evidence (index in `docs/screenshots/README.md`).

| Screenshot | What it shows (and what it does not show) |
|---|---|
| `docs/screenshots/task2-context-menu.png` | "Quick actions" menu (literal UI: `Acções rápidas`) opened by the button: seven items in the expected order, icons, and a long name elided on the card. |
| `docs/screenshots/task2-context-menu-right-click.png` | The same menu opened by right-clicking the card. |
| `docs/screenshots/task2-activate-confirmation.png` | "Activate" from the menu opened the "Confirm actions" dialog (literal UI: `Confirmar acções`); card shows ★ after favorite. |
| `docs/screenshots/task2-remove-confirmation.png` | «Remover» pelo menu abriu o diálogo de confirmation with o name do contexto; removal not confirmed. |

Task 1 could not capture the Preferences page with global shortcuts: `grim` fails in this
session (`compositor doesn't support the screen capture protocol`). The `task2-*` screenshots came from the
`kwin-mcp` `screenshot2` backend, with isolated `XDG_DATA_HOME`/`XDG_CONFIG_HOME`. There are **no**
screenshots of dark theme, 150% scale, or arrow/Enter navigation inside the menu; accessible names,
`activeFocusOnTab`, and the `Tab` order up to the next button were observed in the AT-SPI tree, but
some of those observations have no committed artifact (details in the Task 2 report in the SDD).

### Phase 6 evidence grades (meaning unchanged)

- `unit-tested`: 19/19 targets in dev and release; manager (persistence, seam conflict, D-Bus dispatch),
  CLI (invalid/valid/template/oversized), migrations, engine, and the rest of the core.
- `simulated backend`: override of virtual `isGlobalShortcutAvailable` in the conflict test; no
  real key stealing between processes.
- `actual compositor verification`: only the menu and confirmations in real Plasma Wayland
  (`task2-*.png`); `Tab` order was observed in the AT-SPI tree, with no committed artifact.
- `smoke / no runtime errors`: startup with isolated XDG under `timeout -s TERM 8s` (empty output,
  exit 124) — not a visual check and not proof of compositor behavior.
- `unit-tested` with a live daemon: shortcut persistence and D-Bus dispatch use the session
  `kglobalacceld`, without Plasma Wayland. Without the `org.kde.kglobalaccel` service, the two real
  cases are `QSKIP` and the other eight cases run with the in-memory registration seam (including
  conflict, idempotency, and validation).
- `unverified`: real conflict with another application, change in kcm while the app is running (in
  Phase 11 the app started mirroring KGlobalAccel D-Bus signals — see the Phase 11 section; observation
  inside the GUI process remains `unverified`), dark theme/150% scale and arrow/Enter in the menu,
  executed plugins, Phase 7 (other compositors), and all previous limitations already recorded in the
  Phase 3–5 sections.

Limitations and disposition in `docs/decisions/ADR-0010-extensibility.md`, `docs/SECURITY_AUDIT.md`
(§5.2 and the Phase 6 table), `docs/capability-matrix.md`, and the final Task 4 report.

## Phase 7 — investigatory portability completion (final QA, 2026-11-28)

Commands executed in this worktree (`phase7-portability`, HEAD `2876ab4` before the documentation),
with real output — nothing below is extrapolated from earlier phases. The fully
redirected copies are in `docs/evidence/phase7-final-qa.log`. The four evidence grades keep
the meaning defined in ADR-0007; **a fake IPC server is `unit-tested`, not evidence of
a compositor**. Full decision in `docs/decisions/ADR-0011-portability.md`.

### Configure, build, and tests (`unit-tested` graph)

```text
cmake --preset dev && cmake --build --preset dev -j 4 && ctest --preset dev --output-on-failure
  exit 0; -- Configuring done (0.9s); -- Generating done (0.2s)
  configure warning: OPTIONAL package Qt6QmlCompilerPlusPrivateTools (>= 6.12.1) not found
  dev build: "ninja: no work to do." (directory already built; no rebuild in this run)
  100% tests passed out of 21; Total Test time (real) =  15.34 sec
    1/21 appstreamtest,  2/21 workspace-repository, 3/21 workspace-list-model,
    4/21 workspace-serializer, 5/21 schema-migrations, 6/21 activation-service,
    7/21 window-protocol, 8/21 layout-compatibility, 9/21 settings,
   10/21 automation-engine, 11/21 plugin-registry, 12/21 desktop-environment,
   13/21 window-identity, 14/21 window-matcher, 15/21 window-startup-tracker,
   16/21 instance-controller, 17/21 automation-triggers,
   18/21 global-shortcuts, 19/21 plugin-tool,
   20/21 sway-backend (3.93 sec), 21/21 hyprland-backend (4.29 sec)
cmake --preset release && cmake --build --preset release -j 4 && ctest --preset release --output-on-failure
  exit 0; -- Configuring done (0.9s); -- Generating done (0.2s)
  build release: "ninja: no work to do." (ctest executado sem recompilação)
  100% tests passed out of 21; Total Test time (real) =  15.15 sec
    sway-backend 4.13 sec; hyprland-backend 4.29 sec
```

The two new targets use `QLocalServer`/`QLocalSocket` with the documented framing: `sway-backend`
covers version/capabilities, tree, outputs/workspaces, invalid JSON, out-of-range version,
unsafe ID, timeout, oversized payload, and `Unsupported` on capture/restore; `hyprland-backend`
covers version, `clients`, `monitors`, invalid workspaces, payload limit, connection failure, and
`Unsupported`. `desktop-environment` includes `gnomeBackendIsExplicitlyUnsupported` (id, empty version,
empty capabilities, and five API entries with synchronous `Unsupported`) and
`unprovenCompositorsHaveNoCapabilities`. None of these tests uses a real compositor.

### Formatting, static analysis, and validators

```text
git clang-format --diff HEAD   -> exit 0; "no modified files to format"
git diff --check               -> exit 0
compile DB filtrada (/tmp/opencode/p7qa/compile-db/compile_commands.json):
  127 entradas; -mno-direct-extern-access removido em 127 (flag exclusiva do GCC, como no CI)
clang-tidy -p <db> --quiet --warnings-as-errors= $(find src -name '*.cpp' | sort)
  (26 ficheiros src/**/*.cpp)   -> exit 0; 282 linhas "warning:"; 0 erros
clazy-standalone -p <db> $(find src -name '*.cpp' | sort)
  (mesmos 26 ficheiros)         -> exit 0; 426 linhas "warning:"; 0 erros
/usr/lib/qt6/bin/qmllint -E src/qml/*.qml
  exit 0; 0 linhas "Error:"; 774 linhas "Warning:" (principalmente `unqualified access` de
  C++-injected context properties); qmllint is not in PATH
appstreamcli validate --no-net org.linuxcontext.LinuxContext.metainfo.xml
  exit 0; "✔ Validation successful: redundant: 1"
desktop-file-validate org.linuxcontext.LinuxContext.desktop -> exit 0, sem saída
msgfmt --check --check-header -o /dev/null po/linux-context.pot
  exit 0; 4 avisos de cabeçalho predefinido
node --check src/infrastructure/kwin/script/contents/code/main.js -> exit 0
```

Ferramentas LLVM/Clang 23.1.5, CMake 4.5.1, Qt 6.12.1. `clang-tidy`/`clazy-standalone`
analyzed the 26 `src/**/*.cpp` files with the filtered `dev` preset compile DB; warnings are
mostly pre-existing style/complexity warnings and none are errors. With the **original** compile DB
clang rejects `-mno-direct-extern-access` (tool limitation, not code). Task 3 did not
run `clang-tidy` or a release build; both were done in this Task 4. QML did not change in this
fase, but `qmllint -E` was executed na mesma ronda.

### Confirmed IPC sources and evidence limitation

Consulted in this session (2026-11-28): <https://i3wm.org/docs/ipc.html> (HTTP 200) and, in the
official `hyprwm/Hyprland` repository, `hyprctl/src/main.cpp` and `docs/hyprctl.1.rst`. The sources
confirm `i3-ipc` framing, `GET_TREE`/`GET_OUTPUTS`/`GET_WORKSPACES`/`GET_VERSION`, the
`hyprctl` `AF_UNIX` socket, the `j/` prefix, and the Lua `dispatch` syntax. This is protocol
documentation, **not** compositor execution.

- `unit-tested`: contracts and validation of the three adapters against a fake IPC server (21/21
  targets); empty matrix for non-Plasma.
- `simulated backend`: no new simulator — the only simulators are the ones that already existed; the
  local IPC server in the tests belongs to `unit-tested`.
- `actual compositor verification`: only Plasma Wayland in earlier phases; **no**
  screenshots or execution of Sway, Hyprland, or GNOME in this phase.
- `unverified`: real Sway, Hyprland, and GNOME sessions; the absence of D-Bus in GNOME was
  verified by code and synchronous-callback test, **without** a bus spy.

No application was opened and no new screenshot was taken in this task: the adapters have no UI and no
production wiring. Carry-forwards are recorded in ADR-0011 and `docs/SECURITY_AUDIT.md` (section for
Phase 7): `boundedInt()` truncation and all-or-nothing ID rejection in Sway,
`resourceName == resourceClass` and fail-closed workspace parsing in Hyprland, GNOME without a D-Bus spy,
no real session, and static/release QA done in Task 4.

## Phase 8 — release process completion (final QA, 2026-11-28)

Commands executed in this worktree (`phase8-release`), with real output — nothing below is
extrapolated from earlier phases. Ambiente: CachyOS/Arch, GCC 16.2.1, LLVM/Clang 23.1.5,
CMake 4.5.1, Qt 6.12.1, KF6 6.32.0, Plasma Wayland with KWin 6.8.3. The complete logs from these
runs were saved in `/tmp/opencode/phase8qa/` (local files, not versioned artifacts);
a versioned transcript of the outputs is in `docs/evidence/phase8-final-qa.log`.
The behavior to follow at publication time is in `docs/RELEASE_PROCESS.md`. In this task there was
no C++/QML code change, only documentation — no application was opened and no
screenshot new.

### Configure, build, and tests (`unit-tested` graph)

```text
cmake --preset dev && cmake --build --preset dev -j 4 && ctest --preset dev --output-on-failure
  exit 0; 100% tests passed out of 21; Total Test time (real) =  16.87 sec
   1/21 appstreamtest,  2/21 workspace-repository, 3/21 workspace-list-model,
   4/21 workspace-serializer, 5/21 schema-migrations, 6/21 activation-service,
   7/21 window-protocol, 8/21 layout-compatibility, 9/21 settings,
  10/21 automation-engine, 11/21 plugin-registry, 12/21 desktop-environment,
  13/21 window-identity, 14/21 window-matcher, 15/21 window-startup-tracker,
  16/21 instance-controller, 17/21 automation-triggers, 18/21 global-shortcuts,
  19/21 plugin-tool, 20/21 sway-backend (4.82 sec), 21/21 hyprland-backend (4.32 sec)
cmake --preset release && cmake --build --preset release -j 4 && ctest --preset release --output-on-failure
  exit 0; 100% tests passed out of 21; Total Test time (real) =  18.91 sec
    (sway-backend 5.00 sec; hyprland-backend 4.42 sec)
```

The v1→v6 upgrade and rollback slots from Task 1 remain in the `schema-migrations` target; the number
of CTest targets did not change (21). No automated QML suite exists: the UI was
verified in real Wayland in earlier phases.

### Formatting, static analysis, and validators

```text
clang-format --dry-run --Werror tests/tst_schema_migrations.cpp -> exit 0
git clang-format --diff HEAD  -> exit 0; "no modified files to format"
git diff --check              -> exit 0
compile DB filtrada (/tmp/opencode/phase8qa/compile-db/compile_commands.json):
   126 entradas; -mno-direct-extern-access removido em 126 (flag exclusiva do GCC, como no CI)
clang-tidy -p <db> --quiet --warnings-as-errors= $(find src -name '*.cpp' | sort)
   (26 ficheiros src/**/*.cpp)   -> exit 0; 283 linhas "warning:"; 0 erros
   (run in 4 parallel groups, per file; 4 files interrupted by a signal were
   repetidos isoladamente — todos terminaram exit 0)
clazy-standalone -p <db> $(find src -name '*.cpp' | sort)
   (mesmos 26 ficheiros)         -> exit 0; 418 linhas "warning:"; 0 erros
/usr/lib/qt6/bin/qmllint -E src/qml/*.qml
   exit 0; 0 linhas "Error:"; 774 linhas "Warning:" (principalmente `unqualified access` de
   C++-injected context properties); qmllint is not in PATH
appstreamcli validate --no-net org.linuxcontext.LinuxContext.metainfo.xml
   exit 0; "✔ Validation successful: redundant: 1"
desktop-file-validate org.linuxcontext.LinuxContext.desktop -> exit 0, sem saída
msgfmt --check --check-header -o /dev/null po/linux-context.pot
   exit 0; 4 avisos de cabeçalho predefinido
node --check src/infrastructure/kwin/script/contents/code/main.js -> exit 0
python3 JSON check (CMakePresets.json) -> OK
build/dev/bin/plugin_tool --validate examples/plugins/automation.json
   exit 0; "plugin_tool: manifesto válido: ... (org.linuxcontext.exemplo.automacao)"
build/dev/bin/plugin_tool --validate examples/plugins/read-only.json
   exit 0; "plugin_tool: manifesto válido: ... (org.linuxcontext.exemplo.leitura)"
LC_ALL=C pacman --version -> "Pacman v7.1.0 - libalpm v16.0.1" (transcrita no relatório Task 2)
kwin_wayland --version    -> "kwin 6.8.3" (kwin_x11 is not available on this machine)
```

Com a compile DB **original**, o clang rejeita only `-mno-direct-extern-access`
(tool limitation, not code). The `clazy` 1.17 wrapper does not accept `-p`/`--quiet`,
so `clazy-standalone` was used. To avoid repeating the Phase 6 methodological limitation (a
run with several files at once can report only the first file's warnings), the
`clang-tidy` was run **per file**, in four parallel groups, covering the 26 sources.
The two lines containing the word `error:` in the aggregated log are code (`QJsonParseError::NoError`),
not diagnostics. No code error was reported by either tool.

### What was not run

`git tag -s`/artifact signing (no key/identity decided and no artifacts
published), `sha256sum` of published artifacts (they do not exist), Flatpak build
(`flatpak-builder` missing; manifest is a skeleton), GitHub Actions (only runs on GitHub),
local YAML validation (Python `yaml` module missing), other distributions and compositors
(not available on this machine), formal legal review of licenses and redistribution of
dependencies. The identity/reverse-DNS/domain remains **blocked**; see
`docs/RELEASE_PROCESS.md` and `docs/RELEASE_CHECKLIST.md`. No fake IPC server result
is presented as compositor proof.

## Phase 9 — release candidate (persistence, permissions, repeat, and triggers)

The first four Phase 9 tasks were C++ code changes with tests, run in this
worktree up to `2aa223e` (Tasks 5–8 followed in later commits). The four evidence grades keep the meaning from ADR-0007. No new screenshot was taken in these tasks: there is no UI change. Full commands and output are recorded in `docs/evidence/phase8-final-qa.log` and the final QA section of this file.

### Task 1 — atomic layout draft

`WorkspaceRepository::saveLayoutDraft()` now saves all draft profiles/rules in a
single SQLite transaction (`transaction()`/`commit()`/`rollback()`), with the call's `workspaceId`
always authoritative and rollback on any failure, including `commit()`. The model resolves IDs
before the call (new UUID for an invalid ID or one belonging to another workspace). **Profiles/rules missing from the
draft are not deleted** — removal is explicit and already existed in the UI (`removeProfile`/
`removeUserRule`).

RED/GREEN proof: `tst_workspace_repository.cpp::saveLayoutDraftRollsBackWholeDraftOnFailure()`
creates, in another connection, a `BEFORE INSERT ON match_rules ... RAISE(ABORT, 'inject')` trigger, sends
two profiles and two rules, and verifies that reading returns only the seeded records; without the
method, the build failed. `tst_workspace_list_model.cpp::saveLayoutDraftKeepsOtherWorkspaceRecords()`
verifies that a draft submitted with IDs from another workspace does not delete or change that workspace's records.
Full suite: `cmake --build --preset dev && ctest --preset dev
--output-on-failure` → **21/21** (18.04 s). Grade: `unit-tested`.

### Task 2 — private directory and files

`ensurePrivateDirectory()` applies `0700` **only** to the application's data folder, rejects a symlink
in that folder, and returns an error when `setPermissions` fails. `Database::open()` pre-creates
`-wal`/`-shm` with `0600` before opening in WAL mode and keeps reapplying `0600` at the end of migrations;
`Settings` applies `0600` after `sync()`. The process umask is **not** changed.

Evidence: `tst_schema_migrations.cpp::symlinkedDataDirectoryIsRejected()` failed before the
implementation; `databaseFilesAreOwnerOnly()` now deliberately dirties the folder's permissive mode
before `initialize()` and checks for `0700` (without that the assertion was trivial — a local experiment
with the call removed produced `FAIL!`). Real trace with `strace -f -e trace=chmod,fchmod,fchmodat,openat`:
`chmod("<app folder>", 0700)` and `chmod(<db>, 0600)`/sidecars `0600`, with no `chmod` on `/tmp` or
parents. Full suite **21/21** (19.09 s). Documented limitation: sidecars that SQLite
recreates **after** the last reapplication fall back to the current umask; decision A2 in ADR-0012.
Grade: `unit-tested` + system trace, not compositor evidence.

### Task 3 — repeat after restart and session semantics

Migration 7 adds `source_workspace_id` and `source_automation_id` to `automation_history`
(`TEXT NOT NULL DEFAULT ''`), preserving existing rows. `saveRun()` persists the source;
`repeat(runId)` requires `Completed`, a recorded source, an existing and `enabled` automation,
**current** consent, and valid permissions/actions — fail-closed and a new UUID.

`repeatWorksAfterEngineRestart()` saves a manual automation, runs it, destroys the engine,
reopens the DB, builds a new engine, and repeats successfully. `legacyHistoryWithoutSourceIsNotRepeatable()`
inserts an old row directly and checks for an error containing the word `origem` (literal UI/error text) and `repeatable: false`.
`repeatReevaluatesPermissionsAndConsent()` now requires the current entity's consent:
revoke → refuse; consent again → repeat successfully. **The original run's boolean is
ignored** (builder-check decision). `SessionStart` registers automations at **Linux Context
application startup** (`main.cpp` calls `registerTriggers(true)`), never at system login;
the editor calls `registerTriggers(false)` on save, without relaunching sessions.

**Saved data vs. drafts:** a saved automation in the DB is the source of truth for
`repeat()`, including current consent; a draft is an edit proposal, with empty source
and no record to re-read, so its runs are not repeatable. The same applies
to legacy history with no source. After restart, `runHistory()` still reports those runs as
`repeatable: false`. Full suite **21/21** (17.36 s). Grade: `unit-tested`.

### Task 4 — trigger lifecycle

`registerFileAppeared()` canonicalizes the parent folder and reapplies `safeTriggerPath()` to the path and
folder before `addPath()`; an `addPath()` failure is warned via `qCWarning`. `onDirectoryChanged()`
revalidates the path and canonicalization before firing: a swap of the folder to a symlink outside the
allowed roots blocks execution and marks the record as `trigger path invalid`. Repeated events
are deduplicated (`m_seenPaths`) and `registerTimer()` replaces old timers with the same id.

RED proof: `fileTriggerRejectsParentSymlinkSwap()` recorded 1 execution where there should be 0; after the
change, 0 executions, no launch, and invalid status. `timerRebuildReplacesOldTimers()`
uses a 700 ms window and at most two executions; intervals saved in the DB remain within
valid limits (60,000–86,400,000 ms) and real `QTimer`s are sped up in the test. Three consecutive
runs of the target: 1.87 s / 1.82 s / 1.81 s, all green; full suite **21/21** (17.30 s).
Revoked consent still blocks firings (`consentRevocationBlocksAutomaticTriggers`).
Grade: `unit-tested`; **no** automatic trigger was fired in the compositor in this task.

### Evidence grades for Tasks 1–4

- `unit-tested`: 21/21 in dev for each task; transaction, permissions/symlink, migration 7, repeat
  with current consent, hardened triggers, and consent measurement (next section).
- `simulated backend`: real repositories/folders and timers in temporary SQLite, without a compositor;
  no result is promoted to compositor verification.
- `actual compositor verification`: only what Task 7 recorded in real Plasma Wayland, on one
  physical screen (section at the end of this file).
- `unverified`: automatic trigger firing in the compositor, two physical monitors, mixed scale, and cases
  `Weak`/`Probable`/ambiguidade em real session.

## Phase 9 — release candidate (consent measurement)

### Cost of synchronous consent reads

The test `AutomationTriggersTest::synchronousConsentChecksStayCheap()` in
`tests/tst_automation_triggers.cpp` measures, with `QElapsedTimer`, the synchronous work that the
dispatcher does on the UI thread when validating consent for an automatic trigger.
The method `AutomationTriggerDispatcher::allowedNow()` is private and was **not** exposed for the
test: instead, the two public operations it performs are measured — 50 calls to
`AutomationEngine::consentValid()` and 50 `WorkspaceRepository::automations()` reads from
SQLite, with one consented automation saved in a temporary database.

Real measurement (command run: `ctest --preset dev -R automation-triggers -V`; Qt 6.12.1,
temporary SQLite):

```text
QDEBUG : AutomationTriggersTest::synchronousConsentChecksStayCheap() consent lookup: 11 ms total, 0.115323 ms/leitura ( 50 consentValid + 50 automations)
Totals: 15 passed, 0 failed
```

Isolated slot repetitions: 10–13 ms total, or 0.10–0.13 ms per read — stable and
well below 1 ms per call. The test limit is only a guard against pathological regression
(`< 100 ms` total), not a performance target.

**Decision:** keep synchronous reads. The measured cost (~0.11 ms/read) does not justify
making consent validation asynchronous; the synchronous read preserves immediate consent
revocation. There was no production behavior change.

### Phase 9, Task 6 — editor palette and QML verification (2026-11-29)

Change: `src/qml/Main.qml` now declares `palette` explicitly in the
`ApplicationWindow`, with `window`/`base`/`text`/`windowText`/`button`/`buttonText` bound to
`settingsModel.backgroundColor`/`textColor`, `highlight`/`highlightedText` bound to
`highlightColor`/`highlightedTextColor` and `disabled.text`/`disabled.windowText` bound to
`disabledTextColor`. `LayoutEditor.qml` was not changed: this is a single global binding, not a
per-field repetition.

Verification status, stated plainly: with the `b93867e` binary **in this session**, the
historical symptom ("dark fields in the `Light` theme") **did not reproduce** — the fields already
looked light and readable before the change. The QML declaration is therefore only a
**declarative protection** for the window palette. The official Qt 6.12 documentation
(`Window::palette`, `Item::palette`, `Palette`, `ColorGroup`) describes as an *expectation*
that explicit window palette properties propagate to child controls and
replace system defaults, including after a runtime theme change;
the **actual observation** on this machine was different (see "Honest limitation" below).
No field-background change attributable to this binding was observed. The
screenshots below show readable fields in both themes, but they **cannot be attributed to
this change** as the cause of that readability.

Commands executed in this worktree (HEAD `b93867e` before the change):

```text
cmake --build --preset dev              -> exit 0; cache QML regenerada (Main.qml e LayoutEditor.qml)
ctest --preset dev --output-on-failure  -> exit 0; 100% tests passed out of 21; Total Test time (real) = 17.23 sec
/usr/lib/qt6/bin/qmllint src/qml/*.qml  -> exit 0; 0 erros; 784 avisos (781 unqualified,
                                           1 missing-property, 1 Quick.attached-property-type,
                                           1 Quick.layout-positioning)
/usr/lib/qt6/bin/qmllint -E src/qml/*.qml -> exit 0; 0 erros; as mesmas 784 linhas de aviso
Comparação executada depois: o mesmo qmllint sobre `git archive b93867e src/qml`
                                          -> exit 0; 774 avisos (771 unqualified e os mesmos
                                             3 non-unqualified warnings). Difference: +10 warnings
                                             unqualified, one for each new binding to
                                             settingsModel; nenhum erro novo.
git diff --check                         -> exit 0
```

**Visual evidence in real Plasma Wayland.** Live session: `XDG_SESSION_TYPE=wayland`,
`WAYLAND_DISPLAY=wayland-1`, `XDG_CURRENT_DESKTOP=KDE`, KWin 6.8.3, physical screen 1920x1080,
100% scale. `grim` still lacks the capture protocol; images were obtained with the
`kwin-mcp` MCP `screenshot2` backend (`session_connect(enable_accessibility=true)` →
`launch_app` → `screenshot`), always with `XDG_DATA_HOME`/`XDG_CONFIG_HOME` isolated in
`/tmp/opencode/task6-*`. Only the window launched by the procedure was used; the
pre-existing windows (OpenCode and Chromium) were not closed, moved, or resized. The session
was ended with `session_stop`.

Schemes used: the historical screenshots `light-main.png` and `p3-light-preferences.png`
used `BreezeLight` in the isolated `kdeglobals`, as described in
`docs/screenshots/README.md`. The six `p9-*` screenshots from this task all used
`ColorScheme=BreezeDark` in the isolated `kdeglobals`; the application theme was `Light` in
`p9-light-editor-before.png`, `p9-light-editor-empty-after.png`, and
`p9-light-editor-after.png`, `Dark` desde o startup em `p9-dark-editor-after.png`, e
changed at runtime from `Light` to `Dark` in `p9-dark-editor-before.png` and
`p9-dark-editor-runtime-switch-after.png`.

| Screenshot | What it shows |
|---|---|
| `docs/screenshots/p9-light-editor-before.png` | Code before the change, application `Light` theme with `kdeglobals` isolated in `BreezeDark` (not `BreezeLight`, the scheme of the historical screenshots): editor with one profile, light fields and readable dark text. The historical symptom ("dark fields in the Light theme", `task5-editor-light.png`) **did not reproduce** in this session. |
| `docs/screenshots/p9-dark-editor-before.png` | Code before the change, runtime switch from `Light` to `Dark` with the editor open: dark page background and light fields; readable text, but field palette inconsistent with the theme. |
| `docs/screenshots/p9-light-editor-empty-after.png` | After the change: empty state with no profiles or rules, messages and `Adicionar perfil`/`Adicionar regra`/`Cancelar`/`Validar`/`Guardar` buttons visible (literal UI labels). |
| `docs/screenshots/p9-light-editor-after.png` | After the change, application `Light` theme with `kdeglobals` in `BreezeDark`: one profile with a long name (75 characters) fully read in the field, with no overlap or clipping; `SpinBox` with `0`/`100` readable; accessible names preserved in the AT-SPI tree. |
| `docs/screenshots/p9-dark-editor-after.png` | After the change, application `Dark` theme from startup with `kdeglobals` in `BreezeDark`: dark page, light fields with dark text — sufficient contrast in all fields and buttons. |
| `docs/screenshots/p9-dark-editor-runtime-switch-after.png` | Depois da change, change `Light`→`Dark` em execution with o editor open: remains readable; o style `org.kde.desktop` keeps o background dos fields light in this session. |

Keyboard navigation observed in the AT-SPI tree after `keyboard_type` in the `Nome do
perfil` field (literal UI): **1** `keyboard_key(Tab)` → `Nome da saída do perfil` (literal UI); **2 more** `Tab` →
`Largura da saída` (literal UI, accessible name appeared on a `spin button` and the inner `text`);
**8 more** `Tab` → `Cancelar` button (literal UI); **1 more** `Tab` → `Validar` button (literal UI). The accessible names
for those fields and buttons were present in the tree. The full list of controls was not traversed,
controlos, was not medido o indicador visual de focus em cada passo e was not used leitor
Long content, empty state, light/dark themes, and runtime theme change
were exercised; scale 150 %, two physical monitors and alternative translations were not
revalidated in this task.

**Honest limitation:** on this machine the `org.kde.desktop` style draws the background of
`TextField`/`SpinBox` with its own QStyle palette and ignored both
`QApplication::setPalette()` (already present in `main.cpp`) and the QML bindings tested at
window, page, and control level. Therefore **no visual change attributable to this change was
observed**: before and after, the fields remained readable, and the
historical dark-background symptom in the `Light` theme could not be reproduced with the current
binary. The explicit binding remains as a declarative protection for the window palette (it covers
controls that honor `Window::palette`); it does not claim that field backgrounds changed.

### Phase 9, Task 7 — restore and profiles in real KWin (2026-11-29)

Reproduction of the `docs/INTEGRATION_PROCEDURE.md` cycle with a **live** Plasma Wayland session
(`XDG_SESSION_TYPE=wayland`, `WAYLAND_DISPLAY=wayland-1`, `XDG_CURRENT_DESKTOP=KDE`, KWin 6.8.3,
a physical screen `eDP-1` 1920x1080, scale 100 %). HEAD `6f6a558`; **no code changes**
in this task — `cmake --build --preset dev` returned `ninja: no work to do.`. The
pre-existing windows (OpenCode `{6bcd11b0-…}` and Chromium `{32729185-…}`, both `0,0 1920x1034`) were
recorded before launching anything and were **not** closed, moved, or resized;
the final `window_geometry` showed only those two windows, with the same IDs/captions/geometry.

Commands/IDs: `session_connect(enable_accessibility=true, keep_screenshots=true)` →
`window_geometry({})` → `launch_app(build/dev/bin/linux-context, XDG_DATA_HOME=/tmp/opencode/task7/data,
XDG_CONFIG_HOME=/tmp/opencode/task7/config)` (PID 21090) → import via the **Import** button of
`task7-context.json` (schema 2, two `application` entries: `org.kde.konsole.desktop` with
`workingDirectory=/tmp/opencode/task7/starter`, `org.kde.dolphin.desktop` with esse path como
argumento) → preview with `Executável: konsole` and `Executável: dolphin` (literal UI) → `launch_app`
of Konsole (PID 21512) and Dolphin (PID 21409) → `window_set_geometry` → **Capture windows** (literal UI action) →
`dbus-monitor --session` → `kill -TERM 21512 21409` → **Activate context** + **Run actions** (literal UI actions) →
`window_geometry` + AT-SPI + `screenshot` → cleanup (`kill -TERM` on the launched/relaunched PIDs,
`session_stop`, end of monitor).

| Grade | Observed result | Evidence |
|---|---|---|
| `actual compositor verification` — **real, 1 physical screen** | Backend `kwin-wayland pronto` (literal UI); screenshot `Disposição guardada: 5 janela(s) [backend: supported] Perfil guardado: eDP-1.` (literal UI); after closing only the procedure PIDs, restore with **new IDs** Konsole `{6111fa0a-…}` (PID 21697) and Dolphin `{ec28fc1f-…}` (PID 21700), exact geometry `(80,80 740x560)` and `(1000,420 760x520)`, label `Disposição reposta: 5 janela(s) [backend: supported]` (literal UI), and a real `windowAdded` on D-Bus with new PIDs/IDs | `docs/evidence/p7-real-kwin-dbus.log`, `docs/evidence/p7-real-kwin-geometry.log`, `docs/screenshots/p7-01…p7-04` |
| `actual compositor verification` — **`listDisplays` in real KWin** | Command `listDisplays` (id `ad0edb0a-7504-4ac9-a775-166d4f507898`) returned `status:ok`, `displays:[{name:"eDP-1", serialNumber:"", width:1920, height:1080, scale:1, desktopCount:1}]`; the profile saved in the isolated SQLite has id `5f0d1615-d40c-4f2f-9955-23b7b9afd40a`, `output_key=eDP-1`, `serial=""`, `1920x1080`, `scale_percent=100`, 5 rules | `docs/evidence/p7-real-kwin-dbus.log`, `docs/evidence/p7-real-kwin-geometry.log`, `p7-01-capture-success-real.png` |
| `actual compositor verification` — **restauro por profile em KWin real, 1 screen** | (a) **Restore windows** button (literal UI): de `(300,300 600x400)`/`(720,300 600x400)` for `(80,80 740x560)`/`(1000,420 760x520)`; (b) **Restore this profile** button in the editor (literal UI) (`restoreWorkspaceLayoutForProfile`, profile por ID): de `(400,250 600x400)`/`(800,250 600x400)` for a mesma geometry; both with `Disposição reposta: 5 janela(s) [backend: supported]` | `docs/evidence/p7-real-kwin-geometry.log`, `p7-04-profile-restore-status-real.png`, `p7-05-profile-editor-real.png` |
| `unit-tested` (unchanged) | `Weak`/`Probable`/ambiguity still do not move windows (`tst_activation_service.cpp`, `tst_window_matcher.cpp`, `tst_window_startup_tracker.cpp`); none of these cases was exercised in real KWin in this task and **none was promoted** | "Phase 3.1" section above; `ctest --preset dev` 21/21 in earlier phases |
| `virtual` | **No new virtual artifact in this task.** The two-screen virtual KWin from Phase 3.2 Task 5 keeps its existing `virtual` label and is not claimed here. This `kwin-mcp` `session_start` does not expose `output_count`, so no two-screen virtual session was created | `docs/evidence/p32-two-output-kwin-virtual.md` (history) |
| `unverified` | Two **physical** monitors, mixed scale, non-empty `outputSerial`, numeric reorder/disconnect of screens, profile restore with a multi-screen layout, `Weak`/`Probable`/ambiguity in a real session, GTK/XWayland/transient windows with profiles, and a full screen reader | — |

Operational note: launching Konsole/Dolphin with `launch_app` put those windows in front of the application; a
click on the application's coordinates went to Dolphin until `focus_window` on the
`org.linuxcontext.LinuxContext` window. The KWin script again emitted **three** `windowAdded` events per window
(duplicate connections from previous instances), with `upsert` by ID — idempotent. The import
requires `type:"application"` (not `"desktop"`) and unique entry IDs; a first import with
wrong values produced `Acção desconhecida: desktop` and `UNIQUE constraint failed:
launch_entries.id`, without touching the real database (isolated data). Both cases are now
recorded in `docs/INTEGRATION_PROCEDURE.md`.

## Phase 10 — real inventory with two outputs in virtual KWin (Task 5, 2026-11-29)

**Label: `virtual`** (real compositor/script, virtual screens). Not
compositor verification` and does not prove two physical monitors. Reproducible procedure in
`docs/INTEGRATION_PROCEDURE.md`, §6; full evidence in
`docs/evidence/p10-two-output-kwin-virtual.md` e
`docs/evidence/p10-two-output-list-displays.log`.

Comandos executados (HEAD `4ff8949`, no code changes):

```text
dbus-run-session -- bash -c '<dbus> > /tmp/opencode/p10-dbus; echo $$ > /tmp/opencode/p10-kwin.pid;
  XDG_RUNTIME_DIR=/tmp/opencode/p10-runtime XDG_CONFIG_HOME=/tmp/opencode/p10-config
  XDG_DATA_HOME=/tmp/opencode/p10-data
  exec kwin_wayland --virtual --output-count 2 --width 1280 --height 800
       --socket p10-kwin --no-lockscreen > /tmp/opencode/p10-kwin.log 2>&1'
```

KWin PID 37404, D-Bus `unix:path=/tmp/dbus-oADVQcOtAE,guid=<omitido>`, socket
`/tmp/opencode/p10-runtime/p10-kwin`. The MCP was connected with `session_connect` and the
absolute socket path (`p10-kwin` is not found outside `/run/user/1000`).

- `wayland-info -i wl_output`: two outputs, `Virtual-0` at (0,0) and `Virtual-1` at (1280,0),
  1280x800, scale 1.
- `build/dev/bin/tst_window_protocol liveListDisplaysReturnsNonInventedInventory -vs` with
  `LINUXCONTEXT_LIVE_KWIN=1`, `LINUXCONTEXT_LIVE_DISPLAY_COUNT=2` e XDG dirs isolated:
  **3 runs, all `PASS`, `Totals: 3 passed, 0 failed`**. Inventory:
  `Virtual-0`/`Virtual-1`, 1280×800, `scale:1`, `desktopCount:1`, `serialNumber:""` in both.
  The test rejects duplicated/invented names, non-positive values, a count different
  from the one provided by the harness, and a window `outputName` missing from the inventory.
- `dbus-monitor --session` captured the raw v2 protocol `PushResult`:
  `{"status":"ok",...,"displays":[{"name":"Virtual-0","serialNumber":"","width":1280,"height":800,"scale":1,"desktopCount":1},{"name":"Virtual-1", ...}]}`.
  A `list` right after returned `"displays":[]` — no invented inventory.
- Real application `build/dev/bin/linux-context` (PID 37567, isolated XDG dirs): screenshot
  `p10-two-output-backend-ready.png` shows `Backend kwin-wayland pronto` (literal UI) in a
  2560x800. The application's AT-SPI was not inspected in this session.
- Stability/identity: the same names in three runs, including after
  `kscreen-doctor output.Virtual-0.position.1280,0 output.Virtual-1.position.0,0`
  swapped positions in the isolated compositor. Name precedence over index is
  covered by `outputResolutionPrefersIdentityThenIndex` (`unit-tested`) and by earlier real evidence
  of `move` by `outputName` (`p32-two-outputs-final-geometry.log`); the
  numeric screen order did not change in this observation.

Cleanup: `session_stop`, application/isolated KWin PIDs terminated by PID, socket removed;
a session Wayland do user was not alterada. Not verified: two physical monitors,
non-empty serial, mixed scale, numeric screen order, disconnect/reconnect, and profile
restore with two outputs.

## Phase 10, Task 6 — multi-output profile restore (2026-11-29, `virtual` label)

HEAD `2fc8f92`, **no code changes**. Isolated session
`kwin_wayland --virtual --output-count 2` (PID 38561, socket absoluto
`/tmp/opencode/p10t6-runtime/p10t6-kwin`) with `Virtual-0` at (0,0) and `Virtual-1` at
(1280,0), 1280×800, scale 1. Real application PID 39077 with isolated XDG dirs; the
AT-SPI tree required `at-spi2-registryd` on the isolated bus (PID 39046) and
`QT_ACCESSIBILITY=1`/`QT_LINUX_ACCESSIBILITY_ALWAYS_ON=1` in the app. `session_connect`
with its own bus; `session_start` was **not** used. Before launching any
app, `window_geometry({})` returned `windows: []` (empty baseline); only the PIDs of
the launched applications were terminated with `kill -TERM`.

Cycle executed (details in `docs/evidence/p10-two-output-kwin-virtual.md` §7 e
`docs/evidence/p10t6-two-output-restore-virtual.log`):

1. Konsole PID 39129 `{ea0b059d-…}` em (80,80) 740×560 em `Virtual-0`; Dolphin PID 39130
   `{7942c5e0-…}` em (1360,180) 760×520 em `Virtual-1` — `outputName` confirmed no
   `PushResult` bruto da captura. App: `Disposição guardada: 3 janela(s) [backend:
   supported] Perfil guardado: Virtual-0.`
2. Perfil `90e19ffa-2e1d-4364-bfbb-176ad9c1ca32` (`output_key=Virtual-0`, 1280×800, 100%,
   default) with three rules: Konsole `Virtual-0`, Dolphin `Virtual-1`, app `Virtual-0`.
3. Only 39129/39130 were closed; `window_geometry` showed only the app. Konsole relaunched
   PID 39306 `{f651671f-…}` e Dolphin PID 39307 `{f2e36c49-…}` (IDs/PIDs new), postos
   nas outputs erradas. **Repor janelas** (auto): `Disposição reposta: 3 janela(s)
   [backend: supported]`, Konsole (80,80)/`Virtual-0`, Dolphin (1360,180)/`Virtual-1`.
   Comando v2 `fce9b6e1-…` with `outputName` por alvo.
4. **Restaurar este profile** no editor (por ID, same profile): after de new troca de
   positions, same label and geometry; command `2ba7e0b3-…`.
5. `kscreen-doctor` swapped positions (`Virtual-0` → (1280,0), `Virtual-1` → (0,0));
   `Repor janelas` voltou a ter sucesso with Konsole em (1360,80) e Dolphin em (80,180),
   that is, on the correct named outputs — identity by name, not by index. Command
   `9c3b7a0a-…`. Positions restored at the end.

Negative **live** cases: missing selector (Dolphin 39307 closed) and ambiguous selector (second
Konsole PID 39741 with the same title) failed after 20 s with an explicit message and
**none window moveu** (tudo-ou-nada); `output_key=Virtual9`, `width=1000` e
`scale_percent=125` no profile isolated falharam closed with `nenhum perfil compatível`
and unchanged geometry. The profile was restored to the original values and a final `Repor
janelas` voltou a ter sucesso.

Negativos **unit-tested** (not repeated in the compositor in this task): cancelamento
(`cancelWhileWaitingClearsReasonAndProgress`, `cancelStopsSequence`,
`reentrantRestoreDoesNotReportPreviousCancellation`), monitor absent numa rule
(`ruleWithMissingMonitorRefusesRestore`, `ruleWithMissingMonitorIsExplicit`),
`Weak`/`Probable` never promovidos nem movidos
(`weakAndProbableMatchesDoNotMoveWindows`, `weakAndProbableEdgesAreNeverPromoted`,
`weakAndProbableAreNeverPromotedByUserRules`) e ambiguidade estrutural
(`ambiguousMatchIsRejectedWithoutMovingWindows`). `ctest --preset dev`: **22/22
passed** (`docs/evidence/p10t6-ctest.log`); since there were no code changes, no
rebuild, clang-format, or new qmllint run was needed.

Defecto suspeito em `activation_service.cpp` (profile with a identidade da first rule):
the assignment was observed (`Perfil guardado: Virtual-0.` (literal UI) with rules for the two outputs),
but **did not prevent o restauro** — os commands v2 usam a identidade de cada rule. Segundo a
decision 5 do desenho, was not changed code nem acrescentado test. Screenshots:
`p10t6-virtual-*.png`. Evidence grade: **`virtual`**, never `actual compositor
verification`; two physical monitors, scale mista, serial not empty e restauro por
profile restore on two physical screens remains `unverified`.

**Fix round 1 (2026-11-29):** rerun in a clean session (`p10t6r2-*`, KWin PID 40667)
with raw observation after each restore. The log
`docs/evidence/p10t6-two-output-restore-virtual.log` passou a conter, for o restauro
automatic and by ID, the v2 command (`7c7a86d1-…`, `d5f133db-…`), the exact AT-SPI label
exacto `Disposição reposta: 3 janela(s) [backend: supported]`, o `window_geometry` e o
`PushResult` de a `capture` immediately later with IDs, PIDs, x/y/w/h e
`outputName`. The output-order swap also has raw observation (`e22a6e4f-…`).
The live negative cases now have the exact captured strings: missing selector,
ambiguidade (reproduzida with two Konsoles without ID legado), `output_key=Virtual9`,
`width=1000` e `scale_percent=125`; em all a geometry did not change e none command
no new `restore` command was emitted. The `output_key` case is profile-level identity,
not rule-level, and it does **not** justify a code change. The discrepancies
in coordinates/IDs from the old log are explained in the same log (initial KWin positions
vs. explicit moves; temporary profile edit; IDs of extra Konsoles).
Screenshot final: `p10t6r2-final-virtual.png`. Tudo rotulado **`virtual`**.

## Phase 10, Task 7 — automatic triggers in a real application (2026-11-29)

HEAD `5b148e6`, **no code changes**. KDE Plasma Wayland **live** session
(`session_connect`, `enable_accessibility: true`) e profile isolated em
`/tmp/opencode/p10t7/{home,data,config}` passado por `HOME`, `XDG_DATA_HOME` e
`XDG_CONFIG_HOME` ao `launch_app`. A base
`$XDG_DATA_HOME/Linux Context/Linux Context/linux-context.sqlite3` was semeada with
workspace, valid consent, and harmless `delay` actions; the observable is
`automation_history`. Evidence completa, with commands, horas UTC, IDs de runs e estados:
`docs/evidence/p10-automation-triggers.md`.

Resultados **`actual compositor verification`**: `SessionStart` disparou exactamente a run
`Completed` per startup (`4ad9cfc1…`, `24b68e95…`), none on the second instance and none when saving
through the UI (`registerTriggers(false)`); `FileAppeared` fired once per creation, not
duplicated on repeated notifications, fired again after delete/recreate (`a4a24bc9…`), and
refused immediate repeat due to cooldown (`ee4cca1e…`, `Refused`); pre-existing file,
missing parent folder and a symlink outside the allowed roots did not fire; consent revocation
during `delay: 3000 ms` execution did not abort the run (`643add86…`) but blocked the next one;
`Timer` ran every 60 s (5 runs), re-registered without accumulation (one run at 18:37:01Z and another
at 18:38:43Z) and stopped after revocation. Closing with an active watcher and relaunch did not generate runs
file errors or errors in the log.

No execution defect was reproduced: engine, production limits, and tests did not
change. `cmake --build --preset dev` (without trabalho) e `ctest --preset dev` (**22/22**,
17.40 s) passed after execution. **`unverified`**: status labels in **Registered triggers
and the AT-SPI tree (the kwin-mcp worker failed in the live session), and timer reentrancy
with an interval below 60 s — the latter is `unit-tested` and the
5 s case was observed in the real app with `FileAppeared`.

## Phase 10, Task 8 — atalhos globais reais e activation segura (2026-11-29)

HEAD `89dfd03`, **no code changes**. `cmake --build --preset dev` (without trabalho) e
`ctest --preset dev --output-on-failure` (**22/22**, 17.50 s) passed before the sessions.
Evidence full, with commands, PIDs, buses, sequences e screenshots:
`docs/evidence/p10t8-global-shortcuts.md`.

- `unit-tested` with daemon real: `build/dev/bin/tst_global_shortcuts -v2` dentro de
  `dbus-run-session` + `kwin_wayland --virtual` (KWin PID 46378, componente
  `tst_global_shortcuts`) → **`Totals: 13 passed, 0 failed, 0 skipped`**. Registo/read-back,
  idempotency, persistence, and `invokeShortcut` D-Bus with `Ctrl+Alt+Shift+F31` for the ID
  `tst-4f1ab00e-…`; o `dbus-monitor` capturou a chamada ao path
  `/component/tst_global_shortcuts` with esse ID exacto.
- `virtual` (daemon real, screens virtuais): conflict between processos independentes with
  `Ctrl+Alt+Shift+F35` (PIDs 46450 e 46478). A API crua `KGlobalAccel` **aceitou** a mesma key
  nos two componentes, embora `isGlobalShortcutAvailable()` devolvesse `false` for o second;
  no limite do produto, with a sonda PID 46728 a deter F35,
  `manager_probe set ws-p10t8-conflict F35` returned `false` e
  `That sequence is already used by another application.`. Not a product defect: the app validates
  disponibilidade before de registar.
- `virtual` + `unit-tested`: duplicado between workspaces (F33 recusado with
  `That sequence is already assigned to another context.`, free F29 accepted), cleanup via
  `clearShortcut`/`sync({})` and **persistence after daemon restart** (KWin 46676 → 46761,
  with o same `XDG_CONFIG_HOME`: F30 voltou em `manager_probe read`).
- **`virtual`**: real application PID 47314 in isolated KWin 46921, with
  `confirmBeforeActivate=true`, F28 shortcut registered and AT-SPI available after starting
  `at-spi2-registryd` (PID 47246). `invokeShortcut` opened "Confirm actions"; **Cancel** did not
  activate anything; an action with no entries showed an empty preview with "Run actions"
  disabled; confirming the correct ID produced "Started: Application started." and a real
  Konsole window (PID 47436). Commands/output in
  `docs/evidence/p10t8-gui-transcript.log` (literal transcript, not a redirected log) and
  screenshots `p10t8-{confirm-dialog,stale-id-preview,activation-result}.png`. O workspace used no
  negative was alive and with no entries — removed IDs are covered by
  `syncRemovesMissingAndArchived()` (`unit-tested`), not by this trigger.
- `unverified`: change made by kcm while the app is running. The code does not subscribe to
  `yourShortcutGotChanged`/`yourShortcutsChanged` nor poll; restart or
  explicit refresh is required. The statement that no real user shortcut was modified
  is also `unverified`: the accidental probe on the real bus was undone, but only the
  state after em `docs/evidence/p10t8-real-bus-after.txt` (without dump «before»).
- Honest limit: none of this is validation on a physical monitor; virtual KWin is a compositor and
  real daemons for shortcut semantics, but it remains labeled `virtual`.

## Phase 10, Task 9 — temas, AT-SPI e QuickTest (2026-11-29)

Entry HEAD `9a832bf`. Only product change: `Accessible.description` on the
«Remover profile» e «Remover rule do user» de `src/qml/LayoutEditor.qml` (a11y-only).
Full evidence in `docs/evidence/p10-theme-a11y.md`, AT-SPI transcript in
`docs/evidence/p10t9-a11y-transcript.log` e screenshots `docs/screenshots/p10t9-*.png`.

- `actual compositor verification` for **visual observation** in live Plasma Wayland, one
  physical screen `eDP-1`, `XDG_CONFIG_HOME`/`XDG_DATA_HOME` isolated, style `org.kde.desktop`
  (Fusion only as an optional comparison). Required coverage: `BreezeLight`+`System`,
  `BreezeDark`+`System`, explicit `Light` preference with a dark global scheme and runtime change
  `System`→`Dark` with the app open. `TextField`, `SpinBox`, `ComboBox`, buttons, and
  dialogs were captured in empty and populated states. Field backgrounds did **not change** in
  any combination; the historical `Light` theme symptom did not reproduce and is **not claimed
  como corrigido**. Sem pixel-diff e without leitor de screen real.
- `virtual` for AT-SPI: the tree failed in the live session (`AT-SPI2 worker exited (status -6)`);
  an isolated KWin was used with `at-spi2-registryd` on the same bus (Task 8 pattern). Names and
  descriptions present on removal buttons (before: `description:""`), states
  `enabled`/`disabled` consistent, 36 `Tab` steps with accessible names, modal dialog
  «Remover contexto» with `Close`→`Cancelar`→`Remover`, cancelamento with focus devolvido ao
  source button. Saved removals do **not** ask for confirmation (existing behavior) and
  focus after removal falls to an unnamed panel — there is no explicit focus restoration.
- `unverified`: QuickTest. `Qt6::QuickTest` compiles and a minimal test passes
  (`docs/evidence/p10t9-quicktest/`), but instanciar `LayoutEditor.qml` without o wiring de
  `src/main.cpp` produz `ReferenceError` for `i18n`, `workspaceModel` e `settingsModel`; o
  `org.linuxcontext.app` module is compiled into the executable. A stable test would require
  reproducing nine context properties + KLocalization in the test target — without production changes this is not small or stable.
  No QML suite was added and no test
  was enfraquecido.
  > **Update (Phase 11, Task 3):** the text above is the historical Phase 10 state. The
  > harness passou a fornecer os context properties before de `create()` e o alvo
  > `qml-layout-editor` runs in CTest (3 test cases, 23/23 suite in dev and release);
  > see the Phase 11 section below. No pixel diff was done.
- Verification: `/usr/lib/qt6/bin/qmllint src/qml/*.qml` → 0 erros, 786 avisos (784 before,
  +2 `unqualified` das new chamadas `i18n`). Two distinct local runs on 2026-11-29,
  both **22/22**, not mixed up:
  - **Run A** (immediately after the QML change): `cmake --build --preset dev` regenerou a
    cache e `ctest --preset dev` → 22/22 em **17,27 s**; `cmake --build --preset release` e
    `ctest --preset release` → 22/22 em **20,42 s**.
  - **Run B** (final branch verification, with binaries already built):
    `cmake --build --preset dev`/`release` → `ninja: no work to do.`; `ctest --preset dev` →
    22/22 em **19,85 s**; `ctest --preset release` → 22/22 em **17,12 s**.
  CI remote: `https://github.com/NyaPuma/linux-context/actions/runs/46283717225`
  (`success`, 19/19 passos, `headSha=e8e2268`) — baseline before this phase, not rerun.
  > **Update (Phase 11):** there is also the run
  > `https://github.com/NyaPuma/linux-context/actions/runs/46306674576` (`success`, 19/19
  > passos). Both precede the Phase 11 commits; CI for the current code on this branch
  > (`phase11-hardware-api`) **did not run** — see the final Phase 11 section.

## Phase 11, Task 2 — espelho de change externa do KGlobalAccel (2026-11-30)

HEAD `3faa3be`, **no product code changes**. Full manual evidence, with
raw commands, PIDs, buses, action ids e keys: `docs/evidence/p11-shortcut-external-change.md`.
Not a CTest target (builder-check decision 4); the Task 1 seam test remains in CTest.

- **`virtual`**: `dbus-run-session` isolated with `kwin_wayland --virtual --output-count 2`
  (KWin PID **8482**, bus `unix:path=/tmp/dbus-NOz3CpTFXT,...`), socket `p11-kwin`, XDG dirs e
  own configs. `allComponents` cru recorded before any app action; no shortcut
  real do user was tocado.
- **`virtual`**: o `GlobalShortcutManager` de produto (compilado no helper
  `docs/evidence/p11-shortcut-probe.cpp`, same componente `Linux Context`) registou
  `Ctrl+Alt+Shift+F33` (`251658320`) for `ws-p11t2-r3`; read-back D-Bus `[251658320]` e
  `allShortcutInfos` with o action id de 4 fields. `Ctrl+Alt+Shift+F40` is not a valid Qt key
  (`Key_unknown`), pelo que F33/F35 were usadas.
- **`virtual`**: `org.kde.KGlobalAccel.setForeignShortcut` called over an independent D-Bus connection
  (`gdbus`, unique name `:1.53`) mudou a key for F35 (`251658322`); o `dbus-monitor` capturou
  `yourShortcutsChanged` e o helper emitiu `shortcutChanged(id, 'Ctrl+Alt+Shift+F35')` e
  `contextsChanged` without polling e without escrever no daemon. Repetido with lista de keys vazia:
  daemon `(@ai [],)` e `shortcutChanged(id, '')` + `contextsChanged`.
- **`unverified`**: o same espelho por `org.kde.KGlobalAccel.setShortcut`. Com `flags=0`
  (`Autoloading`) o daemon returned a key antiga; with `flags=4` (`NoAutoloading`) o valor no
  daemon changed but no signal was emitted and the helper did not react. It is not claimed that this method
  espelha — only o valor no daemon was observed (`virtual`).
- **`unverified`**: internal state of the real GUI process (PID **9434**), launched with the same
  XDG dirs isolated and with no runtime errors (`timeout`, exit 124). The observable channel was the
  product code compiled into the helper, not the GUI heap; without `gdb`, reliable AT-SPI, or an app-state D-Bus
  in this session.
- Verification: `cmake --build --preset dev` → `ninja: no work to do.`;
  `ctest --preset dev --output-on-failure` → **22/22** em 20,21 s. O helper passou em
  `clang-format --dry-run --Werror` e rebuilt after formatting.
- Limit unchanged: `virtual` is not a physical monitor nor `actual compositor verification`; two
  physical monitors, mixed scale, serial, and dynamic topology remain `unverified`.

## Phase 11, Task 4 — AT-SPI tree with `pyatspi` in isolated KWin (2026-11-30)

HEAD de entrada `dbf2ad2`, no product code changes. Evidence full:
`docs/evidence/p11-atspi.md`; raw output: `docs/evidence/p11-atspi-tree.log`;
versioned script: `tests/qml/p11_atspi_probe.py` (manual, not registered in CTest — decision 5
do builder-check).

- **`virtual`**: `dbus-run-session` + `kwin_wayland --virtual --output-count 2 --socket
  p11-atspi-kwin`, with `at-spi-bus-launcher --launch-immediately` e `at-spi2-registryd` no same
  bus e XDG dirs/runtime isolated. `XDG_RUNTIME_DIR=/tmp/opencode/p11-atspi-runtime` produced
  `unix:path=/tmp/opencode/p11-atspi-runtime/at-spi/bus_0`, distinct from the session socket of the
  user (`/run/user/1000/at-spi/bus_0`). The real `org.a11y.Bus` was not changed.
- **`virtual`**: `timeout 60s python3 tests/qml/p11_atspi_probe.py` → **exit 0** na first e
  single attempt (no `-6`, no inaccessible bus; no retry). The probe connected via `pyatspi`
  1.9.0, found `Linux Context`, printed `# SUMMARY nodes=193 targets=2` — **193 is the sum
  of two snapshots** (initial tree + tree after opening the editor), not simultaneous nodes —,
  with `role`/`name`/`description`/`states`/`actions`, and read the "Remove profile" and
  "Remove user rule" buttons with the descriptions added in Phase 10 and states
  `enabled`,`focusable`,`sensitive`,`showing`,`visible`. The only action was `Press` on
  «Editar disposição» of the app itself; no foreign window was clicked. **Confirmation dialog:
  not exercised** (no removal button was pressed); the "Remove rule" button
  for a window rule was **not reached** (seeded profile with `Window rules (0)`,
  `rules=[]`). Nothing in these two points is claimed as application behavior.
- **`unverified` (unchanged)**: AT-SPI na session live do user, where the worker failed with
  `-6` na Fase 10; the `virtual` label does not revalidate it. Also still `unverified`: real
  screen reader, visible focus indicator, and translations/scaling in this probe.

## Phase 11, Task 3 — QuickTest registado no CTest (2026-11-30)

HEAD `dbf2ad2`, no product changes: `tests/qml/tst_layout_editor.cpp` e
`tests/qml/CMakeLists.txt` registam o alvo `tst_layout_editor` e o test CTest
**`qml-layout-editor`**. O harness fornece `settingsModel`, `workspaceModel`, `activationService`
e `i18n` como context properties **before** de `create()`, usa `WorkspaceListModel` real about
temporary SQLite base and minimal stubs only for the activation/translation service; no
business rule was duplicated in the test QML and there is no pixel diff.

- **`unit-tested` / `virtual`**: QML is loaded with `QT_QPA_PLATFORM=offscreen`; it is not
  `actual compositor verification` nor proof of rendering on a physical screen.
- Casos do alvo (3): `editorLoadsEmptyState`, `removeProfileButtonUsesAccessibleName` e
  `danglingUserRuleIdShowsError`. The Qt Test count is `Totals: 5 passed` because it includes
  `initTestCase`/`cleanupTestCase`. Minor: there is no dedicated test for `removeUserRule`; attached
  properties are read via `QQmlExpression`; `P11_QML_DIR` is an absolute value generated at configure time.
- Suite: **23/23** in `ctest --preset dev` and `ctest --preset release` (target 23, before 22),
  with 5 stable repetitions in Task 3.

## Phase 11, Task 5 — hardware real e verification final (2026-11-30)

- **`actual compositor verification` (limitado a a output)**: `kscreen-doctor -o` e
  `wayland-info` in the user's session show **one** physical output `eDP-1`
  (`1920x1080@60.05`, ≈60 Hz, `Geometry: 0,0 1920x1080`, `Scale: 1`), descrita por
  `wayland-info` como `Built-in Screen`. Raw output and readable blocks in
  `docs/evidence/p11-hardware.md`; ficheiros integrais em `docs/evidence/p11-kscreen-doctor-raw.txt`
  e `docs/evidence/p11-wayland-info-raw.txt`. **No virtual output was created in this task.**
- **`unverified` / `blocked` (unchanged)**: two physical monitors, scale mista, `outputSerial`
  non-empty and dynamic topology. The `virtual` label from Tasks 2 and 4 is not promoted and the four
  grades from ADR-0007 remain.
- Final verification of this branch, with exact counts: `git diff --check` limpo;
  `cmake --build --preset dev` e `cmake --build --preset release` → `ninja: no work to do.`;
  `ctest --preset dev` → **23/23** em **18,06 s**; `ctest --preset release` → **23/23** em
  **17,55 s**; `/usr/lib/qt6/bin/qmllint src/qml/*.qml` → **0 erros, 786 avisos** (exit 0);
  `git clang-format --diff 7cb38d5 -- src/application/global_shortcut_manager.cpp
  src/application/global_shortcut_manager.h` → `clang-format did not modify any files`.
  There was no C++ change in this task, so `clang-tidy`/`clazy` were not rerun
  face à Fase 10.
- CI remote: `https://github.com/NyaPuma/linux-context/actions/runs/46283717225` (Fase 9,
  `success`, 19/19) e `https://github.com/NyaPuma/linux-context/actions/runs/46306674576`
  (Fase 10, `success`, 19/19). **Both precede Phase 11**; CI for the current code on this branch
  did not run. No tag, signature, publication, new identity/version, or support for another
  compositor is claimed.

## Phase 12 — redesign da interface e validation (2026-11-30)

- **`unit-tested`**: `qml-navigation` acrescentado ao CTest (NavButton/AppSidebar/EmptyState with
  `settingsModel`/`i18n` fixture and temporary QML module); `qml-layout-editor` preserved.
  `ctest --preset dev` e `ctest --preset release` → **24/24**.
- **`qmllint`**: `find src/qml -name '*.qml' -print0 | xargs -0 /usr/lib/qt6/bin/qmllint` → 0
  errors (known unqualified binding warnings in `AppTheme`/C++ context properties).
  CI atualizado for lint recursivo.
- **`actual compositor verification` (limitado)**: app launched in real Plasma Wayland; after
  fixing conflicting QML signals (`contextId`, `navigateBackRequested`), the process remained
  active until timeout (exit 124). Screenshot `docs/screenshots/phase12-overview-dark.png` obtained by
  `spectacle -f -b -n`.
- **`unverified`**: matriz visual completa pedida (temas System/Light/Dark, densidades,
  1600x900 and 600x700, empty/error states, focus/keyboard, all pages) not verified
  visually by this agent (model without image input; AT-SPI did not expose a tree).
  Complete visual evidence must be confirmed by a human in the Wayland session.

## Phase 13 — usage experience consolidation (validation, 2026-11-30)

Worktree: `phase13-ux-consolidation`, validation HEAD: `2916068` (Tasks 1-6) + docs/fixes from this task.
Ambiente: CachyOS, Plasma Wayland (`XDG_SESSION_TYPE=wayland`, `WAYLAND_DISPLAY=wayland-1`,
`XDG_CURRENT_DESKTOP=KDE`), screen `eDP-1` 1920x1080 scale 1.

### Fix found during validation

- `src/qml/pages/ContextOverviewPage.qml`: `EmptyState` usava `icon.name` e `description`,
  non-existent properties in the component API (`message` is the correct property). The QML error
  QML impedia o startup da application (`QQmlApplicationEngine failed to load component`,
  `Type ContextOverviewPage unavailable`, `Cannot assign to non-existent property "icon"`).
  Fixed to `message`; dev/release rebuilt and ctests green.

### Commands executed

```text
cmake --preset dev && cmake --build --preset dev -j4 && ctest --preset dev --output-on-failure
  exit 0; 100% tests passed, 24/24; Total Test time (real) = 23.74 sec (antes da correcção QML)
  após correcção QML: rebuild dev + ctest --preset dev --output-on-failure
  exit 0; 100% tests passed, 24/24; Total Test time (real) = 24.14 sec

cmake --preset release && cmake --build --preset release -j4 && ctest --preset release --output-on-failure
  exit 0; 100% tests passed, 24/24; Total Test time (real) = 23.46 sec (antes da correcção QML)
  após correcção QML: rebuild release + ctest --preset release --output-on-failure
  exit 0; 100% tests passed, 24/24; Total Test time (real) = 23.34 sec

find src/qml -name '*.qml' -print0 | xargs -0 /usr/lib/qt6/bin/qmllint
  exit 0; 0 erros reportados ("Error:" count = 0); avisos existentes, sem regressão de erro

git diff --check
  exit 0
```

### Visual evidence (real Plasma Wayland)

`grim` failure in this session (`compositor doesn't support the screen capture protocol`).
Screenshots with `spectacle -a -b -n -o` (window activa). Navigation via AT-SPI
(`gi.repository.Atspi`, `QT_ACCESSIBILITY=1`) for buttons/menus; ydotool used only for
window focus. App launched with `XDG_DATA_HOME`/`XDG_CONFIG_HOME` isolated.

| Screenshot | What it shows | Grau |
|---|---|---|
| `phase13-overview-dark.png` | Visão geral, Dark/Comfortable, empty | `actual compositor verification` (limitado) |
| `phase13-overview-light.png` | Visão geral, Light/Comfortable, semeado | `actual compositor verification` (limitado) |
| `phase13-overview-compact-dark.png` | Visão geral, Dark/Compact, semeado | `actual compositor verification` (limitado) |
| `phase13-overview-populated-dark.png` | Visão geral, Dark/Comfortable, semeado | `actual compositor verification` (limitado) |
| `phase13-overview-system.png` | Visão geral, System/Comfortable, empty | `actual compositor verification` (limitado) |
| `phase13-overview-150-scale-dark.png` | Visão geral, Dark, `QT_SCALE_FACTOR=1.5` | `actual compositor verification` (limitado) |
| `phase13-contexts-populated-dark.png` | Contextos, Dark, lista semeada | `actual compositor verification` (limitado) |
| `phase13-contexts-empty-dark.png` | Contextos, Dark, empty | `actual compositor verification` (limitado) |
| `phase13-contexts-filter-empty-dark.png` | Contextos, pesquisa without resultados | `actual compositor verification` (limitado) |
| `phase13-contexts-light.png` | Contextos, Light | `actual compositor verification` (limitado) |
| `phase13-contexts-compact-dark.png` | Contextos, Dark/Compact | `actual compositor verification` (limitado) |
| `phase13-plugins-dark.png` | Plugins, Dark | `actual compositor verification` (limitado) |
| `phase13-plugins-light.png` | Plugins, Light | `actual compositor verification` (limitado) |
| `phase13-preferences-dark.png` | Preferências, Dark | `actual compositor verification` (limitado) |
| `phase13-preferences-light.png` | Preferências, Light | `actual compositor verification` (limitado) |
| `phase13-context-overview-dark.png` | Resumo do contexto, Dark | `actual compositor verification` (limitado) |
| `phase13-context-overview-light.png` | Resumo do contexto, Light | `actual compositor verification` (limitado) |
| `phase13-context-apps-dark.png` | Aplicações do contexto, Dark | `actual compositor verification` (limitado) |
| `phase13-context-layout-dark.png` | Disposição do contexto, Dark | `actual compositor verification` (limitado) |
| `phase13-context-automation-dark.png` | Automatizações do contexto, Dark | `actual compositor verification` (limitado) |
| `phase13-context-quick-actions.png` | Context quick actions menu | `actual compositor verification` (limited) |
| `phase13-dialog-new-context-dark.png` | Diálogo Novo contexto | `actual compositor verification` (limitado) |
| `phase13-dialog-remove-dark.png` | Diálogo confirmation removal | `actual compositor verification` (limitado) |
| `phase13-dialog-activate-dark.png` | Diálogo confirmation activation | `actual compositor verification` (limitado) |

### Not verified (`unverified`) — specific reasons

| Item | Specific reason |
|---|---|
| Responsiveness matrix 1280x800/900x700/620x600/560x480 | No deterministic Wayland resize tool in this automated session; KWin scripting `org.kde.kwin.Scripting.loadScript/run` failed with `UnknownObject /Scripting/Script/...`; dragging the border with ydotool was not reliable. |
| Runtime theme switching (before/after in the same run) | Theme ComboBox via AT-SPI was not exercised reliably; evidence obtained by relaunching with `theme=System/Light/Dark`. |
| Full keyboard navigation / visible focus / tab order | `wtype` unavailable (Compositor does not support the virtual keyboard protocol); ydotoold not validated for visual focus traversal; AT-SPI confirmed some roles/names but not visible focus. |
| Exhaustive AT-SPI inspection (names/states/descriptions on all pages) | AT-SPI used for spot navigation; no exhaustive audit of all nodes/states/descriptions. |
| Forced errors in editors (layout/automation/launch) | Require specific field interaction; not automated in this round. |
| Import/export dialogs and import error | Not exercised (require file dialog and selection). |
| Additional empty/filter states (favorites, tags, archived in all combinations) | Only no-results search was captured; other states were not all captured individually. |

## Phase 13 complementary review (2026-12-01)

This review adds to the worktree os estados de Contextos/Overview, navigation with pages
preserved, theme inherited by the shell, sequence reorder controls, and tests. The execution
below distinguishes the CI of the base commit from the modified tree in this session.

### Local checks for this review

- The host is Windows; Linux validation was run in a Docker `archlinux:base` container, with
  Qt 6.12.1 e KDE Frameworks 6.32.0. The container does not provide a Plasma/KWin session.
- `cmake --preset dev` and `cmake --build --preset dev --parallel 4` passed. The CTest for this review
  passou **24/24** (`Total Test time = 44.93 sec`), including `qml-navigation` e `qml-contexts-page`.
- `clang-format --dry-run --Werror` on the changed C++ files and `git diff --check` passed.
- `clang-tidy` focused on the six changed C++ files finished with exit 0, 0 errors, and 378 warning
  de avisos; o `compile_commands.json` repete alguns ficheiros for diferentes alvos de test. A
  occurrences; the full CI scan was interrupted by slowness on the Windows bind mount. `clazy` is not
  installed no container.
- Recursive `qmllint` finished with exit 0, 0 errors, and 1,069 warnings using the generated module on the import path
  (`-I build/dev/bin`). The CI workflow was updated to resolve that module; the remaining
  avisos restantes incluem acessos not qualificados a context properties injectadas pela application.
- `linux-context` arrancou durante 10 s with `QT_QPA_PLATFORM=offscreen` e backend software; o timeout
  was o expected e o log not conteve erros de carregamento QML, `TypeError` ou `ReferenceError`.
  This headless probe does not replace a graphical session.
- AppStream, desktop-file (temporary copy with normalized CRLF), JSON/YAML, `msgfmt`, and manifests
  of plugins were validated. `msgfmt` reported four predefined header warnings for the `.pot`.
- `cmake --preset release` and `cmake --build --preset release --parallel 4` passed; CTest passed
  **24/24** (`Total Test time = 43.67 sec`).
- Real Plasma Wayland/KWin, full visual matrix, runtime focus/keyboard, and post-fix screenshots
  continuam **`unverified`**: o container de build not tem compositor nem display KDE. As screenshots
  existing screenshots are historical and do not show the post-fix theme.

### CI of the base commit

Run [46533599275](https://github.with/NyaPuma/linux-context/actions/runs/46533599275), no HEAD before
of the changes in this review: `dev` configure and build passed; CTest had **22/23** cases
aprovados. Falhou `automation-triggers`, caso `timerRebuildReplacesOldTimers`, em
`tests/tst_automation_triggers.cpp:561`: the event limit expected at most 2 and observed 3 under
carga. O resto da matriz (including Release) was ignorado pelo workflow after a failure. O test was
changed in this review to verify destruction of the replaced timer and a single active timer,
without depending on the event timing window.

### Final tree CI (2026-12-01)

The review was merged in `a323c46` («feat: consolidate phase 13 UX»). A run
[46671772337](https://github.with/NyaPuma/linux-context/actions/runs/46671772337) nesse commit
terminou `success` with **19/19** passos: configure/build/test `dev` (**100% tests passed out of 24**,
`Total Test time (real) = 23.47 sec`), configure/build/test `release` (**24/24**, `23.18 sec`),
format check, clang-tidy, metadados de empacotamento, QML lint e manifests de plugins
(2026-12-01T14:49Z → 15:19Z). Run `46533599275` described above is the one for merge `0badec1`, before
the changes in this review.

### Tests added in this review

- `tst_workspace_list_model`: contagem que includes arquivados/ignora filtros e favoritos
  independentes da pesquisa, respeitando a visibilidade de arquivados; identidade/metadados continuam
  available same when pesquisa e arquivo removem a linha da lista filtrada.
- `qml-contexts-page`: contexto only arquivado, limpar filtros, favoritos no Overview sob pesquisa
  without resultados, estados vazios exclusivos, largura estreita e erro real do modelo.
- `qml-navigation`: `NavigationStackController` partilhado with an application; testa voltar ao same
  editor with an unsaved draft, skipping a removed context route, preserving selection during
  search/archive, and resetting the stack when the context is removed; verifies theme tokens in
  `System`, `Light`, and `Dark` and runtime sync of the Preferences theme control.
  These QuickTest cases validate the model and QML bindings in offscreen mode; they do not replace
  visual inspection in Plasma Wayland.
- `qml-layout-editor`: new case to instantiate the extracted user-rule card, verify
  the control accessible name, and remove the rule through the component action.
- `timerRebuildReplacesOldTimers`: replaces the timed count assertion with deterministic
  `QTimer` lifecycle checks.

The results above were collected after building and running this modified tree in the container.
Real Plasma Wayland session evidence is still missing, as classified `unverified` above.

### Ajuste final de responsividade e diálogo (2026-12-01)

A barra de pesquisa e o filtro de etiquetas da page **Contextos** passaram a usar larguras
proportional to the available content when there is enough space and integer widths in windows
estreitas. O test QuickTest `qml-navigation` passou after validar os itens injectados no menu de
quick actions and opening/removing the context through real dialog invocations. The test was executed
no container Arch with Qt 6.12.1: **1/1**, `100% tests passed`.

## Phase 14 — Sway backend (POC-gated, A1/B1/C1, 2026-12-02)

C++/test code changes in Tasks 1-6; Task 7 is documentation/evidence. Evidence grades
ADR-0007 mantidos: servidor Fake IPC is `unit-tested`, **not** proof of a real compositor.

### Commands executed (Task 7, docs-only)

```bash
git diff --check
ctest --preset dev -R "sway-backend|compositor-backends|activation-service|window-protocol" --output-on-failure
```

Real results in this tree:

```text
ctest --preset dev -R "sway-backend|compositor-backends|activation-service|window-protocol" --output-on-failure
Test project /home/puma/.local/share/opencode/worktree/c6eb2c/phase14-sway-backend/build/dev
    Start  6: activation-service
1/4 Test  #6: activation-service ...............   Passed    0.79 sec
    Start  7: window-protocol
2/4 Test  #7: window-protocol ..................   Passed    0.73 sec
    Start 13: compositor-backends
3/4 Test #13: compositor-backends ..............   Passed    0.01 sec
    Start 21: sway-backend
4/4 Test #21: sway-backend .....................   Passed    9.34 sec

100% tests passed out of 4
Total Test time (real) =  10.87 sec
```

`git diff --check`: clean after the documentation edits (verified before the commit for this task).

### Cobertura Phase 14 (unit-tested, IPC falso)

- Fail-closed Sway parsing: finite geometry/numeric values, `qRound`, limits, no truncation
  silencioso; outputs/workspaces/workspace num validados.
- B1 identity: primary `app_id`; XWayland via `window_properties.class/instance`; transient/
  insufficient signals excluded; `con_id`/PID session-only.
- `SwayCommandBuilder`: `RUN_COMMAND` tipado, allowlist de nomes, limites de geometry, without shell/
  arbitrary payload; overloads with pre-validated inventory.
- C1 POC-gated: captura/restauro `Unsupported` without POC; with seam de test, preflight tudo-ou-nada
  before do first `RUN_COMMAND`; failure after envio reportada como parcial, without rollback.
- A1 policy: `CompositorBackends` keeps Sway without capabilities anunciadas; `ActivationService`
  intersecciona with policy; `main.cpp` selecciona `SwayBackend` for `Compositor::Sway`.

### Limitations / not verified

- **Sem session Sway real in this machine**: `SWAYSOCK` absent, `sway`/`swaymsg` not instalados
  (`docs/evidence/phase14-sway-environment.md`). Comportamento de compositor Sway real, version
  Sway, real `RUN_COMMAND` semantics, real XWayland/Wayland, dynamic topology, and mixed scale
  remain `unverified`.
- **Not advertised for production**: A1 keeps Sway capabilities empty; no full Sway support is
  claimed.
- Fake IPC valida protocolo/contratos implementados; does not replace POC em real session.

## Phase 15 — Hyprland backend (POC-gated, A1/B1/C1, 2026-12-03)

C++/test code changes in Tasks 1-7; Task 8 is documentation/evidence and follow-up
explicit da persistence de identidade de session. Graus de evidence ADR-0007 mantidos: servidor
Fake IPC is `unit-tested`, **not** proof of a real compositor.

### Commands executed (Task 8)

```bash
ctest --preset dev -R "activation-service|hyprland-backend|compositor-backends" --output-on-failure
ctest --preset dev --output-on-failure
git diff --check
```

Real results in this tree:

```text
ctest --preset dev -R "activation-service|hyprland-backend|compositor-backends" --output-on-failure
Test project /home/puma/.local/share/opencode/worktree/c6eb2c/phase15-hyprland-backend/build/dev
    Start  6: activation-service
1/3 Test  #6: activation-service ...............   Passed    0.68 sec
    Start 13: compositor-backends
2/3 Test #13: compositor-backends ..............   Passed    0.06 sec
    Start 22: hyprland-backend
3/3 Test #22: hyprland-backend .................   Passed   14.13 sec

100% tests passed out of 3

Total Test time (real) =  14.88 sec
```

```text
ctest --preset dev --output-on-failure
...
100% tests passed out of 26

Total Test time (real) =  48.90 sec
```

### Cobertura Phase 15 (unit-tested, IPC falso)

- Safe transport: `.socket.sock` only (never `.socket2.sock`), one command per connection, 1500 ms timeout, 4 MiB payload, 2000 items, 4096 text, 4096 path, signature 1..128 `[A-Za-z0-9_.-]`.
- Fail-closed parsing and B1 identity: validation of fields/numeric/geometry values; `address`, PID, monitor index, and other temporary IDs are never persisted as stable identity.
- Typed `HyprlandCommandBuilder`: only `dispatch hl.dsp.window.move/resize` with `address:0x...`, `relative=false`, and moves for named monitor/workspace; name allowlist `[A-Za-z0-9_.:-]`; no shell parsing; `QProcess` with argv; no shell/`exec_cmd`/`exec_raw`/`keyword`/arbitrary Lua.
- Dispatch with validated `ok`/error response; minimum documented version >= 0.57.0 for writes, below that `Unsupported`.
- Capture POC-gated with `setWritePocEnabledForTests(bool)`; production `Unsupported`.
- Restauro C1: preflight complete, zero commands na failure, failure parcial honesta without rollback.
- A1 policy: `CompositorBackends::capabilities(Hyprland)` empty; `main.cpp` selecciona `HyprlandBackend` without promover capabilities; KWin/Sway intactos.

### Follow-up Task 5 (persistence de identidade de session)

- `ActivationService::captureWorkspaceLayout()` stopped persisting session `windowId`/`legacyWindowId` when stable signals exist, or when the ID is volatile (`0x...`).
- Legacy-only rules without stable signals and with a non-volatile session ID keep the previous behavior.
- Already-persisted legacy data may still contain session IDs; they are treated as session hints, not stable identity. The read backfill (`legacyWindowId` from `windowId`) keepss-se por compatibilidade.
- Adjusted test: `tst_activation_service` (`restoreAfterOriginalWindowClosed`) verifies that session IDs are not persisted when stable signals exist.

### Limitations / not verified

- **No real Hyprland session on this machine**: `HYPRLAND_INSTANCE_SIGNATURE` absent, `hyprland`/`hyprctl` not installed (`docs/evidence/phase15-hyprland-backend.md`). Real Hyprland compositor behavior, real version/protocol, real `hl.dsp.*`, real outputs/workspaces, real XWayland/Wayland, dynamic topology, and mixed scale remain `unverified`.
- **Not advertised for production**: A1 keeps Hyprland capabilities empty; no full Hyprland support is claimed.
- No reliable monitor serial; `serialNumber` is empty. Monitor/workspace names with spaces are rejected by the allowlist.
- Fake IPC validates the implemented protocol/contracts; it does not replace a POC in a real session.

Hyprland backend implemented and unit-tested; production capabilities disabled; real-compositor validation `unverified`.

## Phase 16 — complete multi-monitor topology (2026-12-03)

### Observed environment

- Host: CachyOS, KDE Plasma Wayland, `XDG_SESSION_TYPE=wayland`.
- Screen inventory observed via `kscreen-doctor -o`: 1 physical output `eDP-1` (f48497ae-eb34-487f-90cf-8dfc89b38f43), `1920x1080@60.05`, scale 1, priority 1. **No second physical monitor** on this host.

### Automated verification (unit-tested)

- `cmake --build --preset dev && ctest --preset dev --output-on-failure` → **26/26 PASS**.
- `cmake --preset release && cmake --build --preset release && ctest --preset release --output-on-failure` → **26/26 PASS**.
- `clang-format --dry-run --Werror` on the C++ files changed on the branch → clean.
- `git diff --check` → clean.
- `node --check src/infrastructure/kwin/script/contents/code/main.js` → OK.
- `qmllint` (`/usr/lib/qt6/bin/qmllint -I build/dev/bin src/qml/components/LayoutProfileCard.qml src/qml/pages/LayoutEditor.qml`) → no errors; pre-existing warnings for unqualified access / `i18n` suggestion.

### Phase 16 coverage (unit-tested)

- Atomic KWin v3 protocol (`org.linuxcontext.kwin.v3`), `DisplayInfo` with logical origin, rejection of older versions.
- `DisplaySnapshot`/`LayoutProfile.displays`, legacy normalization without invented origin.
- SQLite migration 8 (`layout_profiles.displays`), transactional conversion of legacy rows, repo round-trip, transactional capture persistence.
- JSON schema 5 (import 1–5, rejects 6+), exact keys, fail-closed, legacy normalization without `displays`.
- `LayoutCompatibility`: exact topology, authoritative serial with no name fallback when a serial exists, 1-to-1, ambiguity/duplicates, per-monitor resolution/scale, actionable reasons, zero-moves by caller contract.
- Capture: consistent A/B inventory, all active monitors, monitor with no windows included, failure with no partial persistence, re-capture by deterministic topology key.
- Restore: logical-origin delta only when origin is known on both sides; legacy with no delta; extra/missing/resolution/scale/ambiguous => zero moves; safe automatic selection; manual revalidation; legacy `window_layouts` fallback.
- UI: all monitors, legacy, identity-by-name-only, compatibility with reasons, restore disabled when incompatible/unknown, async refresh with stale-request guard.

### Limitations / not verified

- **Multi-physical monitor `unverified`**: only 1 physical output (`eDP-1`) on this host. Scenarios with 2+ physical monitors, mixed scale, non-empty `outputSerial` on real hardware, and real dynamic topology/disconnect were not exercised.
- **Virtual KWin** not used as proof of physical hardware.
- Sway/Hyprland remain POC-gated with no advertised capabilities (A1) — no promotion.

## Phase 17 / 17.1 — Alternative window identity (2026-12-03 / 2026-12-04)

### Automated verification (unit-tested)

- `cmake --build --preset dev && ctest --preset dev --output-on-failure` → **26/26 PASS**.
- `cmake --preset release && ctest --preset release --output-on-failure` → **26/26 PASS**.
- `clang-format -i` on changed C++; `git diff --check` clean.
- `clang-tidy -p build/dev` on changed src: **inconclusive due to tooling** (`-mno-direct-extern-access` in compile_commands; GCC flag unknown to clang-tidy in this environment). No compilation error.

### Coverage

- `tst_window_matcher`: `resourceClass` fallback in both directions (selector/window without `desktopFileName`), both without `desktopFileName`, same `desktopFileName`, conflict with different `desktopFileName`, empty/different `resourceClass`, class alone never `High`, `appPresent` without false `missing-application`, fail-closed ambiguity. User rules: promotion with valid identity, blocked by `desktopFileName` conflict, contradictory identity, two candidates, disabled/incomplete, unreferenced, `legacyWindowId` precedence. Global graph: conflicting candidate does not enter the Exact/High graph.
- `tst_activation_service`: restore with a selector without `desktopFileName` and a new window with `resourceClass`+strong signal (different ID/PID, empty `desktopFileName`) restores after strong unambiguous assignment; `desktopFileName` conflict never moves, even with a matching `UserMatchRule`; `Application not found` diagnostic by `resourceClass`.
- `tst_window_startup_tracker`: late window without `desktopFileName` resolved by `resourceClass`, alternative-identity ambiguity fail-closed, `desktopFileName` conflict does not resolve, cancellation/timeout preserved.

### Not verified

- **Real KWin Wayland with a GTK/XWayland window without a usable `desktopFileName`**: `unverified`. In this session no suitable test window was identified/automated without installing apps or changing the system. The KWin script already exposes `desktopFileName/resourceClass/resourceName/windowRole`.
- Remote CI was not run in this iteration (local dev+release validation green).
