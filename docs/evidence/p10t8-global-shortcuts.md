# Evidence — Phase 10, Task 8: real global shortcuts and safe activation

- Date: 2026-11-29. HEAD `89dfd03` (`docs: add raw automation trigger evidence`).
- **No product code changes.** The harness used in the run lived in
  `/tmp/opencode/p10t8-harness/`, but its sources and CMake were copied to
  `docs/evidence/p10t8-harness/` for independent reproduction; it links to the real code in
  `src/application/global_shortcut_manager.cpp`.
- Every evidence session used `dbus-run-session` with isolated
  `XDG_CONFIG_HOME`/`XDG_DATA_HOME`/`XDG_RUNTIME_DIR`/`HOME`. An initial diagnostic probe ran once
  on the real bus by mistake; the `linux-context-workspace-ws-debug` action and the `probeA`
  component were removed right away (`manager_probe remove ws-debug`, `cleanUp` on
  `/component/probeA`). **The claim that no real user shortcut was changed is `unverified`**: there
  is no "before" dump; only the "after" state in `docs/evidence/p10t8-real-bus-after.txt`, which
  shows five pre-existing `Linux Context` actions still intact and no `probeA`/`ws-debug` entry.
- Labels: `virtual` = **real** KWin 6.8.3 (`kwin_wayland --virtual`), with `org.kde.kglobalaccel`
  provided by the KWin process itself, but with virtual screens. This is not a physical monitor and
  is not promoted to `actual compositor verification`. The four ADR-0007 levels remain unchanged.

## Environment and base commands

```text
kwin_wayland --version                       -> kwin 6.8.3
busctl --user list | grep org.kde.kglobalaccel
  -> org.kde.kglobalaccel  46378/46676/46761/46921  kwin_wayland  (PID depends on the session)
```

Isolated sessions:

| Session | Bus | KWin PID | Purpose |
|---|---|---:|---|
| `p10t8b` | `unix:path=/tmp/dbus-KDH7I15xwh,guid=4b6ec4ff25be8e159dbaaccf6b0c7772` | **46378** | test with daemon + raw conflict |
| `p10t8c` | `unix:path=/tmp/dbus-bbJnD4F5ns,guid=d40a850814ebb02fd73af4716b0c77af` | **46676** and, after restart, **46761** | product-level conflict, duplicate, persistence |
| `p10t8gui` | `unix:path=/tmp/dbus-BDq5mNQplb,guid=c74ce0ab8dc1251205c08a786b0c77e8` | **46921** | real app + AT-SPI + confirmation |

Startup command (example for session `p10t8c`, reproducible):

```sh
dbus-run-session -- bash -c '
  printf "%s\n" "$DBUS_SESSION_BUS_ADDRESS" > /tmp/opencode/p10t8c/bus
  export HOME=/tmp/opencode/p10t8c/home XDG_CONFIG_HOME=/tmp/opencode/p10t8c/config \
         XDG_DATA_HOME=/tmp/opencode/p10t8c/data XDG_RUNTIME_DIR=/tmp/opencode/p10t8c/runtime \
         QT_QPA_PLATFORM=offscreen
  kwin_wayland --virtual --output-count 1 --width 1280 --height 800 \
      --socket p10t8c-kwin --no-lockscreen > /tmp/opencode/p10t8c/logs/kwin-1.log 2>&1 &
  echo $! > /tmp/opencode/p10t8c/kwin.pid
  wait'
```

External harness (CMake, `find_package(ECM)`, `KF6::GlobalAccel`); exact copies of the sources
used are in `docs/evidence/p10t8-harness/{CMakeLists.txt,ga_probe.cpp,manager_probe.cpp}`. The
`CMakeLists.txt` points to the absolute worktree path used in the run; to reproduce in another
checkout, edit that path before `cmake -S/-B`:

- `ga_probe <component> <sequence> <ms>` — `QApplication`, `QAction`, raw registration with
  `KGlobalAccel::setShortcut`, prints PID, component, `keyCode`, `availableBefore`,
  `setShortcut`, `stored`, `availableAfter`; holds the key for `ms`.
- `manager_probe <set|read|clear|remove|dup> <id> [seq] [id2]` — compiles the product's
  `global_shortcut_manager.cpp`, with `QCoreApplication::setApplicationName("Linux Context")`, to
  exercise the real app limit. The first harness version used `QCoreApplication` and
  `Ctrl+Alt+Shift+F36/F37`; that caused a *segfault* in the `QAction` constructor and invalid Qt
  sequences. Both were fixed in the harness (not in the product) before any result was recorded.

## 1. Registration, read-back, idempotency, and D-Bus dispatch with a real daemon

```sh
dbus-monitor --session 'interface=org.kde.kglobalaccel.Component,member=invokeShortcut' \
  > /tmp/opencode/p10t8b/logs/dbus-test-invoke.log 2>&1 &
MON=$!
QT_QPA_PLATFORM=offscreen build/dev/bin/tst_global_shortcuts -v2 \
  > /tmp/opencode/p10t8b/logs/test-live.log 2>&1
```

Full output in `docs/evidence/p10t8-live-shortcuts-test.log` and
`docs/evidence/p10t8-live-invoke-dbus.log`. Literal excerpts:

```text
INFO   : GlobalShortcutsTest::dbusDispatchRequestsActivation() entering
INFO   : ... QVERIFY(manager.setShortcut(id, sequence(31)))
INFO   : ... QVERIFY(manager.setShortcut(id, sequence(31)))      <- idempotent re-registration
INFO   : ... QVERIFY(component.isValid())
INFO   : ... QVERIFY(invoked.isValid())
INFO   : ... QCOMPARE(activationSpy.takeFirst().at(0).toString(), id)
PASS   : GlobalShortcutsTest::dbusDispatchRequestsActivation()
PASS   : GlobalShortcutsTest::restoredShortcutPersistsWithoutConflict()
Totals: 13 passed, 0 failed, 0 skipped, 0 blacklisted, 64ms
```

```text
method call time=1795979123.760433 sender=:1.7 -> destination=org.kde.kglobalaccel
  path=/component/tst_global_shortcuts; interface=org.kde.kglobalaccel.Component;
  member=invokeShortcut
   string "linux-context-workspace-tst-4f1ab00e-60bf-4843-a777-ab004f9329c6"
```

- D-Bus component: `tst_global_shortcuts` (`QTEST_MAIN` does not change `applicationName`; the
  value comes from the executable name). Path: `/component/tst_global_shortcuts`.
- Sequence: `Ctrl+Alt+Shift+F31`. Unique workspace ID for that run:
  `tst-4f1ab00e-60bf-4843-a777-ab004f9329c6`. The `invokeShortcut` call reached the correct ID,
  without activating any other context. The persistence test uses `Ctrl+Alt+Shift+F32`.
- Level: **`unit-tested` with a real daemon**, not a test with `QSKIP`: `0 skipped`. The daemon is
  the virtual KWin from the isolated session — labeled `virtual`, not a physical monitor.

## 2. Real conflict between independent processes (F35)

### 2a. Raw `KGlobalAccel` — honest observation

Two independent processes, with different components, registered the same sequence
`Ctrl+Alt+Shift+F35` on the same real daemon:

```text
PROBE pid=46450 component=lctx-probe-holder seq=Ctrl+Alt+Shift+F35 keyCode=251658322
availableBefore=1
setShortcut=1 stored=[Ctrl+Alt+Shift+F35] availableAfter=0
...
PROBE pid=46478 component=lctx-probe-contender seq=Ctrl+Alt+Shift+F35 keyCode=251658322
availableBefore=0                       <- availability was detected
setShortcut=1 stored=[Ctrl+Alt+Shift+F35] availableAfter=0   <- raw API still accepted it
```

