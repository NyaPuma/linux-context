# Capability matrix — KDE Plasma 6 / Wayland

Status verified on 2026-11-29 (Phase 9; the original 2026-11-27 status for Phases 3.1/3.2
remains recorded below): KWin 6.8.3, Qt 6.12.1, Plasma Wayland. Real user session with 1 screen
(`eDP-1`, 1920x1080, scale 1), 1 virtual desktop; an **isolated virtual KWin session with 2 screens**
(`Virtual-0`/`Virtual-1`, 1280x800 each, scale 1) used only for multi-monitor investigation (evidence
in `docs/evidence/p32-two-output-kwin-virtual.md`).
Phase 10 (Task 5) added real `listDisplays()` in that same kind of two-output session — always
labeled **`virtual`** (`docs/evidence/p10-two-output-kwin-virtual.md`), never
`actual compositor verification`. Task 8 added real `KGlobalAccel` registration/conflict/persistence
and confirmation via shortcut in the real app, also in virtual KWin with the **`virtual`** label
(`docs/evidence/p10t8-global-shortcuts.md`).
Phase 3.1 raised the protocol to version 2 and Phase 3.2 added single-instance, D-Bus limits, and
global assignment. Phase 4 added `listDisplays`, profiles by workspace/scale, user rules by exact
equality, a visual editor, and fail-closed compatibility — `unit-tested` plus editor UI exercised on
real Wayland. Since 2026-11-29 (Phase 9, Task 7), **`listDisplays` and profile restore now have
`actual compositor verification` evidence in real KWin with one physical screen** (`eDP-1`,
1920x1080, scale 1); there is still no evidence for profile restore with two physical monitors.
Phase 5 adds automations with variables/conditions, consent-gated triggers, permissions, and
repetition: `unit-tested` (17/17 targets in dev and release), with the editor UI exercised on real
Wayland in Task 4 (`p5-automation-*.png`); **no automatic trigger was observed firing in the
compositor**. Phase 6 adds global shortcuts (`KF6::GlobalAccel`), quick actions, and declarative
plugin tools/examples: the menu was exercised on real Wayland (`task2-*.png`) and the manager/CLI
logic is `unit-tested`; **a real cross-process conflict in the live session, reading kcm changes
inside the GUI process, and plugin execution were not verified**. In Phase 11, `KGlobalAccel` D-Bus
signals became mirrored at runtime without polling (`virtual`, product-code helper), and QuickTest
entered CTest (`qml-layout-editor`, **23/23**) — see the Phase 11 sections at the end of this file.
The matrix remains limited to what was actually exercised — see the four evidence levels at the end
of this file, ADR-0008, ADR-0009, and `docs/decisions/ADR-0010-extensibility.md`.

## Matrix by detected compositor

Detection uses only local environment variables (`docs/PLATFORM_SUPPORT.md`). The set returned by
`CompositorBackends::capabilities()` is explicit and is not inferred from the existence of any IPC.

| Detected compositor | Validated backend | Advertised capabilities | UI presentation |
|---|---|---|---|
| `PlasmaWayland` | Yes — KWin Script `org.linuxcontext.kwin.v3` | The five capabilities below, intersected with those declared by the backend | Real D-Bus probe status |
| `PlasmaX11` | No | None | “no validated backend — capabilities not verified” |
| `GnomeWayland` | No | None | “no validated backend — capabilities not verified” |
| `Sway` | No | None | “no validated backend — capabilities not verified” |
| `Hyprland` | No | None | “no validated backend — capabilities not verified” |
| `Unknown` | No | None | “no validated backend — capabilities not verified” |

No window operation (`listWindows`, `captureLayout`, `restoreLayout`) is started for a compositor
without a validated backend. GNOME, Sway, and Hyprland **do not** have a proof of concept in this
version: they must not be advertised as full support. The rows below describe only Plasma Wayland
and, when a capability was not exercised in a multi-session setup, the limit is stated.

## Phase 7 matrix — compositor / version / capability

The four evidence levels used below are the ones defined in `## Evidence levels (do not confuse)`
and in ADR-0007: `unit-tested`, `simulated backend`, `actual compositor verification`, and
`unverified`. A fake QtTest IPC server proves only the implemented protocol; **no** fake server is
evidence of real Sway, Hyprland, or GNOME. `backendVersion()` exposes only the version probed by
the adapter (Sway/Hyprland via IPC; GNOME returns empty) — no version of these compositors was
observed in a real session on this machine.

