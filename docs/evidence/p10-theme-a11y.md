# Evidence — Phase 10, Task 9: theme, AT-SPI, and QuickTest matrix

- Date: 2026-11-29. Entry HEAD `9a832bf`. One product change only: two
  `Accessible.description` values on the remove buttons in `src/qml/LayoutEditor.qml` (a11y-only).
- No changes to theme, confirmation, or shortcut behavior. The old `Light` theme bug **was not
  reproduced on this machine** and **is not claimed as fixed**.
- The four ADR-0007 levels remain unchanged. Screenshots and transcripts below are real
  observations, with no pixel diff.

## 1. Environment and commands

Live session: `XDG_SESSION_TYPE=wayland`, `WAYLAND_DISPLAY=wayland-1`, KWin 6.8.3, one physical
screen `eDP-1` 1920x1080@100%. `session_connect(enable_accessibility=true,
keep_screenshots=true)` → `launch_app(...)` with isolated `XDG_CONFIG_HOME`/`XDG_DATA_HOME`/`HOME`
under `/tmp/opencode/p10t9/<case>/`; `session_stop` at the end. The user's pre-existing windows
(OpenCode; Chromium at the start) were not closed, moved, or resized. `grim` still has no capture
protocol: images come from the `kwin-mcp` `screenshot2` backend, region `(420,143 1080x748)` in
full resolution.