`docs/evidence/p10t8-cross-process-raw.log` contains the `allShortcutInfos` for both components
(both with the key) and a `dbus-monitor` capture for `yourShortcutGotChanged` that **did not catch
a signal in the short monitored window** — that does not prove the daemon never emits that signal.
The copy of the isolated file `docs/evidence/p10t8b-kglobalshortcutsrc.txt` shows both entries with
F35 (`[lctx-probe-holder]` and `[lctx-probe-contender]`); that copy was not in the original session
log and was added in this fix round. **Conclusion:** the raw `KGlobalAccel` API does not reject
saving a key already taken by another component; only `isGlobalShortcutAvailable()` reports it as
taken. This is daemon behavior, **not** a product defect reproduced here — the app never calls
`setShortcut` without that check. (`Too few parameters for signature.` in the log comes from a bad
`globalShortcutsByKey` call in the harness; the evidence uses `allShortcutInfos`.)

### 2b. Product limit — conflict rejected

With the external process (PID **46728**, component `lctx-probe-holder`) holding F35:

```text
MANAGER pid=46737 component=Linux Context mode=set id=ws-p10t8-conflict seq=Ctrl+Alt+Shift+F35
setShortcut=false readback= error=Essa sequência está ocupada por outra aplicação.
MANAGER pid=46740 component=Linux Context mode=read id=ws-p10t8-conflict seq=
readback= error=
```

The isolated `kglobalshortcutsrc` recorded
`linux-context-workspace-ws-p10t8-conflict=none,none,ws-p10t8-conflict`
(`docs/evidence/p10t8-kglobalshortcutsrc-final.txt`). Level: **`virtual`** (real daemon, real
product code, real independent process, virtual screen — never promoted to
`actual compositor verification`), plus the `unit-tested` `externalConflictRejected()` case in the
suite.

## 3. Internal duplicate, cleanup, and persistence after daemon restart

Session `p10t8c`, KWin PID **46676** and then **46761**; throwaway sequences F33/F29/F30.

```text
MANAGER pid=46745 component=Linux Context mode=dup id=ws-p10t8-a seq=Ctrl+Alt+Shift+F33
first=true duplicate=false secondReadback= error=Essa sequência já está atribuída a outro contexto.
freeSequenceOnSecond=true secondReadback=Ctrl+Alt+Shift+F29 error=

MANAGER pid=46750 ... mode=set id=ws-p10t8-persist seq=Ctrl+Alt+Shift+F30
setShortcut=true readback=Ctrl+Alt+Shift+F30 error=
... (KWin stopped and restarted with the same XDG_CONFIG_HOME) ...
KWIN_2_PID=46761
MANAGER pid=46804 ... mode=read id=ws-p10t8-persist seq=
readback=Ctrl+Alt+Shift+F30 error=
a(ssssssaiai) 4 ... "linux-context-workspace-ws-p10t8-persist" ... 1 251658317 0

MANAGER pid=46819 ... mode=remove id=ws-p10t8-persist seq=
before=Ctrl+Alt+Shift+F30
afterSyncEmpty= ids=
```

Full output: `docs/evidence/p10t8-conflict-persistence.log`; final config:
`docs/evidence/p10t8-kglobalshortcutsrc-final.txt`. Notes:

- A duplicate between two workspaces in the same app was rejected with the app's own message; the
  free F29 sequence was accepted for the second workspace.
- `clearShortcut` and `sync({})` removed the action from the component and the entry from the real
  file; the `remove` case above shows `before=F30` and an empty `afterSyncEmpty`, and the next
  `shortcutNames` call no longer contains the action.
- Restarting the **daemon** (not just the manager) with the same config restored F30 — this is the
  strongest persistence proof in this task. The `restoredShortcutPersistsWithoutConflict()` test
  covers the same-startup variant.
- Level: **`unit-tested` + `virtual`** (real daemon behavior on virtual KWin).