| Compositor / observed version | Capability | Evidence level | Next step for POC |
|---|---|---|---|
| KWin 6.8.3, protocol `org.linuxcontext.kwin.v3` (Plasma Wayland) | `EnumerateWindows`, `MoveResizeWindows`, `SwitchVirtualDesktop`, `MoveWindowBetweenDesktops`, `IdentifyDisplays` | `actual compositor verification` for 1 physical monitor; 2 screens only in virtual KWin with a **`virtual`** label; `listDisplays` and profile restore verified in real KWin on one physical screen (Task 7) and `listDisplays` with two virtual outputs (Task 5). Phase 16: full topology, logical origin, strict compatibility, transactional capture, and logical-origin delta remap are `unit-tested`; physical multi-monitor evidence remains `unverified` on this host (1 output `eDP-1`) | Validate on 2 physical monitors and mixed scale, including a profile with a non-empty `outputSerial` and dynamic topology |
| Sway/i3 IPC — version read by `GET_VERSION`, **no real version observed** | Read (`EnumerateWindows`/`IdentifyDisplays` via `GET_TREE`, `GET_OUTPUTS`, `GET_WORKSPACES`), B1 mapping, fail-closed parsing, typed `SwayCommandBuilder`, and C1 preflight for POC-gated capture/restore | `unit-tested` against fake IPC; real compositor `unverified`; **not advertised in production (A1)** | Open a real Sway session, validate IPC/`RUN_COMMAND` semantics, outputs/workspaces, and B1 identity; only then propose an explicit A1 policy change with evidence |
| Sway/i3 IPC (same) | Compositor write/capture/restore (`MoveResizeWindows`, `SwitchVirtualDesktop`, `MoveWindowBetweenDesktops`, `captureLayout`/`restoreLayout`) | `unverified` on a real compositor; POC-gated path exercised only by a test seam with fake IPC; **not advertised in production** | Controlled POC in a real Sway session, with reproducible evidence, before any capability announcement |
| Hyprland IPC — version read by `j/version`, **no real version observed** | Read (`EnumerateWindows`/`IdentifyDisplays` via `j/clients`, `j/monitors`, `j/workspaces`), fail-closed parsing, typed `HyprlandCommandBuilder`, and C1 preflight for POC-gated capture/restore | `unit-tested` against fake IPC; real compositor `unverified`; **not advertised in production (A1)** | Open a real Hyprland session, validate IPC/`dispatch hl.dsp.*` semantics, outputs/workspaces, and B1 identity; only then propose an explicit A1 policy change with evidence |
| Hyprland IPC (same) | Compositor write/capture/restore (`MoveResizeWindows`, `SwitchVirtualDesktop`, `MoveWindowBetweenDesktops`, `captureLayout`/`restoreLayout`) | `unverified` on a real compositor; POC-gated path exercised only by a test seam with fake IPC; **not advertised in production** | Controlled POC in a real Hyprland session, with reproducible evidence, before any capability announcement |
| GNOME Shell (no probed version; no documented window API without an extension) | All: `initialize` and all operations return `Unsupported` with backendId() `gnome-unsupported` | `unverified`; no proof of concept performed and no D-Bus service registered or called | Decide on and validate a Shell extension with a documented API and explicit consent; repeat POC in a real GNOME session |
| 
No Phase 7 row has `simulated backend`: the only new simulator is the local IPC server in tests
(`unit-tested`). `CompositorBackends::capabilities()` continues to return an empty set for
Sway/Hyprland/GNOME and other non-Plasma compositors (A1). Sway and Hyprland can be selected by
detection, but with no advertised capabilities there is no window-action initialization; GNOME
keeps an explicit `Unsupported` adapter.

**Required reading of the Phase 7 / Phase 14 / Phase 15 rows:** `unit-tested` here means only that
framing, parsing, B1 mapping, typed builders (Sway `RUN_COMMAND`, Hyprland `dispatch hl.dsp.*`), and
C1 preflight are covered against a fake `QLocalServer`/IPC. It is **not** evidence of real Sway,
Hyprland, or GNOME: no session of these compositors ran on this machine, so the real compositor
remains `unverified` and no real capture/restore is claimed. In Phase 14 (Sway) and Phase 15
(Hyprland) there are POC-gated write paths and selection in `main.cpp`, but policy A1 keeps **no
capabilities advertised in production**; test seams do not promote capabilities. The four levels
(`unit-tested`, `simulated backend`, `actual compositor verification`, `unverified`) keep the
meaning from ADR-0007.

Known limitations that come with the matrix (ADR-0011, updated by Phase 14 in ADR-0014 and Phase 15
in ADR-0015): Sway validates geometry/numeric values explicitly (finite, `qRound`, limits; no
silent truncation) and rejects IDs outside `[0, 2^53-1]` as a whole batch; `RUN_COMMAND` is only
typed/validated (`SwayCommandBuilder`), with no shell and no arbitrary payload, with all-or-nothing
C1 preflight and a POC-gated test seam — **not** advertised in production (A1) and **not** verified
on a real compositor. Hyprland uses the `.socket.sock` transport (never `.socket2.sock`), fail-closed
parsing, and a typed `HyprlandCommandBuilder` (`dispatch hl.dsp.*`), with no shell/`exec_cmd`/
`exec_raw`/`keyword`/arbitrary Lua; writes require a documented version >= 0.57.0, monitor serial is
not invented, names with spaces are rejected by the `[A-Za-z0-9_.:-]` allowlist, and capture/restore
are POC-gated with all-or-nothing C1 — **not** advertised in production (A1) and **not** verified on
a real compositor. Hyprland fills `resourceName` with the same value as `resourceClass` (there is no
`instance` in the IPC). GNOME was not observed with a spy D-Bus bus — the absence of D-Bus is
guaranteed by code and by the synchronous-callback test. Sway/Hyprland IDs are session-only and
never persisted keys.

