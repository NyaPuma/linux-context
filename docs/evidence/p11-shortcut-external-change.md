# Evidence — Phase 11, Task 2: external KGlobalAccel shortcut change mirrored at runtime

- Date: 2026-11-30. Worktree `phase11-hardware-api`, HEAD `3faa3be` (Task 1 already committed).
- **No product code changes in this task.** The observer is a versioned helper
  (`p11-shortcut-probe.cpp` + `p11-probe/CMakeLists.txt`) that **compiles the product's
  `src/application/global_shortcut_manager.cpp`**, with the same component name
  (`Linux Context`) and the same connections to the `yourShortcutGotChanged`/`yourShortcutsChanged`
  signals from Task 1. No new product dependencies and no polling were introduced.
- **Explicit level: `virtual`** — isolated `dbus-run-session`, real KWin 6.8.3 with
  `--virtual --output-count 2`, `org.kde.kglobalaccel` provided by that KWin. **Not** a physical
  monitor, not `actual compositor verification`, and it does not promote hardware. The four ADR-0007
  levels remain unchanged.
- No real user shortcut was read or changed: all traffic ran on the isolated bus with its own
  `XDG_CONFIG_HOME`/`XDG_DATA_HOME`/`XDG_RUNTIME_DIR`/`HOME`. The isolated `kglobalshortcutsrc`
  file is versioned as `p11t2-kglobalshortcutsrc.txt`.

## 1. Isolated session (commands and raw outputs)

```sh
kwin_wayland --version
  -> kwin 6.8.3
cat /tmp/opencode/p11t2/bus
  -> unix:path=/tmp/dbus-NOz3CpTFXT,guid=c7364d0d45952e5f6d2044666b0d627f
cat /tmp/opencode/p11t2/kwin.pid
  -> 8482
```

Observed PIDs: `dbus-daemon` **8477**, `kwin_wayland` **8482** (owner of
`org.kde.kglobalaccel`, `busctl --user list`), `dbus-monitor` **8911**, probe **9223**,
real app **9434**, external `gdbus` caller with unique names `:1.46`, `:1.51`, `:1.53`,
`:1.55` (independent connections; OS PIDs for those calls were not recorded in the observed pairs
— OS PID **9402** belongs to a later call with no active observer).

Launcher used (`/tmp/opencode/p11t2/run-session.sh`):

```sh
dbus-run-session -- bash -c '
  printf "%s\n" "$DBUS_SESSION_BUS_ADDRESS" > /tmp/opencode/p11t2/bus
  export HOME=/tmp/opencode/p11t2/home
  export XDG_CONFIG_HOME=/tmp/opencode/p11t2/config
  export XDG_DATA_HOME=/tmp/opencode/p11t2/data
  export XDG_CACHE_HOME=/tmp/opencode/p11t2/cache
  export XDG_STATE_HOME=/tmp/opencode/p11t2/state
  export XDG_RUNTIME_DIR=/tmp/opencode/p11t2/runtime
  export QT_QPA_PLATFORM=offscreen
  kwin_wayland --virtual --output-count 2 --width 1280 --height 800 \
      --socket p11-kwin --no-lockscreen > /tmp/opencode/p11t2/logs/kwin.log 2>&1 &
  echo $! > /tmp/opencode/p11t2/kwin.pid
  wait'
```

`allComponents` on the isolated bus, before any app registration:

```text
qdbus6 --literal org.kde.kglobalaccel /kglobalaccel org.kde.KGlobalAccel.allComponents
[Argument: ao {[ObjectPath: /component/org_kde_dolphin_desktop], [ObjectPath: /component/org_kde_kcalc_desktop], [ObjectPath: /component/org_kde_krunner_desktop], [ObjectPath: /component/systemsettings_desktop], [ObjectPath: /component/org_kde_konsole_desktop], [ObjectPath: /component/org_kde_kscreen_desktop], [ObjectPath: /component/org_kde_plasma_emojier_desktop], [ObjectPath: /component/org_kde_screenreader_desktop], [ObjectPath: /component/org_kde_touchpadshortcuts_desktop], [ObjectPath: /component/org_kde_plasma_systemmonitor_desktop], [ObjectPath: /component/org_kde_spectacle_desktop], [ObjectPath: /component/kwin], [ObjectPath: /component/KDE_Keyboard_Layout_Switcher]}]
```

The listed components come from `.desktop` files installed on this machine; **none were changed**.
After the helper registered, `/component/Linux_Context` appeared.

## 2. Probe helper — build recipe

```sh
# From the worktree root (the helper CMakeLists already uses relative paths):
cmake -S docs/evidence/p11-probe -B /tmp/opencode/p11t2/probe-build -G Ninja \
      -DCMAKE_BUILD_TYPE=Debug
cmake --build /tmp/opencode/p11t2/probe-build
# -> /tmp/opencode/p11t2/probe-build/p11-shortcut-probe
```