## 4. Confirmation on shortcut activation, with the real app

Session `p10t8gui`: bus `unix:path=/tmp/dbus-BDq5mNQplb,guid=c74ce0ab8dc1251205c08a786b0c77e8`,
KWin PID **46921**, socket `/tmp/opencode/p10t8gui/runtime/p10t8gui-kwin`.

Setup (all isolated):

```sh
BASE=/tmp/opencode/p10t8gui
DB="$BASE/data/Linux Context/Linux Context/linux-context.sqlite3"
# 1) start the app to create the schema; close it; then seed:
sqlite3 "$DB" "INSERT INTO workspaces (id,name,description,created_at) VALUES
  ('ws-p10t8-gui','Atalho Real','workspace isolado para atalho','2026-11-29T19:10:00.000Z');
  INSERT INTO workspaces (id,name,description,created_at) VALUES
  ('ws-p10t8-old','Contexto Antigo','workspace sem entradas, para teste negativo','2026-11-29T19:10:00.000Z');
  INSERT INTO launch_entries (id,workspace_id,desktop_id,path,arguments,working_directory,type,sort_order)
  VALUES ('p10t8-entry','ws-p10t8-gui','org.kde.konsole.desktop','','[]','','application',0);"
printf '[General]\nconfirmBeforeActivate=true\n' > "$BASE/config/linuxcontextrc"
DBUS_SESSION_BUS_ADDRESS=$(cat "$BASE/bus") QT_QPA_PLATFORM=offscreen \
  /tmp/opencode/p10t8-harness/build/manager_probe set ws-p10t8-gui Ctrl+Alt+Shift+F28
```

Registration result: `setShortcut=true readback=Ctrl+Alt+Shift+F28 error=`. The real app
(PID **47314**, launched by `kwin-mcp`, with `QT_ACCESSIBILITY=1` and
`AT_SPI_BUS_ADDRESS=unix:path=/run/user/1000/at-spi/bus_0`) picked up the shortcut at startup;
the AT-SPI tree only became available after starting `/usr/lib/at-spi2-registryd` on the isolated
bus (PID **47246**), as in Phase 9/Task 6. The `busctl` commands, AT-SPI outputs, PIDs, and
`invoke_ui_action` results are transcribed in `docs/evidence/p10t8-gui-transcript.log` (**literal
transcript of observed outputs, not a redirected log**) and are complemented by the three committed
screenshots.

```text
busctl --user call org.kde.kglobalaccel /component/Linux_Context \
  org.kde.kglobalaccel.Component shortcutNames
```

AT-SPI observations (kwin-mcp `find_ui_elements`/`wait_for_element`, after the trigger):

```text
[dialog] "Confirmar acções" @ screen (100, 54, 600x480)  (modal, focused, showing, visible)
[button] "Executar acções" @ screen (548, 482, 134x34) (enabled, actions: Press, Set Focus)
[label]  "Aplicação: Konsole (org.kde.konsole.desktop)" @ screen (118, 123, 564x18)
```

- **Cancel** (`invoke_ui_action` → `Press`) closed the dialog and **did not** launch anything:
  `window_geometry` still showed only the app window. The preference was not bypassed.
- **An action with no entries does not activate another context**: triggering
  `invokeShortcut s linux-context-workspace-ws-p10t8-old` opened the same dialog, but with
  `[label] "Este contexto não tem acções para pré-visualizar."` and
  `[button] "Executar acções"` **without the `enabled` state**. `ws-p10t8-old` **was not an ID
  removed from the DB**: it was a live workspace with no launch entries. Coverage for IDs that are
  actually removed/archived is `syncRemovesMissingAndArchived()` (`unit-tested`), not this trigger.
  Screenshot: `p10t8-stale-id-preview.png`.