## Protocol

- Name/version: `org.linuxcontext.kwin.v3`, version `3`. Earlier versions are rejected on both sides
  (no silent downgrade); the script and the agent must be updated together.
- Transport: session D-Bus bus (always local). The app exposes `org.linuxcontext.Agent`, object
  `/linuxcontext`, interface `org.linuxcontext.Agent1`: the three entries below check the caller UID
  against the process UID and reject payloads larger than 64 KiB before parsing them (`NextCommand`
  also consumes the queue only after that check). Same-UID processes remain authorized — decision
  documented in ADR-0007.
  - `NextCommand() -> s`: returns the next JSON command (or `""`).
  - `PushResult(id, json)` (`ss`): **completes** requests.
  - `PushState(id, json)` (`ss`): publishes only state events
    `{"kind":"windowAdded"|"windowRemoved","window":{...}}`; the agent routes them to launch tracking,
    never to command completion. Malformed events are rejected.
- Each `WindowInfo` includes `internalId`, `caption`, `appId`, `desktopFileName`, `resourceClass`,
  `resourceName`, `windowRole`, `normalWindow`, `transient`, `pid`, `geometry`, `desktop`, `screen`,
  `output.name`, and `output.serialNumber` (size-limited fields).
- Each `WindowTarget` for `restore`/`move` can carry `outputName` and `outputSerial` in addition to
  the legacy index. The script resolves the screen by `serialNumber` or `name` first; if the target
  does not exist, it returns `unavailable` with the missing name/serial and does not move the window.
- Commands: `list`, `capture`, `restore`, `move`, `switchDesktop`, and `listDisplays` (Phase 4), with
  `id`, `protocol`, `version`, and `payload` validated on both sides. `listDisplays` returns
  `{name, serialNumber, width, height, scale, desktopCount, x, y, hasLogicalOrigin}`; `desktopCount`
  comes from `workspace.desktops.length`. Old results without `displays` remain valid but produce no
  inventory.
- Results: `ok`, `unsupported`, `unavailable`, `permission-required`, `failed`, `timeout`. `timeout`
  is exposed to the app as `Failed`, never as success.
- Request timeout: 3 s. Restore with persisted selectors adds a central 20 s wait (configurable)
  with `matched/total` progress and cancellation; if any selector remains missing, weak, probable, or
  ambiguous, **no** window is moved.
- Every command sent is revalidated by the same validator before entering the queue; an invalid
  command returns `Failed` without reaching the script. The script requires `targets` to be a list
  (max 256), finite coordinates, and positive width/height.
- Restore/move with windows still missing resends the command up to 3 times (150 ms between
  attempts, without blocking the UI); each attempt is logged and the final result is only `Failed`
  with the missing IDs if the windows never appear.
- The script is installed per user at `$XDG_DATA_HOME/kwin/scripts/linux-context/` (`metadata.json` +
  `contents/code/main.js`), without root, and refuses symlinks. It does not run external commands: it
  uses only `callDBus`, `workspace.stackingOrder`, the documented `window` API (`internalId`,
  `desktopFileName`, `resourceClass`, `resourceName`, `windowRole`, `caption`, `normalWindow`,
  `transient`, `pid`, `frameGeometry`, `desktops`, `moveable`, `resizeable`), `output.name`/
  `output.serialNumber`, `sendClientToScreen`, and `setCurrentDesktopForScreen`.

## Capabilities

