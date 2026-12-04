# Phase 10, Task 5 — `listDisplays()` in a virtual KWin session with two outputs

Date: 2026-11-29, 17:43–17:45 UTC. Branch `phase10-integration`, HEAD `4ff8949`.
Compositor: KWin 6.8.3 (native Wayland, `--virtual`), Qt 6.12.1.
**Label for this evidence: `virtual`.** The compositor and the v2 script are real, but both outputs
are virtual. This **is not** `actual compositor verification` and it does not prove two physical
monitors. The four evidence levels remain the ones defined in ADR-0007.

## 1. Reproducible environment

All artifacts stayed in `/tmp/opencode/`; nothing was written to the user's XDG dirs and no other
windows were closed, moved, or resized.

```bash
mkdir -p -m 700 /tmp/opencode/p10-runtime /tmp/opencode/p10-config \
                /tmp/opencode/p10-data /tmp/opencode/p10-evidence

dbus-run-session -- bash -c '
  echo "$DBUS_SESSION_BUS_ADDRESS" > /tmp/opencode/p10-dbus
  echo $$ > /tmp/opencode/p10-kwin.pid
  XDG_RUNTIME_DIR=/tmp/opencode/p10-runtime \
  XDG_CONFIG_HOME=/tmp/opencode/p10-config \
  XDG_DATA_HOME=/tmp/opencode/p10-data \
  exec kwin_wayland --virtual --output-count 2 --width 1280 --height 800 \
       --socket p10-kwin --no-lockscreen > /tmp/opencode/p10-kwin.log 2>&1
'
```

- KWin PID: **37404** (`/tmp/opencode/p10-kwin.pid`); `dbus-run-session` PID: 37395.
- Bus: `unix:path=/tmp/dbus-oADVQcOtAE,guid=<guid omitted>` (read from
  `/tmp/opencode/p10-dbus`; the guid is specific to this run).
- Socket: `/tmp/opencode/p10-runtime/p10-kwin`.

`WAYLAND_DISPLAY=p10-kwin XDG_RUNTIME_DIR=/tmp/opencode/p10-runtime wayland-info -i wl_output`
showed exactly two outputs:

```text
interface: 'wl_output', version: 4, name: 64
	name: Virtual-0
	x: 0, y: 0, scale: 1,
	mode: width: 1280 px, height: 800 px, refresh: 60.000 Hz, flags: current
interface: 'wl_output', version: 4, name: 65
	name: Virtual-1
	x: 1280, y: 0, scale: 1,
	mode: width: 1280 px, height: 800 px, refresh: 60.000 Hz, flags: current
```

Connection to `kwin-mcp` (I did not use `session_start`: the `output_count` parameter is not
exposed):

```text
session_connect({
  dbus_address: <contents of /tmp/opencode/p10-dbus>,
  wayland_display: "/tmp/opencode/p10-runtime/p10-kwin",
  enable_accessibility: true,
  keep_screenshots: true
})
```

Operational note: `wayland_display: "p10-kwin"` failed with
`Cannot reach Wayland display (p10-kwin): ... '/run/user/1000/p10-kwin'`; the MCP only finds a
socket outside the default runtime dir if it receives the **absolute path**.

## 2. `listDisplays()` in the real backend

The CTest binary `build/dev/bin/tst_window_protocol` was run inside the same bus, with the real v2
protocol and the v2 script installed at
`/tmp/opencode/p10-data/kwin/scripts/linux-context/contents/code/main.js`:

```bash
env DBUS_SESSION_BUS_ADDRESS="unix:path=/tmp/dbus-oADVQcOtAE,guid=<guid>" \
    XDG_RUNTIME_DIR=/tmp/opencode/p10-runtime \
    XDG_CONFIG_HOME=/tmp/opencode/p10-config \
    XDG_DATA_HOME=/tmp/opencode/p10-data \
    XDG_CURRENT_DESKTOP=KDE XDG_SESSION_TYPE=wayland WAYLAND_DISPLAY=p10-kwin \
    LINUXCONTEXT_LIVE_KWIN=1 LINUXCONTEXT_LIVE_DISPLAY_COUNT=2 \
    build/dev/bin/tst_window_protocol \
    liveListDisplaysReturnsNonInventedInventory -vs
```

