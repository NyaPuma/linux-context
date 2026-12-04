# User guide — Linux Context 0.1.0

> Technical preview. Data stays on your computer: there is no account, subscription, remote sync, or telemetry. This guide uses the exact UI terms, which are in Portuguese. Anything not verified is marked as **to validate**.

## Navigation

The window has a persistent sidebar with **Overview**, **Contexts**, **Plugins**, and **Preferences**. When you open a context, context sections appear: **Overview**, **Apps**, **Layout**, and **Automations**. In narrow windows the sidebar collapses to icons or a drawer; shortcuts `Ctrl+K` (Contexts), `Alt+Left` (back in history), and `Esc` (close drawer or go back) help with keyboard navigation. If the selected context is removed or no longer exists, the selection is cleared and the app goes back to **Contexts**. Search and the **Archived** option change the list without changing the identity of the context that is already open.

## 1. Contexts

A context groups apps, files, URLs, a window layout, and automations for an activity, project, or routine. You manage them on the **Contexts** page.

| Action | Where | How |
|---|---|---|
| Create | **Novo contexto** button | **Criar contexto** dialog: **Nome** (required), **Descrição (opcional)**, and **Criar**. |
| Edit | **Edit** on the card | **Edit context** dialog: **Name**, **Description (optional)**, **Icon (theme name, e.g. folder)**, **Accent color (#RRGGBB or #RRGGBBAA)**, and **Tags (comma-separated)**; **Save**. |
| Duplicate | **Duplicate** (card or **Quick actions** menu) | Creates a copy of the context. |
| Archive / restore | **Archive** / **Restore** on the card or menu; **Archived** checkbox at the top | Archived contexts are hidden from the main list; turn on **Archived** to see them. |
| Favorite | **Favorite**, **Add to favorites**, or **Remove from favorites** | The context name gets a `★` prefix. |
| Search | **Search contexts...** field | Filters by name, description, or tags. Distinct empty states: no search match, no tag match, no context in the current tab, and no contexts yet (see the actual UI strings in the app). |
| Reorder | **Subir** / **Descer** on the card | Changes manual order; buttons are disabled during search or with **Arquivados** enabled. |
| Remove | **Remove** on the card or menu | **Remove context** dialog warns that it removes all actions, layouts, and automations; confirm with **Remove**. This cannot be undone. |

On **Overview**, the favorites list does not follow the Contexts page search. Archived contexts only appear in favorites when **Archived** is on; if you do not see a favorite, open **Contexts** and check that option.

There is no undo for removal: export contexts you want to keep first (section 3).

## 2. Activate a context and its actions

**Activate context** (on the card, in the **Quick actions** menu, or by shortcut) first shows an action preview with resolved commands — the **Confirm actions** dialog with **Run actions**. The result appears in **Activation results**, one line per action, with success or failure; **Cancel** stops an activation in progress. The 30 s timeout applies to starting each action, not to the lifetime of the launched app.

The **Context actions** page edits launch entries:

- Types: **Application (.desktop)** (`.desktop` ID, for example `org.kde.kate.desktop`), **File or folder** (local path), and **URL** (`http`, `https`, `mailto`, `file`).
- Extra fields: **Comma-separated arguments**, **Working directory (optional)**, and **Action order**. **Add or save action**, **Edit action**, **Remove action**, and **Clear form** manage the list.
- **Pré-visualização (comandos resolvidos)** shows what will run before activation.

Security: `.desktop` entries are parsed without a shell. `Exec` values with metacharacters, explicit shells, or unknown field codes are rejected; the only exception is `flatpak run <id>` with a validated identifier. Launching uses a separate executable and arguments — never `sh -c`. Missing app, invalid path, and timeout are reported per item, without aborting the remaining actions.

## 3. Import and export

- **Import** (top) opens a **JSON files (*.json)** file; **Export** on the card saves a JSON with the same filter.
- Format: `org.linuxcontext.workspace`, schema **4** on export; import accepts schemas **1, 2, 3, and 4** and rejects future versions with an explicit message.
- Limit: 1 MiB. The file is validated (exact keys, types, paths, arguments, and condition references) before writing; an invalid import does not change the database.
- Preserved: context (name, description, icon, color, tags, favorite, archived, order), launch entries, layout and window selectors (schema 2), profiles and user rules (schema 3), automation variables/conditions/triggers/permissions (schema 4), and multi-monitor display topology in layout profiles (schema 5). See `docs/MIGRATION.md`.

## 4. Window layout — capture and restore

On the card: **Capture windows** saves the current layout; **Restore windows** reapplies it; **Edit layout** opens the **Layout editor** with **Profiles**, **Window rules**, and **User rules**. In the editor there are **Validate**, **Save**, **Add profile**, **Restore this profile**, **Remove profile**, **Add rule**, **Add match rule**, and the matching remove buttons.

### Real limits (not just warnings)

- Window control is validated **only on KDE Plasma 6 / Wayland with KWin 6.8.3** and the per-user `org.linuxcontext.kwin.v3` script. Earlier protocol versions are rejected on both sides; there is no silent downgrade.
- On other environments the UI shows **no validated backend — capabilities to verify** and no window operation starts. The **Compositor capabilities** button shows the real probe state (checking/ready/unavailable/unsupported/permission required/backend failure) and lets you **Refresh**.
- Restore is **all-or-nothing**: if any selector is missing, weak, probable, or ambiguous, **no** window is moved. Only `Exact`/`High` matches move windows; `Weak`/`Probable` and ambiguity block. There is a limited wait (20 s, configurable) with `matched/total` progress and cancel; windows that open later are retried up to 3 times.
- Capture stores frame geometry (`frameGeometry`), not full state: minimized, fullscreen, maximized, activities, or tiling are not restored. Non-movable windows (for example panels) return an explicit failure.
- Profiles use output by name/serial with legacy index as fallback; user rules use **exact match** (no wildcards/regex). A recapture replaces the current profile rules. Scale or topology changes between capture and restore are not reconciled.
- **To validate:** two physical monitors, mixed scaling, non-empty `outputSerial`, GTK/XWayland/transient windows with profiles, and real switching between multiple desktops. `listDisplays` and **profile restore** were verified on real KWin on a single physical screen (Phase 9, Task 7); draft save is atomic (`saveLayoutDraft`, one transaction) and profile/rule removal is available in the UI. The dark-fields symptom in the `Light` theme did not reproduce in the Task 6 session and the global palette stayed as a declarative guard, with no attributable visual change. See `docs/capability-matrix.md`, ADR-0008, and ADR-0012.
- **Phase 10:** **Remove profile** and **Remove user rule** buttons now have an accessible description; removing a saved record still has **no confirmation dialog** and reloads the list (unsaved editor changes are lost). The theme matrix was sampled in live Wayland and shortcut confirmation still follows the **Ask for confirmation before activating a context** preference (`docs/evidence/p10-theme-a11y.md`).
- **Phase 11:** global shortcuts now follow external changes announced by `KGlobalAccel` with no polling and no write to the daemon config (ADR-0013); activation confirmation stays the same. `kscreen-doctor -o` and `wayland-info` confirmed a single physical screen (`eDP-1`, `1920x1080@60`, scale 1); two physical monitors, mixed scaling, non-empty serial, and dynamic topology changes are still to validate (`docs/evidence/p11-hardware.md`).

## 5. Preferences and shortcuts

The **Preferences** page has three sections:

- **Appearance**: **Theme** (`System`/`Light`/`Dark`), **Density** (`Comfortable`/`Compact`), and **Contexts view** (`List`/`Grid`). The view choice is persisted and kept in sync between **Contexts** and **Preferences**.
- **Actions and shortcuts**: **Ask for confirmation before activating a context** and **Shortcut to activate the first context (e.g. Ctrl+Alt+L)** — an invalid sequence shows **Invalid key sequence.**; an empty value disables the shortcut. The local shortcut only works while the app window has focus. Without confirmation, the **Activate** button and shortcut run actions without previewing the resolved command; the launcher still validates.
- **Global shortcuts per context**: one field per context (**Global shortcut for %1**, empty disables, **Clear**). They work without app focus and use the KDE session `kglobalacceld` (`KF6::GlobalAccel`). There is no default shortcut; internal duplicates and sequences taken by other apps are rejected, not stolen. **Global shortcuts do not bypass confirmation**: they activate through the same preview/confirmation flow as preferences — with the option on, you see **Confirm actions** → **Run actions**. Persistence depends on `kglobalacceld`. External changes announced by `KGlobalAccel` are mirrored in real time with no polling and no write to the daemon (ADR-0013). Real observation was done in isolated KWin (`virtual`), so the live-session kcm and in-process GUI state remain to be validated.

## 6. Declarative plugins

The **Plugins** page shows JSON manifests discovered in `$XDG_DATA_HOME/linuxcontext/plugins/*.json` (256 KiB limit): name, version, author, license, **API version: 1**, **Declared capabilities**, **Origem**, and state (**Não confiável — desactivado**, **Confiável e activo**, **Confiável, desactivado**).

**Confiar...** opens a warning and saves trust in the user profile; trusting does not enable the plugin, and **Retirar confiança** disables it. **Activar plugin** turns it on. **In this phase plugins are only declarative metadata in JSON files. No code is loaded or executed.** The `plugin_tool` executable validates manifests (`--validate`) and generates a template (`--template`); examples are in `examples/plugins/`. See `docs/PLUGIN_DEVELOPMENT.md` and ADR-0010.

## 7. Automations

The **Automations** page defines automations per context:

- **Sequence name**, with action types **Delay**, **Launch application**, **Open URL**, and **Desktop**. **Move action up** and **Move action down** change order; sequence limits disable the impossible direction.
- **Trigger and consent**: trigger types **Manual**, **Session start**, **File created** (with **File path**), and **Timer** (with **Interval (ms)**). Automatic triggers require **Authorize this trigger**; changing config revokes consent — **Configuration changed: consent revoked. Authorize and save again.** The consent review panel shows the authorized revision. **Session start** registers all active automations with valid consent across all workspaces — it is **app startup, not system login**. In Phase 10 these three triggers were observed in the real app with isolated data (`docs/evidence/p10-automation-triggers.md`).
- **Variáveis** `Text`/`Number`/`Path` with `${name}` substitution in action targets; reserved `lc.*` names are read-only. **Condições** by identifier with `Equals`/`NotEquals`/`IsSet`/`IsUnset`; with no conditions, all actions run. Each action lists **Condições (IDs)** and **Permissões exigidas**.
- **Permissões concedidas**: each action declares what it needs; legacy records keep the old mode (`permissionsVersion` 0, *fail-closed*). **Pedir confirmação antes de executar** applies to **Área de trabalho**, which has no backend and fails explicitly after confirmation.
- **Save sequence**, **Preview**, **Run sequence** / **Run saved**, and **Cancel**. **Saved automations** offers **Edit**, **Authorize to run**, and **Run**. **Registered triggers** and **Execution history** (up to 50 runs) show state; **Repeat** only accepts `Completed` runs, creates a new UUID, and has a 5 s cooldown. Runs from saved automations with a persisted source (migration 7) are repeatable even after an engine restart: repeat reads the current automation from the DB, including current consent. Drafts are not repeatable and legacy history with no stored source is refused (ADR-0012).

**Triggers observed in a real run (2026-11-29):** on Plasma Wayland, with an isolated profile and database, **Session start** ran once per app startup (not on system login, not when saving another automation, and not when opening a second instance); **File created** ran once per new file, did not duplicate on repeated folder notifications, and ran again after delete + recreate; **Timer** ran every 60 s. Changing config revoked consent and blocked later fires, although a run that had already started finished; saves and closes did not pile up timers or watchers. Evidence with times, IDs, and states is in `docs/evidence/p10-automation-triggers.md`. Still `unverified` in the real session: state labels in **Registered triggers** (the accessibility tree failed) and timer re-entry with an interval under 60 s, which is `unit-tested`. See ADR-0009.

## 8. Troubleshooting

| Symptom | Explanation and action |
|---|---|
| **Backend unavailable** / **Backend unsupported** / **no validated backend — capabilities to verify** | Non-Plasma Wayland session, KWin < 6, different protocol, script not installed/loaded, or D-Bus agent not registered. Open **Compositor capabilities** and **Refresh**. The script is installed per user, no `sudo`; the backend does not fake success. |
| **Falha no backend** | Timeout (3 s), invalid payload, missing window, or non-movable window. Try capture/restore again; transient and non-normal windows are excluded on purpose. |
| Missing app in results | The `.desktop` ID does not exist or the file/path is invalid. Fix it in **Context actions** and use **Preview**. |
| No window moves, with an ambiguity warning | Several windows match the same selector. Restore fails closed: edit **Window rules**/**User rules** in **Layout editor** and use **Restore this profile**. |
| Missing monitor (name/serial) | The output target returns `unavailable` and the window is not moved; legacy index is only a fallback. Profiles with outdated name/serial need recapture. Two physical monitors and mixed scaling were not validated. |
| Second instance does not open | Intentional behavior: it raises the first window and exits with no error. KWin may refuse focus change; the guaranteed effect is signal + `show`/`raise`. |
| Global shortcut does not persist | Depends on the KDE session `kglobalacceld`; check the service and **Preferences → Global shortcuts per context**. |

To report a problem, use `https://github.com/NyaPuma/linux-context/issues` and the instructions in `docs/SUPPORT_POLICY.md`. Do not send sensitive data: there is no telemetry and no automatic log collection.