| Capability | Status | Evidence | Real limits |
|---|---|---|---|
| `EnumerateWindows` | `Supported` | Real session returned 2 windows with `internalId`, `appId`, title, geometry, desktop, and screen | Excludes deleted windows, `outline`, desktop background, and panels (`dock`); IDs are `{uuid}` values valid only for the session |
| `MoveResizeWindows` | `Supported` per window | `move` with the current geometry of a Dolphin window returned `ok` | `moveable === false` or `resizeable === false` (e.g., Plasmashell panels) returns `Failed` with `immutableWindows`; it is not ignored |
| `SwitchVirtualDesktop` | `Supported` | `switchDesktop(0, current screen)` returned `ok` | Test session has only 1 desktop; switching across multiple desktops was not exercised |
| `MoveWindowBetweenDesktops` | `Supported` by API; not verified in a multi-session setup | Script uses `window.desktops = [workspace.desktops[i]]` | Desktop index is positional and may change if the virtual topology changes; test session has 1 desktop |
| `IdentifyDisplays` | `Supported` by `output.name` | Real session: `screen = 0` = `eDP-1`. Virtual KWin with 2 screens: `workspace.screens` returned `Virtual-0` (0,0 1280x800) and `Virtual-1` (1280,0 1280x800); `list` in script v2 reported correct `screen`/`outputName` per window; `move` by name with coordinates inside the other screen and with a missing name (`unavailable`) observed in the compositor; spatial reorder with `kscreen-doctor` and a new `move` by name verified (`p32-two-outputs-final-geometry.log`). On 2026-11-29 (Task 7), `listDisplays` was run in **real KWin** and returned `eDP-1`, `1920x1080`, `scale:1`, `desktopCount:1`, `serialNumber:""` (id `ad0edb0a-…`, `docs/evidence/p7-real-kwin-dbus.log`). Task 5 (Phase 10): in the same real backend but in **virtual KWin with two outputs**, `listDisplays` returned `Virtual-0` and `Virtual-1`, both `1280x800`, `scale:1`, `desktopCount:1`, `serialNumber:""`, across three runs and after swapping spatial positions; raw `PushResult` captured in `docs/evidence/p10-two-output-list-displays.log` — **`virtual`** label, not `actual compositor verification`. Phase 16 (v3, `unit-tested`): `listDisplays` includes `x,y,hasLogicalOrigin`; capture/restore use full topology and logical-origin delta with fail-closed behavior. | `output.serialNumber` came back **empty** on virtual screens and also on the observed physical screen, so serial matching was not verified at runtime with a real serial; mixed scale, disconnect, and **two physical monitors** remain `unverified`; physical multi-monitor evidence is still needed. |
| Profiles, user rules, and compatibility (Phase 4/16) | Implemented; fail-closed before moving windows | `ctest` 16/16 in Phase 4 (17/17 in Phase 5 QA): migration 5, schema 3, `LayoutCompatibility` (15 cases), rules in the matcher, profile restore, and editing with C++ validation (`docs/screenshots/task5-*.png`). Task 7 (2026-11-29): profile restore in **real KWin with one physical screen**, both by automatic selection (`Repor janelas`) and by ID (`Restaurar este perfil`), with before/after geometry and the label `Disposição reposta: 5 janela(s) [backend: supported]` (`docs/evidence/p7-real-kwin-geometry.log`, `p7-04`/`p7-05`). Task 6 (Phase 10): profile restore with **two real virtual outputs**, by automatic selection and by ID, with observed geometry/output and negatives in `docs/evidence/p10t6-two-output-restore-virtual.log` — **`virtual`** label, not `actual compositor verification`. Phase 16 (`unit-tested`, dev/release 26/26): full `displays` topology, migration 8, schema 5, strict exact-topology compatibility, transactional A/B capture, origin-logical-delta remap with legacy no-delta, UI with all monitors and reasons. | No profile restore on **two** physical monitors, mixed scale, non-empty `outputSerial` on real hardware, dynamic topology/real disconnect, and GTK/XWayland with profiles; `Weak`/`Probable` were not promoted; ambiguity and timeout with a missing selector were observed only in virtual KWin (Task 6), not in real KWin with a physical monitor |
| Automations (Phase 5) | Implemented; v1 permissions *fail-closed*, review-gated consent, and repetition only for `Completed` | `ctest` 17/17 in Phase 5: `automation-engine` 32 cases, `automation-triggers` 12 cases (15 slots after Phase 9 Task 5 added `synchronousConsentChecksStayCheap()`), migration 6, schema 4, and import with reference verification; automations editor and "Repeat" button seen on real Wayland (`docs/screenshots/p5-automation-*.png`, Task 4 captures); repeat after restart `unit-tested` in Phase 9 (migration 7) | Automatic triggers not observed firing in the compositor **through Phase 10**; in Phase 10 Task 7, execution of `SessionStart`/`FileAppeared`/`Timer` was observed on live Plasma Wayland with raw `automation_history` lines (`docs/evidence/p10-automation-triggers.md`) — `actual compositor verification` label for those cases; `setDesktop` has no desktop/workspace backend; drafts and legacy history without recorded origin are not repeatable; orphan ids in legacy records are rejected on re-save |
| Global shortcuts and quick actions (Phase 6; real evidence in Phase 10 Task 8) | Explicit registration via `KF6::GlobalAccel`; activation via confirmation dialog; menu with seven actions over existing invokables | `ctest` 22/22 in dev; `global-shortcuts` with live `kglobalaccel` (virtual KWin, PID 46378): **13/13, 0 `QSKIP`**, `invokeShortcut` D-Bus to the unique ID in F31. Task 8: real conflict with an independent process (probe PID 46728 holding F35) rejected with `Essa sequência está ocupada por outra aplicação.`; duplicate F33 rejected and F29 accepted; F30 restored after **daemon restart** (KWin 46676 → 46761); cleanup via `clearShortcut`/`sync({})` observed in the isolated `kglobalshortcutsrc`. Real app PID 47314 with `confirmBeforeActivate=true`, F28 and AT-SPI: «Confirmar acções» dialog, cancel without activating, action with no entries showing a disabled button, and confirmation with `Iniciado: Aplicação iniciada.` + Konsole PID 47436 (`docs/evidence/p10t8-global-shortcuts.md`, `p10t8-gui-transcript.log` — literal transcript, and `p10t8-*.png`). Menu and confirmations on real Plasma Wayland (`task2-*.png`). Phase 11 Task 2: `yourShortcutsChanged` mirrored by product code in a helper (`virtual`), without polling | Persistence depends on `kglobalacceld` (now KWin, not a standalone binary); all new shortcut evidence is in **virtual** KWin — no repeat on live Plasma with a physical monitor; the raw `KGlobalAccel` API accepted F35 in two components (protection is in `GlobalShortcutManager`, not the daemon); kcm changes **inside the GUI process** and mirroring via `setShortcut` remain `unverified` (Phase 11); dark theme, 150% scale, and arrow/Enter navigation in the menu not exercised; no plugin executed |
| Plugin tools (Phase 6) | Declarative API; `plugin_tool` reuses the parser and the 256 KiB limit | `plugin-tool` validates examples and rejects invalid/oversized manifest; no plugin code is loaded | Duplicate IDs rejected only at discovery (the CLI validates one file); no proof of a native plugin, which would require a new decision |
| Theme and accessibility (Phase 10 Task 9) | `System`/`Light`/`Dark` preference and `org.kde.desktop` style; AT-SPI descriptions on remove buttons | Matrix sampled on live Plasma Wayland with isolated `XDG_CONFIG_HOME`: `BreezeLight`+`System`, `BreezeDark`+`System`, explicit `Light`, and runtime change `System`→`Dark`, with `TextField`/`SpinBox`/`ComboBox`/buttons/dialogs in empty and populated states (`docs/evidence/p10-theme-a11y.md`, `p10t9-*.png`). `qmllint` 0 errors; descriptions and names/states/focus read by AT-SPI in isolated KWin with registryd (`p10t9-a11y-transcript.log`). Phase 11 Task 4: tree read directly with `pyatspi` 1.9.0 in a `dbus-run-session` + `kwin_wayland --virtual --output-count 2`, with isolated AT-SPI socket (`/tmp/opencode/p11-atspi-runtime/at-spi/bus_0`, distinct from `/run/user/1000/at-spi/bus_0`); probe `timeout 60s` exit 0 on the first attempt, `# SUMMARY nodes=193` (**sum of two snapshots**, not simultaneous nodes) with names/descriptions/states/actions, «Remover perfil» and «Remover regra do utilizador» buttons present; confirmation dialog **not exercised** and window «Remover regra» **not reached** (`rules=[]`) (`docs/evidence/p11-atspi.md`, `p11-atspi-tree.log`, `tests/qml/p11_atspi_probe.py`) — **`virtual`** label | Field backgrounds did not change with the palette; historical `Light` bug not reproduced and not claimed fixed; AT-SPI on the live session failed (`worker exited -6`); `Fusion` only a comparison; no pixel diff, real screen reader, translations, or 150% scale; QuickTest: the historical blocker (`i18n`/`workspaceModel`/`settingsModel` without wiring) was overcome in Phase 11 Task 3 — `qml-layout-editor` in CTest, 3 cases, suite **23/23** in dev and release |