Three runs (two before and one after the spatial swap described in §4) ended with
`PASS`, `Totals: 3 passed, 0 failed`, with the same inventory:

```text
QINFO : live KWin displays: 0 2 "ok"
QINFO : display "Virtual-0" "" 1280 800 1 1
QINFO : display "Virtual-1" "" 1280 800 1 1
```

`dbus-monitor --session` captured the raw script reply (`PushResult` on
`org.linuxcontext.Agent1`) — the command and result, with no invented data:

```text
command: {"command":"listDisplays","id":"ac88dfae-2699-4c16-9fd7-e5921db4f560","payload":{"desktop":-1,"screen":-1,"targets":[]},"protocol":"org.linuxcontext.kwin.v2","version":2}
result:  {"protocol":"org.linuxcontext.kwin.v2","version":2,"id":"ac88dfae-2699-4c16-9fd7-e5921db4f560","status":"ok","message":"","windows":[],"displays":[{"name":"Virtual-0","serialNumber":"","width":1280,"height":800,"scale":1,"desktopCount":1},{"name":"Virtual-1","serialNumber":"","width":1280,"height":800,"scale":1,"desktopCount":1}],"missingWindows":[],"immutableWindows":[],"unavailableMonitors":[]}
```

Observed inventory (raw id `ac88dfae-…`, D-Bus timestamp `1795974225.390775` =
2026-11-29T17:43:45Z):

| name | serialNumber | width×height | scale | desktopCount |
|---|---|---|---:|---:|
| `Virtual-0` | `""` (empty) | 1280×800 | 1 | 1 |
| `Virtual-1` | `""` (empty) | 1280×800 | 1 | 1 |

The `list` call right after returned `"displays":[]` — the inventory is not invented by commands
that do not ask for it. The test also cross-checked `listWindows`: every non-empty window
`outputName` must exist in the inventory; there was no failure.

Full output is in `p10-two-output-list-displays.log` (`listDisplays` and `list` D-Bus
commands/results, the three test runs, `kscreen-doctor`, and `wayland-info` after the swap).

## 3. Real app in the same session

```text
kwin-mcp launch_app({
  command: "<worktree>/build/dev/bin/linux-context",
  env: { XDG_DATA_HOME: "/tmp/opencode/p10-data",
         XDG_CONFIG_HOME: "/tmp/opencode/p10-config",
         XDG_RUNTIME_DIR: "/tmp/opencode/p10-runtime",
         XDG_CURRENT_DESKTOP: "KDE", XDG_SESSION_TYPE: "wayland",
         WAYLAND_DISPLAY: "p10-kwin" }
})
```

PID 37567, window `{278a320b-8681-4b7a-be5e-929e03d18a74}`. The screenshot
`p10-two-output-backend-ready.png` shows
`Compositor capabilities: kwin-wayland backend ready` on a 2560×800 workspace (`screenshot2`, full
coverage). The app AT-SPI tree was not opened in this session (see "Not verified"); backend state
was confirmed by the real screenshot.

## 4. Requested checks

- **Two entries, none invented:** `wayland-info` and `listDisplays` agree on two outputs; unique
  names, positive `width`/`height`/`scale`/`desktopCount`, `serialNumber` empty on both (the API
  exists, the virtual backend does not fill it in). No number, name, or serial was filled with a
  fallback value.
- **Names stable in the session:** the three runs returned `Virtual-0` and `Virtual-1`, with the
  same values, including after the spatial swap.
- **Array order is not identity:** the test uses `name`/`serialNumber` and only then the index as a
  fallback (`resolveOutputIndex`, `outputResolutionPrefersIdentityThenIndex` case in
  `tst_window_protocol.cpp`: with `screen=1` and `outputName="eDP-1"` it resolves to index 0). In
  the real session, `kscreen-doctor output.Virtual-0.position.1280,0
  output.Virtual-1.position.0,0` swapped positions — `wayland-info` then showed `Virtual-0` at
  (1280,0) and `Virtual-1` at (0,0) — and the inventory kept the same names and values. The numeric
  index did not change in this observation; name-over-index precedence is proven by the unit test
  and by earlier real `move`-by-`outputName` evidence (`p32-two-outputs-final-geometry.log`).
