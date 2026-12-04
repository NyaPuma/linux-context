# Evidence — Phase 11, Task 4: AT-SPI tree observed with `pyatspi`

- Date: 2026-11-30. Entry HEAD `dbf2ad2` (no product code changes).
- **Label: `virtual`** — real KWin 6.8.3, real AT-SPI, but `kwin_wayland --virtual` with two screens, `Virtual-0` and `Virtual-1`. **No claim is made about AT-SPI in the user's live session.**
- Raw log (probe stdout+stderr, unedited): `docs/evidence/p11-atspi-tree.log`
  (205 lines, 32,625 bytes; `# SUMMARY nodes=193` is the sum of two snapshots — initial and after opening the editor). Versioned script: `tests/qml/p11_atspi_probe.py`.

## Bus check (before any attempt)

On the user's bus (read-only):

```sh
busctl --user list | grep -i a11y
# org.a11y.Bus                2493 at-spi-bus-laun puma :1.31
# org.freedesktop.a11y.Manager 1650 kwin_wayland   puma :1.9
busctl --user call org.a11y.Bus /org/a11y/bus org.a11y.Bus GetAddress
# s "unix:path=/run/user/1000/at-spi/bus_0"
ls -ld /run/user/1000/at-spi/bus_0
# srwxr-xr-x 1 puma puma 0 ... /run/user/1000/at-spi/bus_0
```

Inside the isolated `dbus-run-session`, with `XDG_RUNTIME_DIR=/tmp/opencode/p11-atspi-runtime`
(created with `mkdir -p` and `chmod 700`):

```text
ISOLATED_A11Y_ADDRESS=s "unix:path=/tmp/opencode/p11-atspi-runtime/at-spi/bus_0"
SOCKET=srwxr-xr-x 1 puma puma 0 nov 30 12:47 /tmp/opencode/p11-atspi-runtime/at-spi/bus_0
IS_ENABLED=b true
```

The socket is **different** from the one in the user's session (`/run/user/1000/at-spi/bus_0`), so the builder-check stop condition for `blocked` due to a shared socket **did not apply**. The `org.a11y.Bus`/`at-spi-bus-launcher` from the real session was not stopped, restarted, or changed.

## Commands run (one attempt only; no retry)

A manual harness that was **not versioned** lived at `/tmp/opencode/p11-atspi-attempt1/session.sh` (it stayed in `/tmp`; what is versioned is the probe `tests/qml/p11_atspi_probe.py` and this transcript). It was run once:

```sh
dbus-run-session -- bash /tmp/opencode/p11-atspi-attempt1/session.sh \
  > /tmp/opencode/p11-atspi-attempt1/session.log 2>&1
# exit 0
_inside the harness_
/usr/lib/at-spi-bus-launcher --launch-immediately          # PID 14412
busctl --user set-property org.a11y.Bus /org/a11y/bus org.a11y.Status IsEnabled b true
/usr/lib/at-spi2-registryd                                 # PID 14435
kwin_wayland --virtual --output-count 2 --width 1280 --height 800 \
  --socket p11-atspi-kwin --no-lockscreen                  # PID 14441
build/dev/bin/linux-context                                # PID 14478
timeout 60s python3 tests/qml/p11_atspi_probe.py \
  > docs/evidence/p11-atspi-tree.log 2>&1
# PROBE_EXIT=0
```

Isolated environment: `HOME=/tmp/opencode/p11-atspi-attempt1/home`,
`XDG_CONFIG_HOME=.../config`, `XDG_DATA_HOME=.../data`, `XDG_CACHE_HOME=.../cache`,
`XDG_STATE_HOME=.../state`, `XDG_RUNTIME_DIR=/tmp/opencode/p11-atspi-runtime`,
`XDG_SESSION_TYPE=wayland`, `WAYLAND_DISPLAY=/tmp/opencode/p11-atspi-runtime/p11-atspi-kwin`,
`QT_ACCESSIBILITY=1`, `QT_LINUX_ACCESSIBILITY_ALWAYS_ON=1`, session bus
`unix:path=/tmp/dbus-kh0b9GucgG,guid=5bd63006578f6db362c7c0796b0d7068`.
The isolated SQLite database was seeded with 1 workspace, 1 profile, and 1 user rule
(IDs `p11-atspi-ws`, `p11-atspi-profile`, `p11-atspi-rule`) so the remove buttons would exist in
the tree. `kwin-mcp` was not used; the user's real instance was not closed, raised, or changed
(the single-instance guard uses a different bus).

Stop rule applied: **one attempt**. The probe exited with code 0, with no `-6` worker and no
inaccessible bus, so **there was no retry** and the case was not classified as `blocked`. There was
no status polling and no wait loops outside the script's own startup probe (internal 45 s limit;
the external 60 s `timeout` did not fire).

## What was observed (literal)

The probe connected through `pyatspi` 1.9.0, found the `Linux Context` application (application, 1
child), and printed the full tree with `role`, `name`, `description`, `states`, and `actions`. The
initial tree showed the home page; the only action triggered was `Press` on the app's own
**“Edit layout”** button so the remove buttons would be reachable — no other window was clicked.
After that, the tree contained:

```text
[button] name='Remover perfil'
         description='Remove este perfil e recarrega a lista de perfis.'
         states=['enabled','focusable','sensitive','showing','visible'] actions=['Press','Set Focus']
[button] name='Remover regra do utilizador'
         description='Remove esta regra do utilizador e recarrega a lista de regras.'
         states=['enabled','focusable','sensitive','showing','visible'] actions=['Press','Set Focus']
```

The printed summary was `# SUMMARY nodes=193 targets=2`; **193 is the sum of two snapshots**
(initial tree + tree after opening the editor), not a count of nodes present at the same time —
the script adds up `walk(app)` across both passes. Besides these buttons, the tree records labels,
`text`, `spin button`, `check box`, separators, and scroll bars, all with names/states observed
(see the log). **Confirmation dialog: not exercised in this probe** — no “Remove” button for a
context and no saved remove button was pressed; nothing here claims whether the editor does or
does not open a dialog when removing profiles/rules. The **“Remove rule”** button for a window
rule **was not reached**: the seeded profile had no window rules (`Regras de janela (0)`,
`rules=[]`), while the “Remove user rule” button was present. Modal remove dialogs already have
earlier evidence in `docs/evidence/p10-theme-a11y.md` (section 3, `virtual`), not claimed here.

## Limits and level

- `virtual`: real AT-SPI and real KWin, but virtual screens and isolated data/config; it does not
  prove a physical screen reader, visual focus, theme/scale, or the user's live session.
- `unverified` (unchanged): AT-SPI in the user's live session, where the `kwin-mcp` worker died
  with `-6` in Phase 10. The isolated socket shows that sharing `/run/user/1000/at-spi/bus_0` can
  be avoided in a virtual KWin session; that **does not** revalidate the live session.
- The log is the raw script output; the only transformation was redirecting it to a file. No tree
  was reconstructed from screenshots or from older runs.