Setup (isolated schema, never the user's `kdeglobals`):

```sh
BASE=/tmp/opencode/p10t9
printf '[General]\nColorScheme=BreezeLight\n' > "$BASE/<case>/config/kdeglobals"
printf '[General]\ntheme=System\n'            > "$BASE/<case>/config/linuxcontextrc"
# isolated SQLite base with ws-t9 (1 profile with a 61-char name + 1 user rule)
# and ws-t9-empty (no profiles or rules), copied from a throwaway startup.
```

Style: `org.kde.desktop` by default (`src/main.cpp:41-43` sets that style when
`QT_QUICK_CONTROLS_STYLE` is empty); the variable was not set in the
`light-system`/`dark-system`/`explicit-light`/`runtime` cases. Optional comparison with
`QT_QUICK_CONTROLS_STYLE=Fusion` (plugin installed at
`/usr/lib/qt6/qml/QtQuick/Controls/Fusion`).

Launch command (example):

```text
launch_app(command="build/dev/bin/linux-context",
  env={HOME:"/tmp/opencode/p10t9/light-system/home",
       XDG_CONFIG_HOME:"/tmp/opencode/p10t9/light-system/config",
       XDG_DATA_HOME:"/tmp/opencode/p10t9/light-system/data", QT_ACCESSIBILITY:"1"})
```

Navigation: the “Edit layout” button on the workspace card (second pencil) opens
`LayoutEditor.qml`; “Cancel” in the editor goes back to the home page. The preference is read from
`linuxcontextrc` at startup and changed by the **Theme** `ComboBox` in `Preferences.qml`.

## 2. Matrix (real coverage required by the builder check)

| Case | Isolated `kdeglobals` | App preference | Style | Screenshot | What was observed |
|---|---|---|---|---|---|
| BreezeLight + `System` | `BreezeLight` | `System` | `org.kde.desktop` | `p10t9-light-system-populated.png`, `p10t9-light-system-empty.png`, `p10t9-light-system-preferences.png` | Editor with a light background, light `TextField`/`SpinBox` controls, and dark text; the long profile name was readable end-to-end with no clipping; the empty state shows “Add profile”/“Add match rule”; `Preferences` shows three `ComboBox` controls (`System`, `Comfortable`, `List`), the confirmation checkbox is checked, and “Create” is disabled in the empty dialog |
| BreezeDark + `System` | `BreezeDark` | `System` | `org.kde.desktop` | `p10t9-dark-system-populated.png`, `p10t9-dark-system-dialog-create.png`, `p10t9-dark-system-dialog-remove.png` | Same look as the previous case: with `System` and this style, the global scheme **did not** change field backgrounds; “Create context” dialog with “Cancel” active and “Create” disabled; modal “Remove context” dialog with “Cancel”/“Remove” |
| Explicit light preference | `BreezeDark` | `Light` | `org.kde.desktop` | `p10t9-explicit-light-populated.png`, `p10t9-explicit-light-preferences.png` | `Preferences` shows `Theme=Light` even though the global scheme is dark; the editor stays readable with light fields. This confirms the explicit preference is read, **not** that the system palette changed |
| Runtime change | `BreezeLight` | `System` → `Dark` in the UI, while the app is open | `org.kde.desktop` | `p10t9-runtime-before.png`, `p10t9-runtime-after.png`, `p10t9-runtime-editor-dark-relaunch.png` | Open `Preferences`, click the **Theme** `ComboBox` (popup `System`/`Light`/`Dark`) and pick `Dark`: the page background, header, search field, and buttons switched to dark **without restart**; the editor `TextField`/`SpinBox` controls stayed light. `linuxcontextrc` became `theme=Dark`; the last editor screenshot is from a **new launch** with that saved preference and is labeled as such |
| Optional comparison | `BreezeLight` | `System` | `Fusion` | `p10t9-fusion-home.png` | `QT_QUICK_CONTROLS_STYLE=Fusion` visibly changes the drawing (buttons/cards); in this capture the icon-only buttons on cards are not visible, so the editor was not reached by the same click. This is not used as theme proof |

Coverage: one pair per global scheme with `System`, one explicit light preference, and one runtime
change. The other combinations (9 possible) remain `unverified`, by builder-check decision.
Explicit `Dark` from startup has historical screenshot
`docs/screenshots/p9-dark-editor-after.png` (Phase 9, Task 6, `kdeglobals=BreezeDark`).

**Honest limitation:** in `org.kde.desktop`, `TextField`/`SpinBox` backgrounds are drawn by the
QStyle palette and did not change with any combination sampled here — same as recorded in
`docs/TESTING.md` (“Phase 9, Task 6”). No visual change is credited to the declarative `palette`
binding in `Main.qml`. No real screen reader and no pixel diff were used.

## 3. AT-SPI — removals, names, states, focus, and dialogs

The live session could not expose the AT-SPI tree: `find_ui_elements`/`accessibility_tree`
returned `AT-SPI2 worker exited (status -6)` (three attempts). Observed cause on the system: three
a11y `dbus-broker` processes share `/run/user/1000/at-spi/bus_0`; the connection is
non-deterministic. To avoid changing user processes, the AT-SPI check was done in an isolated KWin
session (`dbus-run-session` + `kwin_wayland --virtual --output-count 1`, bus
`unix:path=/tmp/dbus-fMBXdWTCif,guid=475004edb77ad084ca81e1f86b0c7e88`, socket
`/tmp/opencode/p10t9/a11y/runtime/p10t9-a11y-kwin`), with `at-spi2-registryd` started on that bus
(PID 50337) and the app relaunched afterward — same pattern as Task 8. Level: **`virtual`** (real
KWin, real AT-SPI, virtual screen). Literal outputs in `docs/evidence/p10t9-a11y-transcript.log`;
screenshot `p10t9-a11y-editor-populated.png`.

Before the QML change, both buttons had `description:""`; after the change:

```text
[button] "Remover perfil" description="Remove este perfil e recarrega a lista de perfis."
         states=[enabled,focusable,sensitive,showing,visible] actions=[Press,Set Focus]
[button] "Remover regra do utilizador" description="Remove esta regra do utilizador e recarrega a lista de regras."
         states=[enabled,focusable,sensitive] actions=[Press,Set Focus]
```

The second button was outside the visible area (`ScrollView`) and therefore does not have
`showing`/`visible`; it is still focusable and actionable through AT-SPI.

Focus order observed with `Tab` starting from `Nome do perfil` (36 steps, transcript in the log
file): `Nome da saída do perfil` → `Serial da saída do perfil` → `Largura`/`Altura`/`Escala` →
`Perfil por omissão` → rule identifier/class/role/title/output/serial → `Identificador da regra do
utilizador` → window `Área de trabalho virtual`/`Ecrã`/`x`/`y`/`Largura`/`Altura` → **Remove rule**
→ Add rule → Restore this profile → **Remove profile** → Add profile → user-rule fields →
**Remove user rule** → Add match rule → Cancel → Validate → Save → home-page search field.
Accessible names were present in every measured step.

States: the saved profile's “Restore this profile” button was `enabled`; a new (draft, empty `id`)
profile had an empty state list, meaning disabled — consistent with
`enabled: editor.workspaceId.length > 0 && profileRow.form.id.length > 0`.

Removal: `Press` on “Remove profile” deleted the saved record, updated the label to `Perfis (0)`,
and **did not open a confirmation dialog** (existing behavior, unchanged). Focus after removal
landed on the editor panel with no name (`Editor de disposição`), not on a named button — there is
no explicit focus reset. The same was observed for “Remove user rule” (`Regras do utilizador (0)`).

Confirmation/cancel: the “Remove” button for a workspace opened the modal `Remover contexto` dialog
(states `focused`,`modal`,`showing`,`visible`) with the text
`Vais remover o contexto 'Contexto Tema' … Esta operação não pode ser anulada.`, plus `Close`,
`Cancelar`, and `Remover`, all `enabled`. `Tab` order: `Close` → `Cancelar` → `Remover`. `Press` on
`Cancelar` closed the dialog, kept the workspace, and returned focus to the “Remove” button that
opened it. Shortcut activation with confirmation and `confirmBeforeActivate=true` was already
verified in Task 8 (`p10t8-confirm-dialog.png`); `Main.qml` was not changed in this task.

**Not verified:** visual focus indicator at each step, real screen reader, arrow-key navigation in
the dialog, 150% scaling, alternative translations, and repeating this AT-SPI tree in a live
session with a physical screen (blocked as described above).

## 4. QuickTest — documented blocker (`unverified` in Phase 10)

> **Update (Phase 11, Task 3):** the blocker below is historical. The harness now provides the
> context properties before `create()` and `qml-layout-editor` runs in CTest (3 cases, suite
> **23/23** in dev and release). No pixel diff. See `docs/TESTING.md`, Phase 11 section.

`Qt6::QuickTest` is installed (`/usr/lib/cmake/Qt6QuickTest`) and a minimal test compiles and
passes. The spike is copied in `docs/evidence/p10t9-quicktest/` (`CMakeLists.txt`,
`tst_qml_load.cpp`, logs). **To reproduce in another checkout you must edit line 11 of
`tst_qml_load.cpp`**, which contains the absolute worktree path used in the run; no production file
depends on that path. Command run:

```sh
cmake -S /tmp/opencode/p10t9-quicktest -B /tmp/opencode/p10t9-quicktest/build -G Ninja
cmake --build /tmp/opencode/p10t9-quicktest/build
cd /tmp/opencode/p10t9-quicktest/build && QT_QPA_PLATFORM=offscreen ctest --output-on-failure
```

Result: `1/1 Test #1: qml-load ... Passed`; `Totals: 3 passed, 0 failed`. But when creating a real
`LayoutEditor.qml` instance without the `src/main.cpp` wiring, the log contains:

```text
QWARN : ... LayoutEditor.qml:33: ReferenceError: workspaceModel is not defined
QWARN : ... LayoutEditor.qml:8:   ReferenceError: i18n is not defined
QWARN : ... LayoutEditor.qml:17:  ReferenceError: settingsModel is not defined
```

The page depends on nine context properties (`workspaceModel`, `activationService`,
`settingsModel`, `globalShortcuts`, `automationEngine`, `automationTriggers`,
`pluginRegistry`, `instanceController`, and the `i18n` localization context), and the
`org.linuxcontext.app` module is compiled into the executable by `ecm_add_qml_module`, with no
installed `qmldir` for a separate test binary. A stable validation/removal test would need to
reproduce `main.cpp` (SQLite database, repository, KWin backend, KGlobalAccel, KLocalization) in
the test target — not small, and not independent of production changes. The builder-check decision
was applied: **no integrated QuickTest, no pixel diff, no new product dependencies**; the blocker
stays `unverified`. No test was weakened.

## 5. Final state and CI

| Item | Level | Limit |
|---|---|---|
| Theme matrix on live Plasma Wayland, 1 physical screen | `actual compositor verification` for the visual observation | Only sampled combinations; no pixel diff; field backgrounds do not change in `org.kde.desktop` |
| AT-SPI descriptions/names/states/focus/removals | `virtual` (isolated KWin + registryd) | Not repeated in a live session; focus after removal lands on an unnamed panel |
| Shortcut/confirmation behavior change | None | Task 8 already checked `confirmBeforeActivate=true`; a false preference still activates directly |
| QuickTest / pixel diff | `unverified` | Concrete blocker with command and output above |
| Remote CI | `verified` only as an earlier baseline | `https://github.com/NyaPuma/linux-context/actions/runs/46283717225` — `success`, 19/19 steps, `headSha=e8e2268`; **it predates the commits in this phase** and was not rerun |

Local validation after the QML change: `/usr/lib/qt6/bin/qmllint src/qml/*.qml` → exit 0,
0 errors, 786 warnings (784 before; +2 `unqualified` from the two new `i18n` calls);
`cmake --build --preset dev` regenerated the QML cache; `ctest --preset dev` **22/22** (17.27 s);
`cmake --build --preset release` + `ctest --preset release` **22/22** (20.42 s).