- **No promotion:** the session is labeled `virtual`. Nothing here promotes `Weak`/`Probable`,
  serial matching (serial is empty), mixed scale, or two physical monitors.

## 5. Cleanup

`session_stop` shut down the MCP, the launched app was stopped by PID (`kill -TERM 37567`), and
the isolated KWin and `dbus-run-session` were stopped by PID (`37404`, `37395`).
`/tmp/opencode/p10-runtime` was left with no socket; the user's Wayland session (`wayland-1`, KWin
1636/1657) was not touched.

## 6. Not verified

Two physical monitors, non-empty `outputSerial`, mixed scale, numeric screen-order change,
disconnect/reconnect, profile restore with **two physical outputs**, and the app AT-SPI tree **in
this session (Task 5)**. Backend state was checked by screenshot, not AT-SPI. None of these cases
is presented as supported. Profile restore with two **virtual** outputs was checked later, labeled
`virtual`, in sections 7 and 8 (`docs/evidence/p10t6-two-output-restore-virtual.log`); it remains
`unverified` with two physical monitors.

## 7. Phase 10, Task 6 — multi-output restore (label: `virtual`)

Date: 2026-11-29, 17:54–18:06 UTC; HEAD `2fc8f92`; **no code changes**.
Isolated compositor `kwin_wayland --virtual --output-count 2` (PID 38561, bus
`unix:path=/tmp/dbus-JHAZE7Nx2P,…`, absolute socket
`/tmp/opencode/p10t6-runtime/p10t6-kwin`), `Virtual-0` at (0,0) and `Virtual-1` at (1280,0), both
1280×800, scale 1. Real app PID 39077, isolated XDG dirs in `/tmp/opencode/p10t6-*`. The AT-SPI
tree only became available after starting `at-spi2-registryd` on the isolated bus (PID 39046) and
launching the app with `QT_ACCESSIBILITY=1`/`QT_LINUX_ACCESSIBILITY_ALWAYS_ON=1`; `enable_accessibility`
from `session_connect` alone was not enough.

### 7.1 Capture and restore (two outputs)

- Context `P10'Teste'Duas'Saidas` created through the UI. Konsole PID 39129, window
  `{ea0b059d-…}`, ended up at (80,80) 740×560 on `Virtual-0`; Dolphin PID 39130, window
  `{7942c5e0-…}`, ended up at (1360,180) 760×520 on `Virtual-1`. The raw `PushResult` for capture
  confirms `outputName` per window (`Virtual-0`/`Virtual-1`).
- App state after **Capture windows**: `Layout saved: 3 window(s) [backend: supported] Profile saved: Virtual-0.` Profile
  `90e19ffa-2e1d-4364-bfbb-176ad9c1ca32`, `output_key=Virtual-0`, `output_serial=""`,
  1280×800, 100%, `is_default=1`, with three rules: Konsole (`Virtual-0`, x=80,y=80),
  Dolphin (`Virtual-1`, x=1360,y=180), and the app itself (`Virtual-0`, x=100,y=26).
- Closed **only** PIDs 39129/39130 with `kill -TERM`; `window_geometry` showed only the app
  window. Relaunched: Konsole PID 39306 window `{f651671f-…}` and Dolphin PID 39307 window
  `{f2e36c49-…}` (new IDs/PIDs). They were placed on the **wrong** outputs (Konsole x=1400 on
  `Virtual-1`, Dolphin x=200 on `Virtual-0`).
- **Automatic restore** (`Repor janelas`): `Layout restored: 3 window(s) [backend: supported]`;
  Konsole went back to (80,80) on `Virtual-0` and Dolphin to (1360,180) on `Virtual-1`. Raw v2
  command `fce9b6e1-…` with `outputName` per target.
