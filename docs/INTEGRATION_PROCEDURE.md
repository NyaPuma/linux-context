# Real integration procedure — close → reopen → restore

This procedure checks the full cycle on a real compositor (Plasma Wayland/KWin 6), with no fake backend. It was run on 2026-11-27 and **repeated on 2026-11-29** (Phase 9, Task 7). The results are in `docs/TESTING.md` and `docs/evidence/p7-real-kwin-*.log`. The repeat run used a single physical screen (`eDP-1`). The two-screen scenario is a separate **virtual** KWin session (§6) and is never promoted to `actual compositor verification`.

## 1. Preparation

```bash
cd <worktree>
cmake --build --preset dev
```

Requirements: a native session (`XDG_SESSION_TYPE=wayland`, `XDG_CURRENT_DESKTOP=KDE`, `WAYLAND_DISPLAY` set), `kwin-mcp` with a **live** session (`session_connect`), AT-SPI enabled (`enable_accessibility=true`), and `dbus-monitor` available. On this machine, `grim` screen captures fail (`compositor doesn't support the screen capture protocol`); use the `kwin-mcp` `screenshot` tool instead (the `screenshot2` backend).

All temporary files from the real run were kept in `/tmp/opencode/`. Set `P32_TMP=/tmp/opencode` before following the steps; the commands below use `$P32_TMP`. Real example: the D-Bus log for cycle C is `$P32_TMP/p32-dbus-cycleC.log`, with the monitor PID in `$P32_TMP/p32-dbus-cycleC.pid`; the auditable record of the final geometry is in `docs/screenshots/p32c-final-geometry.log`.

## 2. Safety rules (required)