- `desktop` and `screen` for each window are optional in the exported format (compatible with old
  exports) and reapplied per window on restore; invalid values fail instead of being ignored.
- Schema 2 adds a `selector` per window. Old layouts (schema 1) are migrated on import and by SQLite
  migration 4; when all rules only have `legacyWindowId`, restore keeps the original direct path.
  Confidence: `Exact`/`High` move; `Weak`/`Probable`/ambiguous block. See
  `docs/decisions/ADR-0006-window-identity.md`.
- Schema 3 (Phase 4) adds `profiles` and `matchRules`; import accepts 1/2/3 and rejects future
  versions. SQLite migration 5 creates `layout_profiles`/`match_rules` with FK only for `workspaces`.
  User rules use exact equality; the `user-rule:<id>` reason is a de facto contract (consumers use
  `startsWith`). See ADR-0008.

## Explicit states

- `Unsupported`: session not Plasma Wayland, KWin < 6, different protocol version, or capability
  missing from the set advertised by the backend.
- `Unavailable`: session/compositor not detected, KWin not responding on D-Bus, script not installed
  or not loaded, agent service not registered.
- `PermissionRequired`: reserved for future capabilities that require consent; KWin does not require
  an extra authorization for the operations above.
- `Failed`: timeout, invalid payload, window disappeared, non-movable window, or compositor error.

## Documented limitations

- The app does not control arbitrary windows outside the KWin script; Wayland does not offer a
  universal API for that.