- **Explicit restore by ID** (`Restore this profile` in the editor, profile above): after swapping
  positions again, same success label and same geometry/output; command `2ba7e0b3-…`. Both restore
  commands carry `outputName`/`outputSerial` for **each rule**, not the profile identity.
- **Output order swapped** with `kscreen-doctor` (`Virtual-0` moved to (1280,0) and `Virtual-1` to
  (0,0)): `Repor janelas` still succeeded; Konsole ended up at (1360,80) in `Virtual-0`'s region
  and Dolphin at (80,180) in `Virtual-1`'s region — proof of name-based resolution, not index.
  Command `9c3b7a0a-…` kept the same `outputName` values. Output positions were restored at the
  end.

### 7.2 Negative cases

| Case | How it was exercised | Observed result |
|---|---|---|
| Missing selector (live) | Dolphin PID 39307 closed; Konsole placed at (1400,120) | After 20 s: `Falha ao repor janelas: tempo esgotado (20000 ms): janelas em falta: org.kde.dolphin (p10t6-data — dolphin) (Aplicação em falta: org.kde.dolphin)`. Konsole **did not** move — all-or-nothing. |
| Ambiguous selector (live) | Second Konsole PID 39741 with identical title | After 20 s: `Falha ao repor janelas: tempo esgotado (20000 ms): janelas em falta: org.kde.konsole (…) (Correspondência ambígua: …)`. No window moved. |
| Missing output (live) | Profile `output_key` edited to `Virtual9` and saved in the isolated SQLite DB | `Falha ao repor janelas: nenhum perfil compatível ('Virtual-0': saída Virtual9 ausente)`; geometry unchanged. |
| Incompatible resolution (live) | `width=1000` in the profile | `… resolução/escala da saída Virtual-0 diferentes do perfil`; geometry unchanged. |
| Incompatible scale (live) | `scale_percent=125` in the profile | Same resolution/scale reason; geometry unchanged. |
| Timeout (live) | the two selector cases above | Explicit failure with timeout and missing selector; nothing moved. |
| Explicit cancellation, rule with missing monitor, `Weak`/`Probable`, structural ambiguity | not exercised in the session | `unit-tested`: `cancelWhileWaitingClearsReasonAndProgress`, `cancelStopsSequence`, `reentrantRestoreDoesNotReportPreviousCancellation`, `ruleWithMissingMonitorRefusesRestore`, `weakAndProbableMatchesDoNotMoveWindows`, `weakAndProbableEdgesAreNeverPromoted`, `weakAndProbableAreNeverPromotedByUserRules`, `ambiguousMatchIsRejectedWithoutMovingWindows`. |

The profile was restored to its original values (SQLite confirmed: `output_key=Virtual-0`,
1280×800, 100%, rules unchanged) and one last `Repor janelas` succeeded with all three windows back
at the captured geometry.

### 7.3 Decision about multi-output profile identity

The suspected defect **only reproduced in the assignment**: capture saved the profile with the
first rule's identity (`Virtual-0`) even though it contained rules for both outputs. **It did not
block correct restore**: automatic and by-ID restores moved windows to the correct named outputs,
including after the order swap, and the raw v2 commands use each rule's identity. Per design
decision 5, **no code was changed** and no regression test was added. Remaining limitation: with a
missing output or different per-output resolution, compatibility fails closed based on the profile
identity; that was not observed as a restore failure in this session, and two physical
monitors/mixed scale remain `unverified`.

Artifacts: `p10t6-two-output-restore-virtual.log` (raw D-Bus, PIDs, profile),
`p10t6-virtual-baseline.png`, `p10t6-virtual-captured.png`,
`p10t6-virtual-after-close.png`, `p10t6-virtual-relaunched-wrong.png`,
`p10t6-virtual-after-restore-by-id.png`, `p10t6-virtual-after-order-swap.png`,
`p10t6-virtual-final-auto-restore.png`. Cleanup: `session_stop`, launched app PIDs stopped by PID,
isolated `at-spi2-registryd` and isolated KWin stopped, socket removed; the user's Wayland session
was not touched. Nothing here is `actual compositor verification`: the label is **`virtual`**.

## 8. Fix round 1 — raw observation after each restore and negatives (2026-11-29, `virtual`)