1. **Never** close, move, or resize windows that already existed. Before launching anything, record `window_geometry` and compare it at the end.
2. `window_close` is disabled in live sessions. Close **only** the PIDs returned by `launch_app`, with `kill -TERM <pid>`, and confirm with `window_geometry` that the windows are gone. Never use `pkill` on names that may belong to the user's own windows.
3. Keep the app's data separate with its own `XDG_DATA_HOME`/`XDG_CONFIG_HOME`, so you do not touch the user's real contexts. The KWin script is installed in that directory and is still reachable by the compositor.
4. Always end with `session_stop` (in a live session it only disconnects; it does not kill other people's windows).

## 3. Steps

1. **Connect and record the baseline**

   ```
   kwin-mcp session_connect(enable_accessibility=true, keep_screenshots=true)
   kwin-mcp window_geometry({})
   kwin-mcp screenshot({max_edge:1280})
   ```

   Save the IDs, captions, and geometry of every window that already existed.

2. **Launch the app** (PID returned by `launch_app`):

   ```
   kwin-mcp launch_app({
     command: "<worktree>/build/dev/bin/linux-context",
     env: { XDG_DATA_HOME: "/tmp/opencode/lc-integration-data",
            XDG_CONFIG_HOME: "/tmp/opencode/lc-integration-config" }
   })
   ```

   In the "Compositor capabilities" panel, confirm the real label `Backend kwin-wayland pronto`. Since Phase 3.2, a second instance calls `org.linuxcontext.App.Raise()`, brings the first window to the front, and exits with code 0 without registering `org.linuxcontext.Agent`. If you see "Backend indisponível" (or no window is raised), stop and investigate before going on — see ADR-0007.

3. **Create the context with two real apps.** In the UI: "Novo contexto" → name → "Criar"; then "Acções do contexto" → select the context → add two "Aplicação (.desktop)" entries:

   - `org.kde.konsole.desktop`, with "Pasta de trabalho" set to a stable folder;
   - `org.kde.dolphin.desktop`, with the argument set to a stable folder (for example `/tmp/opencode/linux-context-starter`).

   The "Pré-visualização (comandos resolvidos)" box should show `Executável: konsole` and `Executável: dolphin`. Documented alternative when editing forms is blocked by a modal dialog: import a prepared schema 2 JSON file through the app's "Importar" button (never write to the database directly).

4. **Launch the two apps used by the procedure** with `launch_app` and record their PIDs. Wait until the windows show up in `window_geometry`, then give them different, easy-to-check geometries with `window_set_geometry` (for example: Konsole `80,80 740x560`; Dolphin `1000,420 760x520`). Confirm that `observed` matches what you asked for.

5. **Capture the layout**: in the app window, select the context card and press "Capturar janelas". Wait for the label `Disposição guardada: N janela(s) [backend: supported]`. The capture includes **all** visible normal windows, including the ones that already existed — which is why you recorded their IDs and geometry in step 1.

6. **Start watching events before closing anything**:

   ```bash
   nohup dbus-monitor --session > "$P32_TMP/p32-dbus-cycleC.log" 2>&1 & echo $! > "$P32_TMP/p32-dbus-cycleC.pid"
   ```

   Close **only** the two PIDs from step 4 (`kill -TERM`). Confirm with `window_geometry` that only the pre-existing windows plus the app remain, and that the pre-existing windows kept their original IDs and geometry.

7. **Activate the context**: press "Activar contexto" on the card, then "Executar acções" in the "Confirmar acções" box. The app relaunches the entries and, at the end, triggers the layout restore.

8. **Observe and save evidence**:

   - real compositor events: `grep -A2 'member=PushState' "$P32_TMP/p32-dbus-cycleC.log"` — look for `"kind":"windowAdded"` with the new IDs, captions, PIDs, and starting geometry;
   - live windows and final geometry: `window_geometry` (compare with the geometry from step 4);
   - UI state: the label `Disposição reposta: N janela(s) [backend: supported]` or `Falha ao repor janelas: ...` in the AT-SPI tree and in the "Resultados da activação" box;
   - screenshots: `screenshot` before capture, after closing, and after restore.

9. **Success criteria**

   - [x] The KWin D-Bus engine reports `windowAdded` for each relaunched window, with an ID different from the captured ID (proof that it is a new instance).
   - [x] The two apps used by the procedure exist again in `window_geometry`.
   - [x] Final geometry matches the captured geometry (allowing for compositor rounding).
   - [x] The app shows `Disposição reposta: ... [backend: supported]`.
   - [x] No pre-existing window changes ID, caption, or geometry.
   - [x] Screenshots and the D-Bus log are saved together with the commands used.

10. **Failure criteria (be honest)**

   - `Falha ao repor janelas: tempo esgotado ... janelas em falta: ...` — a selector was not matched; nothing is moved (all-or-nothing). Real example: Dolphin's dynamic title changed from `linux-context-starter — Dolphin` to `Pasta Pessoal — Dolphin`.
   - `Correspondência ambígua` — two windows from the same app with the same identity; nothing is moved. This is a safety feature, not a regression.
   - No `windowAdded` in the D-Bus log, or final geometry different from the captured one while the status says success: investigate before calling it a success.

11. **Cleanup**

    ```bash
    kill -TERM <PIDs of the apps launched by the procedure and of the app itself>
    ```

    Confirm that only the baseline windows remain; run `session_stop`; stop `dbus-monitor` (`kill $(cat "$P32_TMP/p32-dbus-cycleC.pid")`). If the app process was killed by a signal, the KWin script may stay loaded (`isScriptLoaded` = true); that does not affect the compositor, and the next launch reuses the script.

## 4. Operational notes from the real run

- Qt Quick dialogs report AT-SPI rectangles that are offset. To click the "Fechar" button in the results box, use the coordinates from the screenshot, not the ones from the AT-SPI tree.
- A file dialog can stay open **behind** the main window and block clicks. Check the AT-SPI tree for `role=dialog` before blaming a button.
- `keyboard_type` produced a leading `/` as `-` in the file dialog. Use `keyboard_type_unicode` with the absolute path.
- The KWin script emitted three `windowAdded` events per window (duplicate connections from earlier script instances). The protocol uses `upsert` by ID, so the result is idempotent.

## 5. Fixes from the 2026-11-29 repeat run (Task 7)

Full repeat run in a **live** session, with the same successful result (evidence in `docs/TESTING.md` and `docs/evidence/p7-real-kwin-*.log`). Three procedure points were made more precise:

1. **Import alternative (step 3):** in a schema 2 JSON file, each entry's `type` field must be `application` — writing `desktop` (the UI label is "Aplicação (.desktop)") produces `Não foi possível pré-visualizar as acções: Acção desconhecida: desktop`. Entry `id` values must also be unique across contexts: reimporting with the same IDs returns `UNIQUE constraint failed: launch_entries.id Não foi possível obter a linha`. Always use isolated XDG directories, as in step 2, so a failed import does not touch real data.
2. **Focus before clicking (steps 5 and 7):** `launch_app` for Konsole/Dolphin leaves those windows in front of the app; a click at the app's coordinates can land on an overlapping window. Call `focus_window` on the `org.linuxcontext.LinuxContext` window before clicking cards. Always confirm the status label through the AT-SPI tree, not just the screenshot — the "Resultados da activação" box can be partly hidden by restored windows.
3. **Profiles (step 8):** a capture with a real `listDisplays` records `Perfil guardado: <output name>.` and creates a profile with the `outputName`/`outputSerial` from the inventory. You do not need to restart the compositor to exercise profile restore: **Repor janelas** (`restoreWorkspaceLayout`, automatic selection) and **Restaurar este perfil** in the editor (`restoreWorkspaceLayoutForProfile`, by ID) both run in the live session itself. The editor button is at the end of the profile rule list; you may need to drag the inner scroll bar until it becomes visible in the AT-SPI tree (`showing`/`visible`). This proves profile restore on **one physical screen**; two physical monitors, mixed scaling, and a non-empty `outputSerial` remain `unverified`.

## 6. `listDisplays()` inventory in a two-output virtual KWin (Phase 10, Task 5)

Reproducible procedure for the **`virtual`** label — never `actual compositor verification`: the compositor and the v2 script are real, but the screens are virtual. Full evidence is in `docs/evidence/p10-two-output-kwin-virtual.md`.

1. **Prepare isolated directories** (mode 700) and start the compositor outside the MCP, because `session_start` does not expose `output_count`:

   ```bash
   mkdir -p -m 700 /tmp/opencode/p10-runtime /tmp/opencode/p10-config /tmp/opencode/p10-data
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

   Confirm with `WAYLAND_DISPLAY=p10-kwin XDG_RUNTIME_DIR=/tmp/opencode/p10-runtime wayland-info -i wl_output`: two entries, `Virtual-0` (0,0) and `Virtual-1` (1280,0), 1280x800, scale 1.

2. **Connect the MCP to the isolated compositor** with `session_connect`, passing the value read from `/tmp/opencode/p10-dbus` and the **absolute path** to the socket `/tmp/opencode/p10-runtime/p10-kwin`. The name `p10-kwin` by itself is looked up in `/run/user/1000/` and fails. Use `enable_accessibility=true` if you need AT-SPI.

3. **Call `listDisplays()` through the real v3 protocol** on the same bus:

   ```bash
   env DBUS_SESSION_BUS_ADDRESS="$(cat /tmp/opencode/p10-dbus)" \
       XDG_RUNTIME_DIR=/tmp/opencode/p10-runtime \
       XDG_CONFIG_HOME=/tmp/opencode/p10-config \
       XDG_DATA_HOME=/tmp/opencode/p10-data \
       XDG_CURRENT_DESKTOP=KDE XDG_SESSION_TYPE=wayland WAYLAND_DISPLAY=p10-kwin \
       LINUXCONTEXT_LIVE_KWIN=1 LINUXCONTEXT_LIVE_DISPLAY_COUNT=2 \
       build/dev/bin/tst_window_protocol \
       liveListDisplaysReturnsNonInventedInventory -vs
   ```

   The test fails if the inventory does not contain two valid, unique entries, if a window `outputName` is not present in the inventory, or if the count differs from `LINUXCONTEXT_LIVE_DISPLAY_COUNT`. To save the raw D-Bus response, start `dbus-monitor --session` on that bus before running the test and filter for `listDisplays`/`PushResult`.

4. **Real app (run):** `launch_app` with `build/dev/bin/linux-context` and the same isolated XDG dirs; confirm in the UI that it shows `Capacidades do compositor: Backend kwin-wayland pronto` and save the screenshot. The window takes up a 2560x800 workspace; no user window is affected.

5. **Stability/identity:** repeat step 3 and, if available, swap the positions with `kscreen-doctor output.Virtual-0.position.1280,0 output.Virtual-1.position.0,0`. The names must remain `Virtual-0`/`Virtual-1`; name-based matching comes before index (`outputName`/`serialNumber` first). Do not infer identity from array order.

6. **Cleanup:** `session_stop`, end only the app and isolated KWin PIDs recorded in steps 1 and 4, and confirm that the socket is gone from the runtime dir.

## 7. Phase 11 — hardware confirmation and isolated evidence (2026-11-30)

Before any multi-output scenario, confirm what is physically present **without creating virtual outputs**:

```bash
echo "$XDG_SESSION_TYPE" "$WAYLAND_DISPLAY"   # -> wayland wayland-1
kscreen-doctor -o
wayland-info
```

On this machine there is **one** physical output: `eDP-1`, `1920x1080@60.05`, `Geometry: 0,0 1920x1080`, `Scale: 1`, described by `wayland-info` as `Built-in Screen`. Raw output and readable blocks are in `docs/evidence/p11-hardware.md` (full files `p11-kscreen-doctor-raw.txt` and `p11-wayland-info-raw.txt`). Two physical monitors, mixed scaling, a non-empty `outputSerial`, and dynamic topology remain `unverified`/`blocked`.

The Phase 11 shortcut and AT-SPI evidence does not change this procedure: it ran in a `dbus-run-session` with KWin `--virtual --output-count 2` and isolated XDG dirs, is `virtual`, and does not revalidate the live session (`docs/evidence/p11-shortcut-external-change.md` and `docs/evidence/p11-atspi.md`). The `session.sh` harness for the AT-SPI exercise was left in `/tmp` and was not versioned; the probe `tests/qml/p11_atspi_probe.py` and the transcripts were.
