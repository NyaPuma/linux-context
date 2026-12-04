# Phase 3.2 — KWin virtual session with two outputs (real evidence)

Date: 2026-11-27. Compositor: KWin 6.8.3, Qt 6.12.1, Plasma Wayland.

## How the session was set up

The `kwin-mcp` MCP installed in this environment **does not expose** `output_count` in
`session_start` (see the tool's real signature). A call to
`session_start({output_count: 2, isolate_home: true})` was accepted, but the parameter was silently
ignored: `wayland_info(filter="wl_output")` returned only **one** global and the screenshot
reported `origin (0,0); size 1920x1080`.

To get two real outputs, an isolated KWin session was started outside the MCP with:

```text
kwin_wayland --virtual --no-lockscreen --output-count 2 --width 1280 --height 800 --socket lc-2out
```

inside its own `dbus-run-session`, then connected to the MCP with
`session_connect({dbus_address: ..., wayland_display: "/tmp/opencode/kwin2out/runtime/lc-2out"})`.
This is a **real** KWin instance, but the outputs are **virtual** — not two physical monitors.

## Compositor observation (real, not simulated)

`wayland-info -i wl_output` inside the session:

```text
interface: 'wl_output', version: 4, name: 64
	name: Virtual-0
	description: Virtual-0
	x: 0, y: 0, scale: 1,
	mode: width: 1280 px, height: 800 px, refresh: 60.000 Hz, flags: current
interface: 'wl_output', version: 4, name: 65
	name: Virtual-1
	description: Virtual-1
	x: 1280, y: 0, scale: 1,
	mode: width: 1280 px, height: 800 px, refresh: 60.000 Hz, flags: current
```

MCP `screenshot`: `Coordinate space: logical; origin (0, 0); size 2560x800;
backend screenshot2; coverage full`.

A temporary KWin observation script (`linux-context-output-probe`, logging only with
`console.log`, no window operations) was loaded with
`org.kde.kwin.Scripting.loadScript` + `start`; real output in `journalctl --user`:

```text
kwin_wayland[40899]: LCOUTPUTPROBE count=2 :: index=0 name=Virtual-0 serial= geometry=0,0 1280x800 || index=1 name=Virtual-1 serial= geometry=1280,0 1280x800
```

Conclusions: `workspace.screens.length === 2`; `output.name` is `Virtual-0`/`Virtual-1`;
`output.serialNumber` is **empty** in the virtual backend (the API exists, but the value is not
filled in); the per-output geometry is contiguous on the X axis, with no mixed scale.

## App inside the same session

`launch_app` with `XDG_CURRENT_DESKTOP=KDE` and `XDG_SESSION_TYPE=wayland` (PID 41003):

- `org.linuxcontext.Agent` and `org.linuxcontext.App` were registered on the session bus;
- `org.kde.kwin.Scripting.isScriptLoaded` returned `true` for
  `$XDG_DATA_HOME/kwin/scripts/linux-context/contents/code/main.js`;
- the `p32-two-outputs-backend-ready.png` screenshot shows
  “Compositor capabilities: kwin-wayland backend ready”.

This confirms startup and backend loading **in a real KWin session with two virtual outputs**. It
does not yet prove restore by monitor identity, mixed scale, output reordering, or physical
disconnect.

## Commands on the real v2 script (simulated command source)

To exercise the **real KWin v2 script** without the app, the D-Bus agent was replaced by a Python
client (`p32-two-outputs-mock-agent.py`) that only forwards commands and prints `PushResult`. The
compositor, script, and windows are real. Two Konsole windows were placed, one on each output:
`p32-two-outputs-windows-both.png`.

`list` (full result in `p32-two-outputs-script-results.log`) returned:

```text
id={fb5e78ab…} x=1400,y=100 700x500 screen=1 outputName=Virtual-1 outputSerial=""
id={d91bf033…} x=100,y=100 700x500  screen=0 outputName=Virtual-0 outputSerial=""
```

`move` with `outputName="Virtual-DOES-NOT-EXIST"` returned
`status=unavailable`, `unavailableMonitors=["Virtual-DOES-NOT-EXIST"]`, without moving any
windows — the same behavior already covered by unit tests, observed here in the compositor.

`move` with `outputName="Virtual-0"` and coordinates `x=1400,y=100` — inside Virtual-1 — returned
`status=ok`; real `window_geometry` confirmed the window at `(120,100 640x420)` on screen 0, and
the script's final `list` reported `screen=0, outputName="Virtual-0"`. The name, not the
coordinates, decided the screen. The `serialNumber` field is empty on both virtual outputs, so
resolution by **serial** could not be checked in this session (it remains covered only by unit
tests). Replay with timestamps, screen geometry, and full `window_geometry` output:
`p32-two-outputs-final-geometry.log`.

**Spatial** reordering was exercised in the same isolated session, with no system changes:
`kscreen-doctor output.Virtual-0.position.1280,0
output.Virtual-1.position.0,0` swapped the positions (`wayland-info` then showed `Virtual-0` at
(1280,0) and `Virtual-1` at (0,0); the observation script also confirmed the geometries). A new
name-based `move` with coordinates inside the other output still respected
`outputName="Virtual-0"`. The numeric `screen` index did not change, so changing numeric screen
order is still unverified. The commands tried without success and their exact messages are in the
same log.

Not exercised: numeric screen-order changes, mixed scale, disconnect/reconnect, a full app restore
from a layout with screen identity, and physical monitors.
