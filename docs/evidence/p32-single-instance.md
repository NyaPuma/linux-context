# Live evidence — single instance, `Raise()`, and script unload

- Date/time: 2026-11-27 17:27 UTC.
- Session: native Plasma Wayland (`XDG_SESSION_TYPE=wayland`, `WAYLAND_DISPLAY=wayland-1`),
  `kwin_wayland --version` → `kwin 6.8.3`.
- Binary: `build/dev/bin/linux-context` from this worktree, branch `phase32-real-validation`.
- Isolation: `XDG_DATA_HOME`, `XDG_CONFIG_HOME`, `XDG_STATE_HOME`, and `XDG_CACHE_HOME` pointed to
  `/tmp/opencode/lc-single-evidence/`. No user data or configuration was changed.
- Level: `actual compositor verification` (real live session). `raiseRequested` emission and the
  QML handler are covered by `unit-tested`; this capture does not instrument QML.

## 1. Guard and interface registration

```text
$ busctl --user list | grep -i linuxcontext
org.linuxcontext.Agent  47170 linux-context puma :1.863 user@1000.service -       -
org.linuxcontext.App    47170 linux-context puma :1.863 user@1000.service -       -

$ busctl --user status org.linuxcontext.App   (extract)
PID=47170
UID=1000
Comm=linux-context
Exe=/home/puma/.local/share/opencode/worktree/c6eb2c/phase32-real-validation/build/dev/bin/linux-context
UniqueName=:1.863

$ busctl --user status org.linuxcontext.Agent   (extract)
PID=47170
UID=1000
Comm=linux-context
UniqueName=:1.863

$ busctl --user introspect org.linuxcontext.App /linuxcontext/app
NAME                                TYPE      SIGNATURE RESULT/VALUE FLAGS
org.freedesktop.DBus.Introspectable interface -         -            -
.Introspect                         method    -         s            -
org.freedesktop.DBus.Peer           interface -         -            -
.GetMachineId                       method    -         s            -
.Ping                               method    -         -            -
org.freedesktop.DBus.Properties     interface -         -            -
.Get                                method    ss        v            -
.GetAll                             method    s         a{sv}        -
.Set                                method    ssv       -            -
.PropertiesChanged                  signal    sa{sv}as  -            -
org.linuxcontext.App1               interface -         -            -
.Raise                              method    -         -            -
```

Both names belong to the same PID/connection: the first instance registered the agent **after**
taking `org.linuxcontext.App` exclusively.

## 2. Second instance and `Raise()`

```text
$ env XDG_DATA_HOME=... build/dev/bin/linux-context
exit=0
$ cat second.log
(empty)

$ busctl --user status org.linuxcontext.App   (extract)
PID=47170
UniqueName=:1.863

$ busctl --user status org.linuxcontext.Agent  (extract)
PID=47170
UniqueName=:1.863

$ busctl --user call org.linuxcontext.App /linuxcontext/app org.linuxcontext.App1 Raise
(no output; exit 0)
```

The second instance exited with code 0, with no log and without changing the service owners: it
did not register a new `org.linuxcontext.Agent` and it did not show “Backend unavailable”.
`Raise()` was accepted by the bus. The active window change is **not** claimed (KWin focus policy;
ADR-0007 §1.4).

## 3. Clean shutdown and unload through the loaded path

`dbus-monitor --session "type=method_call,member='unloadScript'"` was started before closing the
app window with `Alt+F4` (graceful shutdown, `aboutToQuit`):

```text
method call time=1795800452.879192 sender=:1.873 -> destination=:1.6 serial=8 path=/Scripting; interface=org.kde.kwin.Scripting; member=unloadScript
   string "/tmp/kwin-mcp-script-76y_24b4/script.js"
method call time=1795800458.697452 sender=:1.863 -> destination=org.kde.KWin serial=246 path=/Scripting; interface=org.kde.kwin.Scripting; member=unloadScript
   string "/tmp/opencode/lc-single-evidence/data/kwin/scripts/linux-context/contents/code/main.js"

$ busctl --user call org.kde.KWin /Scripting org.kde.kwin.Scripting isScriptLoaded s \
    /tmp/opencode/lc-single-evidence/data/kwin/scripts/linux-context/contents/code/main.js
b false

$ busctl --user call org.kde.KWin /Scripting org.kde.kwin.Scripting isScriptLoaded s linux-context
b false

$ busctl --user list | grep -i linuxcontext
(none)

$ cat first.log
(empty)
```

The app's connection (`:1.863`) unloaded **only** the full path it had loaded itself. The
`unloadScript` for `/tmp/kwin-mcp-script-*/script.js` came from another connection (`:1.873`), from
the kwin-mcp harness, and was not caused by the app. The short name `linux-context` never appears
as an `unloadScript` argument.

## Limits of this capture

- No real foreign-UID caller was exercised; `Raise()` does not check UID by explicit decision
  (ADR-0007 §1.6): the effect is only `show`/`raise` of the app's own window.
- `SIGTERM`/crash was not repeated here; the script may stay loaded in those paths, as documented
  in ADR-0007 and `docs/SECURITY_AUDIT.md`.
- Confirmation of the QML handler and the `raiseRequested` signal comes from the C++ tests, not
  from this transcript.