Isolated session repeated (`p10t6r2-*`: KWin PID 40667, bus
`unix:path=/tmp/dbus-c07CTlwIbR,…`, socket `/tmp/opencode/p10t6r2-runtime/p10t6r2-kwin`,
`Virtual-0` (0,0) and `Virtual-1` (1280,0), 1280×800, scale 1). All raw commands and outputs —
`window_geometry`, AT-SPI, SQLite, and `dbus-monitor` — are at the end of
`docs/evidence/p10t6-two-output-restore-virtual.log`; final screenshot:
`p10t6r2-final-virtual.png`. Baseline `window_geometry({})` = `windows: []`.

- Profile `2959b2e5-834c-4d40-8f21-f3b31a9689dc` (`output_key=Virtual-0`, Konsole rules
  `Virtual-0` (80,80), Dolphin `Virtual-1` (1360,180), app `Virtual-0` (100,26)).
- **Automatic restore:** command v2 `7c7a86d1-…`; AT-SPI
  `Layout restored: 3 window(s) [backend: supported]`; `window_geometry` returned Konsole
  `{208b701b-…}` (80,80) 740×560 and Dolphin `{7581b9a2-…}` (1360,180) 760×520. A raw `capture`
  right after (`a348009e-…`) confirmed the **same** IDs, PIDs 40995/40996, x/y/w/h, and
  `outputName` `Virtual-0`/`Virtual-1`.
- **Restore by ID** (`Restore this profile`): command `d5f133db-…`; same label and geometry; raw
  `capture` `44d507df-…` again showed the same IDs/PIDs/geometry/outputName.
- **Order swapped** (`kscreen-doctor`): command `7321ac85-…`; Konsole (1360,80) in `Virtual-0`,
  Dolphin (80,180) in `Virtual-1`; raw `capture` `e22a6e4f-…` confirmed `outputName` per rule. This
  is positive identity verification, **not** a failure.
- **Negative cases with exact captured text:** missing selector (Dolphin 40996 terminated)
  `Falha ao repor janelas: tempo esgotado (20000 ms): janelas em falta: org.kde.dolphin
  (p10t6r2-data — dolphin) (Aplicação em falta: org.kde.dolphin)`; ambiguity (two new Konsoles, no
  legacy ID) `… (Correspondência ambígua: org.kde.konsole (phase10-integration : fish — konsole))`;
  `output_key=Virtual9` → `nenhum perfil compatível ('Virtual-0': saída Virtual9 ausente)`;
  `width=1000` and `scale_percent=125` → `nenhum perfil compatível ('Virtual-0': resolução/escala da
  saída Virtual-0 diferentes do perfil)`. In every case, the before/after geometry was identical and
  no new `restore` command was emitted. The ambiguity **did not** reproduce while the original
  Konsole's legacy ID was still present (the restore ran); so two new Konsoles were launched to
  exercise it.
- **Limitation of the missing-output negative:** editing `output_key` changes identity at the
  **profile** level, not the per-rule `outputName` identities. This case does not exercise the
  suspected defect in `activation_service.cpp` and **is not** used to justify the no-code-change
  decision: that decision rests on successful restores (including the order swap) and raw v2
  commands carrying `outputName` per rule.
- **Reconciliation:** the `windowAdded` events at x=270/x=260 are the initial positions KWin gave on
  relaunch; the swapped positions (x=1400/x=200) were later explicit `window_set_geometry` actions,
  both with `observed` recorded. In the old log, the `x=45`/`x=8` values were an artifact of a
  temporary profile edit during negatives, not the captured geometry; in this rerun the rules always
  stayed at x=80/1360/100 (checked in SQLite after each edit). The extra ID in the old log was the
  second Konsole from the ambiguity case (and/or the relaunched Dolphin); in this rerun all IDs/PIDs
  are mapped in the log.
- Explicit cancellation, `Weak`/`Probable`, and a missing monitor in a rule remain only
  `unit-tested`. Evidence level for this section: **`virtual`**, never `actual compositor
  verification`; two physical monitors and mixed scale remain `unverified`.