- Capture stores frame geometry (`frameGeometry`), not full state (minimized, fullscreen, maximized,
  activities, or tiling state).
- Phase 16: capture stores full topology (`displays`) with logical origin; compatibility is strict/
  fail-closed (exact topology, authoritative serial, no name fallback when a serial exists, 1-to-1,
  per-monitor resolution/scale) and restore applies logical-origin delta only when both sides have a
  known origin (legacy without origin keeps absolute coordinates). This is **`unit-tested`**. It
  remains **`unverified`** on two physical monitors, mixed scale, non-empty `outputSerial` on real
  hardware, and dynamic topology/disconnect on a real compositor.
- XWayland windows, transient dialogs, GTK, and Qt apps were not all exercised; the matrix above
  does not claim compatibility for those cases. The matcher excludes transient and non-normal windows
  instead of risking moving them.
- The D-Bus name `org.linuxcontext.Agent` is exclusive per session. Since Phase 3.2, a **second
  instance** calls `org.linuxcontext.App.Raise()`, brings the first window to front, and exits with
  code 0 without registering the agent or showing “Backend indisponível” (ADR-0007). The historical
  capture `p3-light-150-scale.png` shows the behavior **before** that policy; it is not proof of
  restore or of current behavior. KWin may refuse focus change due to focus-stealing prevention: the
  guaranteed effect is signal + `show`/`raise`, not an active window.
- The live probe on 2026-11-27 confirmed registration of `org.linuxcontext.Agent` and the v2 script
  installed at user level, with “Backend kwin-wayland pronto” in the first instance. Phase 16
  updated the contract to `org.linuxcontext.kwin.v3` (logical origin in `listDisplays`); earlier
  versions are rejected without silent downgrade.
- The script may remain loaded in KWin if the agent exits abruptly; in that case it polls
  `NextCommand` with no effect. It can be unloaded with `org.kde.kwin.Scripting.unloadScript`.
- `org.kde.kwin.Scripting.start()` starts all loaded scripts, not just this one.
- There is no telemetry, remote sync, root, or shell commands in the protocol.
- Phase 4: `listDisplays`, profiles, and rules had not been exercised against a real compositor
  **until 2026-11-29**. Task 7 (Phase 9) covered `listDisplays` and profile restore in real KWin, but
  only with **one** physical screen (`eDP-1`, empty serial, scale 1). Task 5 added real inventory
  with **two virtual outputs**, `virtual` label; it does not prove two physical monitors, mixed
  scale, serial matching, GTK/XWayland/transient windows with profiles, or real switching across
  multiple desktops — those cases remain `unverified` (ADR-0008).
- Phase 4 (UX): deleting persistent profiles/rules is wired in the UI and limited to the workspace in
  the call; the **Restaurar este perfil** button was revalidated via AT-SPI on real Wayland in Task 7,
  but the remove buttons and the `userRuleId` field were not. `saveLayoutDraft` was changed to write
  in a single transaction in Phase 9 (Task 1), without deleting omitted items. In the `Light` theme,
  the historical symptom (`task5-editor-light.png`) did not reproduce in Task 6; the global palette is
  declarative protection, with no attributable visual change under `org.kde.desktop` (ADR-0012).
- Phase 5: automatic triggers were exercised with a real SQLite repository, real folders, and real
  timers in C++ tests, and the run list appears in the UI on real Wayland, but **no automatic fire
  was triggered in the compositor** in that phase (`unverified`). `SessionStart` records all active
  automations with valid consent in all workspaces; the UI shows the workspace of each record.
  `FileAppeared` watches the parent folder and filters by file name; if the folder does not exist, it
  becomes `trigger path unavailable` with no watcher.
- Phase 5: `repeat()` accepts only `Completed` runs and always creates a new UUID; drafts are
  rejected as a security decision. Since Phase 9 (migration 7, ADR-0012), runs saved with persisted
  origin are repeatable after engine restart: the current automation and consent are re-read from the
  DB (`unit-tested`). Legacy history without recorded origin remains rejected. `setDesktop` still has
  no desktop/workspace backend and fails explicitly after confirmation. Orphan condition IDs in
  legacy records are rejected on re-save (no cleanup migration), the consent warning is inaccurate
  for a new automation, and `consentValid()` does a SQLite read on the UI thread. See ADR-0009 and
  ADR-0012.

## Evidence levels (do not confuse)

The four names below are the ones defined in
`docs/decisions/ADR-0007-instance-and-hardening.md` and must be used in any report.