The `CMakeLists.txt` uses `find_package(ECM 6.0)`, `Qt6::Core/Gui/DBus`, `KF6::GlobalAccel/Config`,
and compiles the product `.cpp` from `../../../src/application/`. `CMAKE_CXX_STANDARD` is 20 and
`CMAKE_AUTOMOC` is on. No new dependencies.

Modes: `keycode <seq>` prints the Qt code; `watch <id> <seq> <ms> [componentName]` registers the key
with the product `GlobalShortcutManager`, prints `shortcutChanged`/`contextsChanged` signals, and
exits after `ms`.

Recon note: `Ctrl+Alt+Shift+F40` (suggested in the brief) is not a valid Qt key in this version —
the helper returned `keys=33554431` (`Key_unknown` with modifiers) for F36..F40. The valid, free
keys `Ctrl+Alt+Shift+F33` (`251658320`) and `Ctrl+Alt+Shift+F35` (`251658322`) were used;
`isGlobalShortcutAvailable` returned `true` for both before registration.

## 3. Throwaway key registration by product code

```sh
env DBUS_SESSION_BUS_ADDRESS=$(cat /tmp/opencode/p11t2/bus) \
    HOME=/tmp/opencode/p11t2/home XDG_CONFIG_HOME=/tmp/opencode/p11t2/config \
    XDG_DATA_HOME=/tmp/opencode/p11t2/data XDG_RUNTIME_DIR=/tmp/opencode/p11t2/runtime \
    QT_QPA_PLATFORM=offscreen \
    /tmp/opencode/p11t2/probe-build/p11-shortcut-probe watch \
      ws-p11t2-r3 'Ctrl+Alt+Shift+F33' 180000 'Linux Context'
```

D-Bus component: `Linux Context`, path `/component/Linux_Context`.
Full action id (4 fields, from `allActionsForComponent`):
`['Linux Context','linux-context-workspace-ws-p11t2-r3','Linux Context','ws-p11t2-r3']`;
action unique name: `linux-context-workspace-ws-p11t2-r3`.

Raw registration output (`docs/evidence/p11t2-probe.log`, lines 1-4):

```text
SIGNAL contextsChanged pid=9223
SIGNAL shortcutChanged id=ws-p11t2-r3 seq='Ctrl+Alt+Shift+F33' pid=9223
SIGNAL contextsChanged pid=9223
PROBE pid=9223 component=Linux Context id=ws-p11t2-r3 requested=Ctrl+Alt+Shift+F33 keycode=251658320 setShortcut=true readback='Ctrl+Alt+Shift+F33' error=''
```

D-Bus read-back ("before"):

```text
gdbus call --session --dest org.kde.kglobalaccel -o /kglobalaccel \
  -m org.kde.KGlobalAccel.shortcut \
  "['Linux Context','linux-context-workspace-ws-p11t2-r3','Linux Context','ws-p11t2-r3']"
([251658320],)
```

`qdbus6 --literal ... shortcut 'Linux Context' 'linux-context-workspace-...'` is not enough for
this read-back: it returned `Invalid number of parameters`; with two or three fields it returned
`(@ai [],)` because the daemon requires the 4-field action id. `gdbus` with an explicit signature
was used for all reads/writes below.

## 4. Change by an independent process and observed mirror

Raw monitor active during the whole exercise:

```sh
DBUS_SESSION_BUS_ADDRESS=$(cat /tmp/opencode/p11t2/bus) \
  dbus-monitor --session "interface='org.kde.KGlobalAccel'" \
  > /tmp/opencode/p11t2/logs/dbus-signals.log 2>&1
```

### 4a. `org.kde.KGlobalAccel.setShortcut` — partial result, no notification

Discarded attempt with `flags=0` (`Autoloading`, KF6 enum default) on action **`ws-p11t2-r1`**, not
on `$ID` (= `ws-p11t2-r3`). The raw monitor confirms the target (`p11t2-dbus-signals.log`,
lines 87-97):

```text
method call time=1796039637.184347 sender=:1.30 -> destination=org.kde.kglobalaccel serial=3 path=/kglobalaccel; interface=org.kde.KGlobalAccel; member=setShortcut
   array [
      string "Linux Context"
      string "linux-context-workspace-ws-p11t2-r1"
      string "Linux Context"
      string "ws-p11t2-r1"
   ]
   array [
      int32 251658322
   ]
   uint32 0
```

Observed command and reply:

```text
2026-11-30T11:53:57Z
gdbus call --session --dest org.kde.kglobalaccel -o /kglobalaccel \
  -m org.kde.KGlobalAccel.setShortcut \
  "['Linux Context','linux-context-workspace-ws-p11t2-r1','Linux Context','ws-p11t2-r1']" \
  "[251658322]" 0
([251658321],)
```

`([251658321],)` is the **old key for `ws-p11t2-r1`** (F34), not the cache for `ws-p11t2-r3`
(F33, `251658320`). The daemon returned the value stored in config instead of accepting the new
keys, and there was no `yourShortcutsChanged`. With `flags=4` (`NoAutoloading`), now on `$ID` =
`ws-p11t2-r3`:

```text
2026-11-30T11:55:52Z
gdbus call --session --dest org.kde.kglobalaccel -o /kglobalaccel \
  -m org.kde.KGlobalAccel.setShortcut "$ID" "[251658322]" 4
([251658322],)
rc=0
gdbus call ... org.kde.KGlobalAccel.shortcut "$ID"
([251658322],)
```

The daemon value changed (F33 → F35), but **no `yourShortcutsChanged`/`yourShortcutGotChanged`
signal was emitted in this call** and the probe log stayed unchanged — no mirror. Level for this
sub-check: **`unverified`** for mirroring through `setShortcut`; the daemon value is `virtual`
(observed). This does not claim that `setShortcut` mirrors.

(There was also a discarded attempt with F34 already held by the same component's `ws-p11t2-r1`
action: the product rejected it with `Essa sequência está ocupada por outra aplicação.`; that
action and the test action `ws-p11t2-r2` were cleaned up before the valid exercise.
`docs/evidence/p11t2-failed-attempts.log`.)

### 4b. `org.kde.KGlobalAccel.setForeignShortcut` — mirror observed

Call from an independent process (unique name `:1.53`) to a key different from the cache.

State immediately before: `setShortcut` with `flags=4` had left the daemon at F35, but an earlier
call from `:1.51` (`setForeignShortcut ... "[251658320]"`,
`p11t2-dbus-signals.log` line 257; `yourShortcutsChanged` with serial **195**, line 267) put the
key back to **F33**. The D-Bus read-back right after returned `([251658320],)` and `dbus-monitor`
recorded `int32 251658320` in that signal. Since F33 was also the helper's cached value, that reset
was **not** expected to produce `shortcutChanged` and it did not — so the call below changes to
F35, which is different from the cache.

```text
2026-11-30T11:57:12Z
gdbus call --session --dest org.kde.kglobalaccel -o /kglobalaccel \
  -m org.kde.KGlobalAccel.setForeignShortcut "$ID" "[251658322]"
()
rc=0
gdbus call ... org.kde.KGlobalAccel.shortcut "$ID"
([251658322],)
```

Raw signal on the bus (`docs/evidence/p11t2-dbus-signals.log`, lines 291-317):

```text
method call time=1796039832.282804 sender=:1.53 -> destination=org.kde.kglobalaccel serial=3 path=/kglobalaccel; interface=org.kde.KGlobalAccel; member=setForeignShortcut
   array [
      string "Linux Context"
      string "linux-context-workspace-ws-p11t2-r3"
      string "Linux Context"
      string "ws-p11t2-r3"
   ]
   array [
      int32 251658322
   ]
signal time=1796039832.283220 sender=:1.0 -> destination=(null destination) serial=200 path=/kglobalaccel; interface=org.kde.KGlobalAccel; member=yourShortcutsChanged
   array [
      string "Linux Context"
      string "linux-context-workspace-ws-p11t2-r3"
      string "Linux Context"
      string "ws-p11t2-r3"
   ]
   array [
      struct {
         array [
            int32 251658322
            int32 0
            int32 0
            int32 0
         ]
      }
   ]
```

Product code reaction at the same time (`docs/evidence/p11t2-probe.log`, lines 5-6):

```text
SIGNAL shortcutChanged id=ws-p11t2-r3 seq='Ctrl+Alt+Shift+F35' pid=9223
SIGNAL contextsChanged pid=9223
```

So: an independent D-Bus connection changed the value in the daemon; the app's
`GlobalShortcutManager` received `yourShortcutsChanged`, re-read the stored value (F35), and
emitted `shortcutChanged` and `contextsChanged` **with no polling and no write-back to
KGlobalAccel**.

### 4c. Key cleanup (empty list) — mirror to `""`

```text
2026-11-30T11:57:12Z
gdbus call --session --dest org.kde.kglobalaccel -o /kglobalaccel \
  -m org.kde.KGlobalAccel.setForeignShortcut "$ID" "[]"
()
rc=0
gdbus call ... org.kde.KGlobalAccel.shortcut "$ID"
(@ai [],)
```