- **Confirmation**: a second trigger of the correct ID, then `Press` on “Executar acções”, produced
  `[dialog] "Resultados da activação"`, `[label] "Activação terminada. Cada linha indica
  sucesso ou falha."`, and `[label] "Iniciado: Aplicação iniciada."`, with a new real window
  `{6631da96-58c8-49ef-9f3e-da4b08d01fae}` for `org.kde.konsole` (PID **47436**,
  `XDG_CONFIG_HOME=/tmp/opencode/p10t8gui/config`). Screenshots: `p10t8-confirm-dialog.png` and
  `p10t8-activation-result.png`.
- `linuxcontextrc` contained `confirmBeforeActivate=true`; `Main.qml` was not changed.
- Level: **`virtual`** — real compositor and daemon, real app and real AT-SPI, but a virtual
  screen; never promoted to `actual compositor verification` and not a physical monitor.

Cleanup: only the launched PIDs were stopped (app 47314, Konsole 47436, registryd 47246, KWin
46921) and `session_stop` closed the session. The user's pre-existing windows were not closed,
moved, or resized.

## 5. External change through kcm while the app is running

- `grep` in `src/` finds no connection to `yourShortcutGotChanged`,
  `yourShortcutsChanged`, or `globalShortcutPressed`. The D-Bus interface
  `org.kde.kglobalaccel.Component` exposes those signals, and the daemon exposes
  `setForeignShortcut`/`setForeignShortcutKeys`, but **the app does not listen to them** and does
  not poll.
- No change was made through `systemsettings`/kcm: there is no notification API wired into the
  product, and an external change would not be reflected in the cache until restart or an explicit
  refresh. Design decision 2 was respected.
- Level: **`unverified`**. This is not presented as supported; no polling was added.

## Level matrix for this task

| Check | Level | Limit |
|---|---|---|
| `tst_global_shortcuts` with live `kglobalaccel`, F31/F32, 13/13, `invokeShortcut` to the unique ID | `unit-tested` with a real daemon | Virtual KWin; not a physical monitor |
| Raw `KGlobalAccel` API accepts F35 in two components | `virtual` (daemon observation) | Not a conflict rejection; not a product defect |
| `GlobalShortcutManager` rejects F35 held by an independent process | `virtual` + product code | Throwaway config and sequence |
| Internal duplicate, cleanup, and restore after daemon restart | `virtual` + `unit-tested` | Not exercised with real user shortcuts |
| “Confirm actions” dialog, cancel, action with no entries, and correct activation | `virtual` (real app, AT-SPI, screenshots; output transcript) | Not repeated on live Plasma with a physical screen; removed IDs covered only by `unit-tested` |
| External change through kcm while running | `unverified` | Needs restart/explicit refresh; no polling |

## Versioned artifacts

- `docs/evidence/p10t8-live-shortcuts-test.log` — full `-v2` test output with the daemon.
- `docs/evidence/p10t8-live-invoke-dbus.log` — `dbus-monitor` showing `invokeShortcut`.
- `docs/evidence/p10t8-cross-process-raw.log` — F35 in two independent components.
- `docs/evidence/p10t8-conflict-persistence.log` — product conflict, duplicate, cleanup, and
  persistence after daemon restart (full `p10t8c` session output).
- `docs/evidence/p10t8-kglobalshortcutsrc-final.txt` — final isolated KGlobalAccel config.
- `docs/evidence/p10t8b-kglobalshortcutsrc.txt` — isolated config with both F35 entries.
- `docs/evidence/p10t8-real-bus-after.txt` — the only available dump (after) of the real bus;
  there is no "before", so the no-change claim is `unverified`.
- `docs/evidence/p10t8-gui-transcript.log` — literal transcript of MCP/shell outputs from the GUI
  session, clearly identified as a transcript, not a redirected log.
- `docs/evidence/p10t8-harness/` — harness sources and CMake used (independent reproduction).
- `docs/evidence/p10t8-confirm-dialog.png`, `p10t8-stale-id-preview.png`,
  `p10t8-activation-result.png` — real screenshots from virtual KWin.