| Level | What it is | What it proves | What it **does not** prove |
|---|---|---|---|
| `unit-tested` | C++/Qt Test with a fake backend and simulated compositor (`ctest`: 16/16 in Phase 4, 17/17 in Phase 5, 19/19 in Phase 6, **21/21** in dev and release in Phase 7, **22/22** in dev in Phase 10 Task 6, **23/23** in dev and release in Phase 11 with `qml-layout-editor`) | Contracts, validation, all-or-nothing behavior, global matching, `Raise()`, D-Bus UID/limit, `0600`, missing monitor by serial/name, migrations 5/6, schemas 3/4, `listDisplays`, compatibility, profile restore, automations (engine, triggers, consent, permissions, repetition), shortcuts/CLI (persistence, conflict by seam, D-Bus dispatch, and manifest limit) and, in Phase 7, IPC framing and field mapping against a fake `QLocalServer` server | Real compositor behavior; in particular automatic triggers and `Weak`/`Probable`/ambiguous cases were not run in the compositor. `listDisplays` and profile restore **did** gain real evidence on 2026-11-29 (Task 7) on one physical screen; Task 5 added real `listDisplays` with two **virtual** outputs and Task 6 added multi-output profile restore and selector negatives in that same `virtual` label (not `actual compositor verification`); real cross-process shortcut conflict gained `virtual` evidence in Task 8 (no longer only a `unit-tested` seam); **no fake IPC server proves real Sway, Hyprland, or GNOME** |
| `simulated backend` | `tests/js/kwin-restore-atomicity.cjs` with fake `workspace`/`callDBus` and fake D-Bus/launcher/repository adapters in C++ tests | `main.js` logic, adapters, and automation engine/dispatcher logic without a compositor | Real geometry, `output.name`, and D-Bus; `FileAppeared`/`Timer` firing in the compositor |
| `actual compositor verification` | Real KWin 6.8.3: live session with 1 physical screen `eDP-1`. The isolated `--virtual --output-count 2` KWin is real but, since Phase 10, is always labeled **`virtual`** and is not promoted to this level (in Phase 3.2 the Python command source for the two-screen test was simulated and is identified as such); in Phases 4/5, only the **editor UIs** were opened on real Wayland (`task5-*.png`, `p5-automation-*.png`, AT-SPI in Task 4); in Phase 6, only the quick actions menu and confirmations (`task2-*.png`); in Phase 9 Task 7, full cycle with `listDisplays` and profile restore on live, one physical screen (`p7-*.png`, `p7-real-kwin-*.log`) | Real close→reopen→restore cycle (legacy and profile), `listDisplays` in real KWin (`eDP-1`, empty serial, `desktopCount:1`), profile restore by automatic selection and by ID, editor navigation/validation, and automation save/repeat flow, menu opening and dialogs | Two physical monitors, mixed scale, screen numeric order, disconnect, non-empty serial, `Weak`/`Probable`/ambiguity in a real session, active window after `Raise()`, captured “Disposição guardada.” write, UI status labels, and `Timer` reentrancy with interval < 60 s |
| `unverified` | No execution observed in this environment | Nothing: it must not be presented as support | Two physical monitors, mixed scale, non-empty `outputSerial`, dynamic topology, GTK/XWayland/transient windows, real foreign-UID D-Bus caller, Flatpak/CI, profile restore with **two physical monitors** and `Weak`/`Probable` cases in the compositor (ambiguity observed only in virtual KWin), record deletion in the UI, plugins executed, kcm changes observed in real time inside the GUI process (mirroring via `KGlobalAccel` signals was observed in the product-code helper in `virtual`, but GUI internal state was not introspected), mirroring via `org.kde.KGlobalAccel.setShortcut` (no signal on this session's daemon), shortcut confirmation on live Plasma with a physical monitor, menu in dark theme/150% scale and arrow navigation in the menu, and **all real Sway/Hyprland/GNOME sessions** (including any D-Bus observation on GNOME), and AT-SPI on the user's live session (the worker died with `-6` in Phase 10; the isolated socket from Task 4 is `virtual` and does not revalidate the live session) |

**`virtual` label (Phase 10, Task 5):** real KWin 6.8.3 session with `--virtual --output-count 2`,
real v2 script and protocol, but **virtual** screens `Virtual-0`/`Virtual-1`. `listDisplays()`
returned two valid and stable entries across three runs and after a spatial swap, with raw
`PushResult` captured (`docs/evidence/p10-two-output-kwin-virtual.md`,
`docs/evidence/p10-two-output-list-displays.log`). Task 6 added, in the same label, the close→
reopen→restore cycle with two windows on different outputs (auto and by ID), output-order swap, and
selector/compatibility negatives (`docs/evidence/p10t6-two-output-restore-virtual.log`). `virtual`
is only the classification of this two-screen session, not a fifth level: the four names above
remain. The historical observations of `workspace.screens`, `output.name` per window, `move` by name
with coordinates on the other screen, `unavailable` with a missing name, and spatial reorder via
`kscreen-doctor` also belong to this `virtual` class (Phase 3.2,
`docs/evidence/p32-two-output-kwin-virtual.md` and
`docs/evidence/p32-two-outputs-final-geometry.log`; the reorder was repeated in Task 5), never to
the `actual compositor verification` level. Task 8 added, in the same `virtual` label, the real
`org.kde.kglobalaccel` daemon (KWin 46378/46676/46761/46921), conflict with an independent process,
persistence after daemon restart, and shortcut confirmation in the real app with AT-SPI
(`docs/evidence/p10t8-global-shortcuts.md`). None of this proves a non-empty serial, mixed scale,
or two physical monitors.

**`virtual` label (Phase 11, Task 2):** in an isolated `dbus-run-session` with KWin 6.8.3
`--virtual --output-count 2` (PID 8482, socket `p11-kwin`), the product `GlobalShortcutManager`
compiled in a helper (`docs/evidence/p11-shortcut-probe.cpp`) registered `Ctrl+Alt+Shift+F33` and
received `yourShortcutsChanged` when an **independent** D-Bus connection called
`org.kde.KGlobalAccel.setForeignShortcut` with F35 and then with an empty keys list; it emitted
`shortcutChanged`/`contextsChanged` in both cases
(`docs/evidence/p11-shortcut-external-change.md`). This covers the product code used by the GUI,
**not** the GUI process internal state (PID 9434): that sub-claim remains `unverified`.
`org.kde.KGlobalAccel.setShortcut` changed the value in the daemon but emitted no signal in this
session, so mirroring via that method is also `unverified`. None of this is a physical monitor or
`actual compositor verification`.

**`virtual` label (Phase 11, Task 4):** in an isolated `dbus-run-session` with KWin 6.8.3
`--virtual --output-count 2` (socket `p11-atspi-kwin`), `at-spi-bus-launcher --launch-immediately`
created `unix:path=/tmp/opencode/p11-atspi-runtime/at-spi/bus_0`, distinct from the user session
socket `/run/user/1000/at-spi/bus_0`. With `at-spi2-registryd` on the same bus, the
`tests/qml/p11_atspi_probe.py` script read the isolated app's tree via `pyatspi` (`timeout 60s`,
exit 0, one attempt, `# SUMMARY nodes=193` = sum of two snapshots), including the «Remover perfil»
and «Remover regra do utilizador» buttons with descriptions and states
(`docs/evidence/p11-atspi.md`, `p11-atspi-tree.log`). There was no `-6` worker and no retry. This
is not a physical monitor, does not prove AT-SPI on the live session, and is not
`actual compositor verification`.