Raw signal (`p11t2-dbus-signals.log`, lines 325-342) with `yourShortcutsChanged` and an empty key
array. Product reaction (`p11t2-probe.log`, lines 7-8):

```text
SIGNAL shortcutChanged id=ws-p11t2-r3 seq='' pid=9223
SIGNAL contextsChanged pid=9223
```

The isolated `kglobalshortcutsrc` ended with
`linux-context-workspace-ws-p11t2-r3=none,none,ws-p11t2-r3`, which matches the cleanup.

## 5. Real app — isolated startup and observation limit

```sh
env DBUS_SESSION_BUS_ADDRESS=$(cat /tmp/opencode/p11t2/bus) \
    HOME=/tmp/opencode/p11t2/home XDG_CONFIG_HOME=/tmp/opencode/p11t2/config \
    XDG_DATA_HOME=/tmp/opencode/p11t2/data XDG_CACHE_HOME=/tmp/opencode/p11t2/cache \
    XDG_STATE_HOME=/tmp/opencode/p11t2/state XDG_RUNTIME_DIR=/tmp/opencode/p11t2/runtime \
    QT_QPA_PLATFORM=offscreen \
    sh -c 'echo "APP_PID=$$"; exec timeout -s TERM 8s \
      /home/puma/.local/share/opencode/worktree/c6eb2c/phase11-hardware-api/build/dev/bin/linux-context'
```

Full output (`docs/evidence/p11t2-app-launch.log`): `APP_PID=9434`, no other lines;
`app_rc=124` (stopped by `timeout`, same pattern as earlier smokes). The real app was launched
with the same isolated XDG dirs, **after** the D-Bus exercise and **without** its own registered
shortcuts, so it would not compete for the `Linux Context` component with the observer.

**Honest limit:** the *GUI process* internal state was not introspected (no `gdb`, reliable AT-SPI,
or app state D-Bus); the observable channel was the product `GlobalShortcutManager` compiled into
the helper, which is exactly the class used by the GUI and emits the same signals. The claim "the
GUI process 9434 mirrored the change" is **`unverified`**; the claim "the product code used by the
GUI mirrored the change, with real D-Bus signals" is **`virtual`**.

## 6. Level matrix for this task

| Check | Level | Limit |
|---|---|---|
| `dbus-run-session` + KWin 6.8.3 `--virtual --output-count 2`, bus and PIDs recorded, `allComponents` read | `virtual` | Real compositor, virtual screens; not a physical monitor |
| F33 registration by product `GlobalShortcutManager`, D-Bus read-back `[251658320]` | `virtual` | Throwaway config and action id; helper, not the GUI process |
| `setShortcut`: `flags=0` returned the old key for `ws-p11t2-r1`; `flags=4` changed `ws-p11t2-r3` value in the daemon but emitted no signal and no mirror | `virtual` for the value; **`unverified`** for the mirror | No mirror is claimed for this method |
| `setForeignShortcut` from an independent connection → F35, raw `yourShortcutsChanged`, product `shortcutChanged(F35)` + `contextsChanged` | `virtual` | No polling; observed in the helper, not the GUI |
| `setForeignShortcut` with an empty list → `shortcutChanged("")` + `contextsChanged` | `virtual` | Same as above |
| Internal state of GUI process 9434 | **`unverified`** | No reliable introspection channel in the isolated session |
| Two physical monitors, mixed scale, serial, dynamic topology | **`unverified`** | Nothing here promotes hardware |

## 7. Versioned artifacts

- `p11-shortcut-probe.cpp` and `p11-probe/CMakeLists.txt` — helper and build recipe.
- `p11t2-external-change.log` — raw transcript (`tee`) of external calls, read-backs, and probe
  outputs (88 lines).
- `p11t2-probe.log` — full product observer output (8 lines).
- `p11t2-dbus-signals.log` — `dbus-monitor` filtered to `org.kde.KGlobalAccel` (409 lines), with
  **five** `yourShortcutsChanged` signals (serials **195, 200, 205, 211, and 216**). The two mirror
  claims are based on serial **200** (F35, §4b) and **205** (empty list, §4c); serial 195 is the
  reset back to F33 with the same value as the cache, and serials 211/216 are calls after the
  observer's `setInactive` (`1796039915.790335`, line 350), with no active observer.
- `p11t2-failed-attempts.log` — discarded attempt with an already-taken key.
- `p11t2-app-launch.log` — real app launch with isolated XDG dirs.
- `p11t2-kglobalshortcutsrc.txt` — final isolated KGlobalAccel config.

Cleanup: only processes launched in this session were stopped; throwaway actions `ws-p11t2-r1` and
`ws-p11t2-r2` were removed/cleaned on the isolated bus, and `ws-p11t2-r3` ended up with no key. The
user's pre-existing windows were not closed, moved, or resized.
