# User guide — Linux Context 0.1.0

> Technical preview. Data stays on your computer: there is no account, subscription, remote sync, or telemetry. This guide uses the exact UI terms, which are in Portuguese. Anything not verified is marked as **to validate**.

## Navigation

The window has a persistent sidebar with **Visão geral**, **Contextos**, **Plugins**, and **Preferências**. When you open a context, context sections appear: **Resumo**, **Aplicações**, **Disposição**, and **Automatizações**. In narrow windows the sidebar collapses to icons or a drawer; shortcuts `Ctrl+K` (Contexts), `Alt+Left` (back in history), and `Esc` (close drawer or go back) help with keyboard navigation. If the selected context is removed or no longer exists, the selection is cleared and the app goes back to **Contextos**. Search and the **Arquivados** option change the list without changing the identity of the context that is already open.

## 1. Contexts

A context groups apps, files, URLs, a window layout, and automations for an activity, project, or routine. You manage them on the **Contextos** page.

| Action | Where | How |
|---|---|---|
| Create | **Novo contexto** button | **Criar contexto** dialog: **Nome** (required), **Descrição (opcional)**, and **Criar**. |
| Edit | **Editar** on the card | **Editar contexto** dialog: **Nome**, **Descrição (opcional)**, **Ícone (nome do tema, ex.: folder)**, **Cor de destaque (#RRGGBB ou #RRGGBBAA)**, and **Etiquetas (separadas por vírgula)**; **Guardar**. |
| Duplicate | **Duplicar** (card or **Acções rápidas** menu) | Creates a copy of the context. |
| Archive / restore | **Arquivar** / **Restaurar** on the card or menu; **Arquivados** checkbox at the top | Archived contexts are hidden from the main list; turn on **Arquivados** to see them. |
| Favorite | **Favorito**, **Adicionar aos favoritos**, or **Remover dos favoritos** | The context name gets a `★` prefix. |
| Search | **Search contexts...** field | Filters by name, description, or tags. Distinct empty states: no search match, no tag match, no context in the current tab, and no contexts yet (see the actual UI strings in the app). |
| Reorder | **Subir** / **Descer** on the card | Changes manual order; buttons are disabled during search or with **Arquivados** enabled. |
| Remove | **Remover** on the card or menu | **Remover contexto** dialog warns that it removes all actions, layouts, and automations; confirm with **Remover**. This cannot be undone. |

On **Visão geral**, the favorites list does not follow the Contexts page search. Archived contexts only appear in favorites when **Arquivados** is on; if you do not see a favorite, open **Contextos** and check that option.

There is no undo for removal: export contexts you want to keep first (section 3).

## 2. Activate a context and its actions

**Activar contexto** (on the card, in the **Acções rápidas** menu, or by shortcut) first shows an action preview with resolved commands — the **Confirmar acções** dialog with **Executar acções**. The result appears in **Resultados da activação**, one line per action, with success or failure; **Cancelar** stops an activation in progress. The 30 s timeout applies to starting each action, not to the lifetime of the launched app.

The **Acções do contexto** page edits launch entries:

- Types: **Aplicação (.desktop)** (`.desktop` ID, for example `org.kde.kate.desktop`), **Ficheiro ou pasta** (local path), and **URL** (`http`, `https`, `mailto`, `file`).
- Extra fields: **Argumentos separados por vírgula**, **Pasta de trabalho (opcional)**, and **Ordem da acção**. **Adicionar ou guardar acção**, **Editar acção**, **Remover acção**, and **Limpar formulário** manage the list.
- **Pré-visualização (comandos resolvidos)** shows what will run before activation.

Security: `.desktop` entries are parsed without a shell. `Exec` values with metacharacters, explicit shells, or unknown field codes are rejected; the only exception is `flatpak run <id>` with a validated identifier. Launching uses a separate executable and arguments — never `sh -c`. Missing app, invalid path, and timeout are reported per item, without aborting the remaining actions.

## 3. Import and export

- **Importar** (top) opens a **Ficheiros JSON (*.json)** file; **Exportar** on the card saves a JSON with the same filter.
- Format: `org.linuxcontext.workspace`, schema **4** on export; import accepts schemas **1, 2, 3, and 4** and rejects future versions with an explicit message.
- Limit: 1 MiB. The file is validated (exact keys, types, paths, arguments, and condition references) before writing; an invalid import does not change the database.
- Preserved: context (name, description, icon, color, tags, favorite, archived, order), launch entries, layout and window selectors (schema 2), profiles and user rules (schema 3), and automation variables/conditions/triggers/permissions (schema 4). See `docs/MIGRATION.md`.

## 4. Window layout — capture and restore

On the card: **Capturar janelas** saves the current layout; **Repor janelas** reapplies it; **Editar disposição** opens the **Editor de disposição** with **Perfis**, **Regras de janela**, and **Regras do utilizador**. In the editor there are **Validar**, **Guardar**, **Adicionar perfil**, **Restaurar este perfil**, **Remover perfil**, **Adicionar regra**, **Adicionar regra de correspondência**, and the matching remove buttons.

### Real limits (not just warnings)

- Window control is validated **only on KDE Plasma 6 / Wayland with KWin 6.8.3** and the per-user `org.linuxcontext.kwin.v3` script. Earlier protocol versions are rejected on both sides; there is no silent downgrade.
- On other environments the UI shows **sem backend validado — capacidades por validar** and no window operation starts. The **Capacidades do compositor** button shows the real probe state (**A verificar capacidades...**, **Backend %1 pronto**, **Backend indisponível**, **Backend não suportado**, **Permissão necessária**, **Falha no backend**) and lets you **Actualizar**.
- Restore is **all-or-nothing**: if any selector is missing, weak, probable, or ambiguous, **no** window is moved. Only `Exact`/`High` matches move windows; `Weak`/`Probable` and ambiguity block. There is a limited wait (20 s, configurable) with `matched/total` progress and cancel; windows that open later are retried up to 3 times.
- Capture stores frame geometry (`frameGeometry`), not full state: minimized, fullscreen, maximized, activities, or tiling are not restored. Non-movable windows (for example panels) return an explicit failure.
- Profiles use output by name/serial with legacy index as fallback; user rules use **exact match** (no wildcards/regex). A recapture replaces the current profile rules. Scale or topology changes between capture and restore are not reconciled.
- **To validate:** two physical monitors, mixed scaling, non-empty `outputSerial`, GTK/XWayland/transient windows with profiles, and real switching between multiple desktops. `listDisplays` and **profile restore** were verified on real KWin on a single physical screen (Phase 9, Task 7); draft save is atomic (`saveLayoutDraft`, one transaction) and profile/rule removal is available in the UI. The dark-fields symptom in the `Light` theme did not reproduce in the Task 6 session and the global palette stayed as a declarative guard, with no attributable visual change. See `docs/capability-matrix.md`, ADR-0008, and ADR-0012.
- **Phase 10:** **Remover perfil** and **Remover regra do utilizador** buttons now have an accessible description; removing a saved record still has **no confirmation dialog** and reloads the list (unsaved editor changes are lost). The theme matrix was sampled in live Wayland and shortcut confirmation still follows the **Pedir confirmação antes de activar um contexto** preference (`docs/evidence/p10-theme-a11y.md`).
- **Phase 11:** global shortcuts now follow external changes announced by `KGlobalAccel` with no polling and no write to the daemon config (ADR-0013); activation confirmation stays the same. `kscreen-doctor -o` and `wayland-info` confirmed a single physical screen (`eDP-1`, `1920x1080@60`, scale 1); two physical monitors, mixed scaling, non-empty serial, and dynamic topology changes are still to validate (`docs/evidence/p11-hardware.md`).

## 5. Preferences and shortcuts

The **Preferências** page has three sections:

- **Aparência**: **Tema** (`System`/`Light`/`Dark`), **Densidade** (`Comfortable`/`Compact`), and **Apresentação dos contextos** (`List`/`Grid`). The view choice is persisted and kept in sync between **Contextos** and **Preferências**.
- **Acções e atalhos**: **Pedir confirmação antes de activar um contexto** and **Atalho para activar o primeiro contexto (ex.: Ctrl+Alt+L)** — an invalid sequence shows **Sequência de teclas inválida.**; **Vazio desactiva o atalho**. The local shortcut only works while the app window has focus. Without confirmation, the **Activar** button and shortcut run actions without previewing the resolved command; the launcher still validates.
- **Atalhos globais por contexto**: one field per context (**Atalho global para %1**, **Vazio desactiva**, **Limpar**). They work without app focus and use the KDE session `kglobalacceld` (`KF6::GlobalAccel`). There is no default shortcut; internal duplicates and sequences taken by other apps are rejected, not stolen. **Global shortcuts do not bypass confirmation**: they activate through the same preview/confirmation flow as preferences — with the option on, you see **Confirmar acções** → **Executar acções**. Persistence depends on `kglobalacceld`. Since Phase 11, external changes announced by `KGlobalAccel` are mirrored in real time with no polling and no write to the daemon (ADR-0013). Real observation was done in isolated KWin (`virtual`), so the live-session kcm and in-process GUI state are still to validate.

## 6. Declarative plugins

The **Plugins** page shows JSON manifests discovered in `$XDG_DATA_HOME/linuxcontext/plugins/*.json` (256 KiB limit): name, version, author, license, **API version: 1**, **Declared capabilities**, **Origem**, and state (**Não confiável — desactivado**, **Confiável e activo**, **Confiável, desactivado**).

**Confiar...** opens a warning and saves trust in the user profile; trusting does not enable the plugin, and **Retirar confiança** disables it. **Activar plugin** turns it on. **In this phase plugins are only declarative metadata in JSON files. No code is loaded or executed.** The `plugin_tool` executable validates manifests (`--validate`) and generates a template (`--template`); examples are in `examples/plugins/`. See `docs/PLUGIN_DEVELOPMENT.md` and ADR-0010.

## 7. Automations

The **Automatizações** page edits sequences per context:

- **Nome da sequência**, with action types **Atraso**, **Lançar aplicação**, **Abrir URL**, and **Área de trabalho**. **Mover acção para cima** and **Mover acção para baixo** change order; sequence limits disable the impossible direction.
- **Gatilho e consentimento**: trigger types **Manual**, **Início de sessão**, **Ficheiro criado** (with **Caminho do ficheiro**), and **Temporizador** (with **Intervalo (ms)**). Automatic triggers require **Autorizar este gatilho**; changing config revokes consent — **Configuração alterada: consentimento revogado. Autoriza e guarda novamente.** The **Revisão de consentimento: %1 (autorizada na revisão %2).** panel shows the authorized revision. **Início de sessão** registers all active automations with valid consent across all workspaces — it is **app startup, not system login**. In Phase 10 these three triggers were observed in the real app with isolated data (`docs/evidence/p10-automation-triggers.md`).
- **Variáveis** `Text`/`Number`/`Path` with `${name}` substitution in action targets; reserved `lc.*` names are read-only. **Condições** by identifier with `Equals`/`NotEquals`/`IsSet`/`IsUnset`; with no conditions, all actions run. Each action lists **Condições (IDs)** and **Permissões exigidas**.
- **Permissões concedidas**: each action declares what it needs; legacy records keep the old mode (`permissionsVersion` 0, *fail-closed*). **Pedir confirmação antes de executar** applies to **Área de trabalho**, which has no backend and fails explicitly after confirmation.
- **Guardar sequência**, **Pré-visualizar**, **Executar sequência** / **Executar guardada**, and **Cancelar**. **Automatizações guardadas** offers **Editar**, **Autorizar para executar**, and **Executar**. **Gatilhos registados** and **Histórico de execuções** (up to 50 runs) show state; **Repetir** only accepts `Completed` runs, creates a new UUID, and has a 5 s cooldown. Runs from saved automations with a persisted source (migration 7) are repeatable even after an engine restart: repeat reads the current automation from the DB, including current consent. Drafts are not repeatable and legacy history with no stored source is refused (ADR-0012).

**Triggers observed in a real run (2026-11-29):** on Plasma Wayland, with an isolated profile and database, **`Início de sessão`** ran once per app startup (not on system login, not when saving another automation, and not when opening a second instance); **`Ficheiro criado`** ran once per new file, did not duplicate on repeated folder notifications, and ran again after delete + recreate; **`Temporizador`** ran every 60 s. Changing config revoked consent and blocked later fires, although a run that had already started finished; saves and closes did not pile up timers or watchers. Evidence with times, IDs, and states is in `docs/evidence/p10-automation-triggers.md`. Still `unverified` in the real session: state labels in **Gatilhos registados** (the accessibility tree failed) and timer re-entry with an interval under 60 s, which is `unit-tested`. See ADR-0009.

## 8. Troubleshooting

| Symptom | Explanation and action |
|---|---|
| **Backend indisponível** / **Backend não suportado** / **sem backend validado — capacidades por validar** | Non-Plasma Wayland session, KWin < 6, different protocol, script not installed/loaded, or D-Bus agent not registered. Open **Capacidades do compositor** and **Actualizar**. The script is installed per user, no `sudo`; the backend does not fake success. |
| **Falha no backend** | Timeout (3 s), invalid payload, missing window, or non-movable window. Try capture/restore again; transient and non-normal windows are excluded on purpose. |
| Missing app in results | The `.desktop` ID does not exist or the file/path is invalid. Fix it in **Acções do contexto** and use **Pré-visualizar**. |
| No window moves, with an ambiguity warning | Several windows match the same selector. Restore fails closed: edit **Regras de janela**/**Regras do utilizador** in **Editor de disposição** and use **Restaurar este perfil**. |
| Missing monitor (name/serial) | The output target returns `unavailable` and the window is not moved; legacy index is only a fallback. Profiles with outdated name/serial need recapture. Two physical monitors and mixed scaling were not validated. |
| Second instance does not open | Intentional behavior: it raises the first window and exits with no error. KWin may refuse focus change; the guaranteed effect is signal + `show`/`raise`. |
| Global shortcut does not persist | Depends on the KDE session `kglobalacceld`; check the service and **Preferências → Atalhos globais por contexto**. |

To report a problem, use `https://github.com/NyaPuma/linux-context/issues` and the instructions in `docs/SUPPORT_POLICY.md`. Do not send sensitive data: there is no telemetry and no automatic log collection.