**Phase 11, Task 5 — real hardware (2026-11-30):** `kscreen-doctor -o` and `wayland-info` in the
user session show **one** physical output `eDP-1`, `1920x1080@60.05`, `Scale: 1`, `Built-in Screen`
(`docs/evidence/p11-hardware.md`, with the raw outputs). This is the only new case with
`actual compositor verification` level, and only for this output: no virtual output was created in
Task 5 and `Virtual-0`/`Virtual-1` from earlier phases remain `virtual`. Two physical monitors,
mixed scale, non-empty `outputSerial`, and dynamic topology remain `unverified`/`blocked`.

**Phase 11, Task 3 — QuickTest:** `qml-layout-editor` (`tests/qml/tst_layout_editor.cpp`) runs in
CTest with a real `WorkspaceListModel` over a temporary SQLite and context properties provided
before `create()`; 3 cases, suite **23/23** in dev and release. `unit-tested`/`virtual` level
(with `offscreen`), no pixel diff and no `actual compositor verification`.

**Remote CI (observed fact):** runs `https://github.com/NyaPuma/linux-context/actions/runs/46283717225`
and `https://github.com/NyaPuma/linux-context/actions/runs/46306674576` finished `success` with
19/19 steps, but they predate Phase 11; the CI for the current code on this branch **did not run**.
The four levels above remain — `virtual` is a session label, not a fifth level.

**Not `actual compositor verification`:** the Phase 6 startup smoke (`timeout -s TERM 8s`, empty
output, exit 124) proves only absence of runtime errors. In Task 8, the `org.kde.kglobalaccel`
daemon is the virtual KWin itself and persistence/conflict/confirmation were exercised with it
(`p10t8-*.log`, `p10t8-*.png`), but the label remains **`virtual`**: there was no repeat on live
Plasma with a physical screen. The `kglobalacceld` name does not exist as a standalone binary on
this machine.

- Phase 17 (ADR-0017): `resourceClass` fallback when `desktopFileName` is missing/unusable,
  with a known `desktopFileName` conflict blocking fallback and `UserMatchRule` promotion.
  No SQLite migration or JSON/export schema bump (fields already persisted). `unit-tested` in
  matcher, `ActivationService`, and `WindowStartupTracker`; real GTK/XWayland validation without
  `desktopFileName` in KWin Wayland remains `unverified`.

The installed `kwin-mcp` MCP does not expose `output_count` in `session_start` (the parameter is
ignored); the two screens were obtained with `kwin_wayland --virtual --output-count 2` and connected
via `session_connect` (using the socket's absolute path when it is not under `/run/user/1000/`).
Task 5 repeated the inventory with two outputs in that kind of session and classified it as
`virtual`. No result is presented as proof of physical monitors.