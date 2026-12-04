# Architecture

## 1. Direction

Use a modular layered architecture, without turning this into a microservices system. It is a local desktop app; communication between modules should stay simple and easy to observe.

```text
┌──────────────────────────────────────────────────────────┐
│                    UI — Qt Quick / Kirigami               │
│  Main shell · AppSidebar · Pages · Dialogs · Components   │
│             AppTheme tokens · Shortcuts · StackView       │
└───────────────────────────┬──────────────────────────────┘
                            │ QAbstractItemModel / invokables
┌───────────────────────────▼──────────────────────────────┐
│                    Application Services                   │
│  ActivationService · Importer · WindowMatcher · Tracker   │
└──────────────┬───────────────────────────────┬─────────────┘
               │                               │
┌──────────────▼─────────────┐   ┌─────────────▼─────────────┐
│        Domain Model        │   │       Port Interfaces     │
│ Workspace · Layout · Selector│ Launch · Window · Display  │
└────────────────────────────┘   └─────────────┬─────────────┘
                                               │
                                ┌──────────────▼─────────────┐
                                │       Infrastructure       │
                                │ SQLite · D-Bus · KWin      │
                                │ XDG Desktop · Portals      │
                                └────────────────────────────┘
```

## 2. Layers

### Domain

Entities and rules that do not depend on Qt Widgets/QML, D-Bus, or SQLite. Examples: `Workspace`, `LaunchEntry`, `WindowLayout`, `Automation`. `WindowSelector` (`window_identity.h`) is the persistent window identity: documented KWin attributes, `legacyWindowId` for compatibility, and `userRuleId` as an optional label (not a source of trust). `normalizeTitle()`/`titleKeyFor()` also live here. `internalId` and PID stay only in `WindowInfo` as session identity. `LayoutProfile` (`layout_profile.h`) belongs to the workspace and holds geometry/scale/rules per output; `UserMatchRule` (`user_match_rule.h`) is an independent source of edges, compared by exact match. Decision in `docs/decisions/ADR-0008-layout-rules.md`. Phase 5 adds `AutomationVariable {id,name,kind,value}` (`automation_variable.h`), `AutomationCondition {id,automationId,variableName,op,value}` (`automation_condition.h`), and action fields `conditions` (ids), `requiredPermissions`, and `confirmBeforeRun` (`automation_action.h`). `Automation` (`automation.h`) now carries variables, conditions, trigger config, `grantedPermissions`, `permissionsVersion` (0 legacy / 1 explicit), `consentGiven`, `consentRevision`, and `consentRevisionAtGrant`. None of these structures store expressions or code: decision in `docs/decisions/ADR-0009-automation-completion.md`.

### Application

Coordinates use cases. `ActivationService` validates the context, computes the run plan, asks for confirmation when needed, and runs actions through interfaces. For windows, `WindowMatcher::match()` is a pure, deterministic function that scores selectors against observed windows (`None`/`Weak`/`Probable`/`High`/`Exact`); only `High`/`Exact` allow movement, and ties at the top level are ambiguous. Matching now uses a **global one-to-one assignment** over `Exact`/`High` edges: two top matches with the same profile are `ambiguous` and nothing is moved; `Weak`/`Probable` never enter the graph. The public contract is still one `WindowMatch` per selector, in input order, to preserve progress and all-or-nothing restore (`docs/decisions/ADR-0007-instance-and-hardening.md`). `WindowStartupTracker` waits for expected windows using `listWindows` and `windowAdded`/`windowRemoved` events, with progress, timeout, and cancel — without blocking the UI thread and with guards against callbacks after destruction. `InstanceController` applies single instance (`org.linuxcontext.App.Raise()`) before backend initialization and emits `raiseRequested` for presentation. Phase 4 adds `LayoutCompatibility::check()` (a pure function that fails closed), user rules in `WindowMatcher`, and profile restore: `restoreWorkspaceLayout()` auto-selects a compatible profile and `restoreWorkspaceLayoutForProfile()` allows retry after editing. No window is moved when the inventory is unknown or compatibility fails.

`AutomationEngine` runs typed actions on `QTimer` (without blocking the UI), resolves `${name}` with validated variables (`Text`/`Number`/`Path`), evaluates conditions by id before each action, applies permissions (`permissionsVersion` 0 legacy / 1 *fail-closed*), asks for confirmation for `confirmBeforeRun`/`setDesktop`, keeps up to 50 runs, and implements `repeat(runId)` only for `Completed` runs, with a new UUID, a fresh read of the automation, a 5 s cooldown, and re-entry blocked by key (`automation.id` or `draft:<uuid>`). `EngineState` provides the read-only reserved values `lc.lastRunStatus`/`lc.lastActionIndex`. `AutomationTriggerDispatcher` registers on startup all active automations with valid consent, across all workspaces: `SessionStart` fires immediately, `FileAppeared` uses `QFileSystemWatcher` on the parent folder with a file-name filter, and `Timer` uses `QTimer` with a limited interval. Before each automatic fire the automation is re-read to detect revoked consent; registration states are explicit and exposed to QML. Any config change increments `consentRevision` and revokes stored consent, which can only be renewed by a new save with no changes.

`GlobalShortcutManager` (Phase 6) holds one `QAction` per context (`linux-context-workspace-<uuid>`) and uses `KF6::GlobalAccel` to save, read, and remove sequences; `sync(ids)` restores saved sequences and removes actions for missing contexts. It does not call `ActivationService`: it emits `globalActivationRequested(id)`, which presentation routes through the existing confirmation flow. `isGlobalShortcutAvailable()` is the conflict contract (no key stealing); tests replace that virtual. Decision in `docs/decisions/ADR-0010-extensibility.md`.

### Ports / interfaces

Contracts such as `ApplicationLauncher`, `WindowManagerBackend`, `VirtualDesktopBackend`, and `DisplayBackend`. Do not return KWin- or GNOME-specific classes through these interfaces. `WindowManagerBackend::listDisplays()` returns `DisplayInfo {name, serialNumber, width, height, scale, desktopCount}` with explicit `Unavailable` omission; `desktopCount` comes from `workspace.desktops.length` and is never invented by the client.

### Infrastructure

Concrete implementations: SQLite, `.desktop` app discovery, D-Bus, KWin Script, XDG Desktop Portal, and future integrations. The D-Bus agent checks the caller UID on `NextCommand`/`PushState`/`PushResult` and rejects payloads larger than 64 KiB before parsing them; SQLite/KConfig get explicit `0600`. The KWin script stays `0644` because the compositor needs to read it; permission-apply failures are warned.

Phase 7 added three **investigation** adapters. In Phase 14 `SwayBackend` evolved into a POC-gated integration: `main.cpp` selects it when `DesktopEnvironment::detect()` returns `Compositor::Sway`, but A1 policy in `CompositorBackends::capabilities()` keeps an empty set for Sway by default and `ActivationService` only announces/intersects capabilities validated by policy — detection, init, or fake IPC never promote capabilities. Sway speaks `i3-ipc` on `$SWAYSOCK` (`GET_VERSION`/`GET_TREE`/`GET_OUTPUTS`/`GET_WORKSPACES`, typed `RUN_COMMAND` only on the POC-gated path), with fail-closed parsing, B1 identity, and C1 all-or-nothing preflight; no shell and no arbitrary payload. `HyprlandBackend` and `GnomeBackend` remain investigation-only (no production registration with announced capabilities). All adapters use async `QLocalSocket`/Qt Core where applicable, with one request in flight, timeout, limits, and fail-closed validation; none blocks the UI thread. Sway types/protocol stay in the infrastructure layer; domain and QML do not import Sway types. Sway (`con_id`) and Hyprland (`address`) IDs are session-only and never used as persisted keys. Decisions in `docs/decisions/ADR-0011-portability.md` and `docs/decisions/ADR-0014-sway-backend.md`.

### Presentation

Qt models and properties exposed to QML. `SettingsModel` exposes `globalShortcutContexts`, `setGlobalShortcut`, and `clearGlobalShortcut` as a facade over `GlobalShortcutManager`; the quick-actions menu in `Main.qml` only routes to existing invokables and dialogs — no new business rule was added in QML. It must not contain SQL, system commands, or core activation rules.

Navigation is coordinated by `NavigationController`/`NavigationHistory` (light history, predictable back/Alt+Left/Esc) and by `WorkspaceSelectionGuard`, which invalidates removed or missing selections and redirects to Contexts. `selectedWorkspaceId` in `Main.qml` is the authoritative source; pages receive ids by property and emit signals. The context editors (`LaunchEditor`/`LayoutEditor`/`AutomationEditor`, via wrappers/pages) work in context mode when they receive an external `workspaceId`, without allowing silent context switching.

`NavigationController.applied` identifies `push`, `pop`, and `reset` transitions. `NavigationStackController` applies those transitions to `StackView` and keeps page instances while they are in history, preserving drafts and scroll position on back; when the selection becomes invalid, the stack is reset. `Main.qml` resolves routes by components, without duplicating history policy.

`WorkspaceListModel.totalCount` counts all persisted contexts, including archived ones, regardless of page search and filters. `containsWorkspace()` and `workspaceInfo()` resolve a context's identity/metadata outside the filtered model, so search or archive does not invalidate the selection or hide the navigation name/icon. `favoriteWorkspaces` gives Overview the visible favorites according to `showArchived`, without inheriting the Contexts page search filter. This presentation data supports correct empty states for an empty database, archived-only, no filter matches, and read errors, while keeping queries and persistence in C++.

The layout editor (`LayoutEditor.qml`) uses `WorkspaceListModel` invokables to list, validate (`validateLayoutDraft`), and save (`saveLayoutDraft`) profiles/rules; received ids are regenerated when they do not belong to the requested workspace and the call's `workspaceId` is always authoritative. `saveLayoutDraft` validates before writing and, since Phase 9, saves in a single transaction with rollback, without deleting profiles/rules missing from the draft (ADR-0012). The automation editor (`AutomationEditor.qml`) uses `AutomationEngine` invokables (`createId`, `buildDraft`, `validateAutomationDraft`, `saveAutomationDraft`, `consentValid`, `repeat`, `runDraft`) and the `automationTriggers` context property; QML builds maps/lists and shows empty/error/success states, but all validation of names, operators, permissions, path, interval, and condition references lives in C++. The automation UI was split into sections/components (`Automation*Section.qml`) without moving validation into QML. `consentValid()` does a short SQLite read on the UI thread — measured at 0.115 ms/read and kept on purpose for immediate revocation (ADR-0009 and ADR-0012).

## 3. Persistence

- SQLite is the local source of truth.
- Use versioned migrations; do not alter existing tables without a migration.
- Prefer transactions for import and compound operations.
- Store dates in UTC, in ISO 8601 format.
- Use stable UUID identifiers.
- Separate user data, preferences, and transient state.
- Future global preferences may use KConfig; contexts and relations between entities stay in SQLite.
- Migration 4 adds `window_layouts.identity_version` and rewrites, in a transaction, old JSON to include a `selector` with `legacyWindowId`. Export uses `schemaVersion: 2` with `selector` per window; import accepts 1 (migrating) and 2 and rejects future versions with an actionable message. Decision in `docs/decisions/ADR-0006-window-identity.md`.
- Migration 5 adds `layout_profiles` and `match_rules`, with FK **only to `workspaces`** and `ON DELETE CASCADE`, in the same migration transaction with rollback. Export uses `schemaVersion: 3` with `profiles`/`matchRules`; import accepts 1, 2, and 3. The `user-rule:<id>` reason is a de-facto contract (consumers use `startsWith`); `userRuleId` in imported selectors is validated as a limited string, not by `safeRuleText` — it is only a label. Decision in `docs/decisions/ADR-0008-layout-rules.md`.
- Migration 6 adds trigger/consent/permission columns to `automations` and creates `automation_variables`/`automation_conditions` (PK on `id`, FK `ON DELETE CASCADE`), in the same transaction with rollback. v5 rows keep `permissions_version = 0` (legacy mode). Export uses `schemaVersion: 4` with `variables`/`conditions`/`triggerConfig`/`permissions`; import accepts 1–4, rejects future versions, and checks orphan references before writing. Decision in `docs/decisions/ADR-0009-automation-completion.md`.
- Global shortcuts do not live in SQLite: `KGlobalAccel` stores sequences in KDE's `kglobalacceld`, per component and stable objectName; the app only reads what the daemon returns and does not write its own file. Dependency and limit in ADR-0010.

## 4. Desktop environment integration

Integration must be done through adapters. The app identifies session, compositor, version, and available capabilities. For the MVP, implement KDE Plasma 6/Wayland first.

Window control must be mediated by KWin, through the versioned KWin Script `org.linuxcontext.kwin.v3` and a controlled D-Bus interface. The main process must not try to bypass Wayland restrictions. v3 protocol includes identity attributes and `output.name`/`serialNumber` on windows, `x/y/hasLogicalOrigin` in `listDisplays`, and separates two channels: `PushResult` completes requests; `PushState` (`windowAdded`/`windowRemoved`) feeds only state tracking, never command completion. A different version is rejected on both sides. `listDisplays` returns real output inventory and `desktopCount`; an outdated script returns `unsupported` and compatibility fails closed, with no invented screens.

Each backend declares capabilities as:

- list visible windows;
- get window identifiers and metadata;
- move/resize windows;
- switch virtual desktop;
- move a window between desktops;
- identify and target monitors;
- detect session changes;
- list screens with geometry, scale, and desktop count (`listDisplays`).

A missing capability must produce an explicit state (`Unsupported`, `Unavailable`, `PermissionRequired`, or `Failed`) and never a fake success.

## 5. App execution

Represent a launch as structured data:

```json
{
  "desktopId": "org.kde.konsole.desktop",
  "arguments": ["--workdir", "/home/user/Projects/example"],
  "workingDirectory": "/home/user/Projects/example"
}
```

Resolve apps through `.desktop` files and use `QProcess` with a separate executable and arguments. Do not join arguments into a shell line and do not run `sh -c`.

## 6. Plugins

The API is versioned (`apiVersion` 1), declarative, and has explicit permissions/capabilities. `PluginManifest::parse` is the only parser: it is used by `PluginRegistry::discover()` and by `tools/plugin_tool.cpp` (`--validate`/`--template`), which also share the 256 KiB limit (`PluginManifest::maxManifestBytes`). `PluginRegistry` stores trust/enabled state in user KConfig; discovery rejects duplicate IDs and the CLI validates one file at a time. `examples/plugins/*.json` are example manifests. **No plugin code is loaded or executed**: native plugins would run with the user's privileges and would require a new security decision and API version (ADR-0001, ADR-0010).

## 7. Concurrency

- The UI thread never waits for processes, long disk I/O, or slow D-Bus operations.
- Activation services report progress (`activationService.layoutProgress`) and results.
- Database operations are short and transactional.
- Cancellation and timeout are part of long-operation contracts; window restore uses a central 20 s default timeout and is all-or-nothing: no window is moved if any selector remains unresolved, weak, or ambiguous.
- The automation engine chains actions with `QTimer::singleShot`, never with synchronous waits; the dispatcher uses `QFileSystemWatcher`/`QTimer` and re-reads the repository before firing. Re-entry and cooldown by key prevent run pile-up. `consentValid()` is the known exception: a short SQLite read on the UI thread (ADR-0009).

## 8. Current code state

Domain, Application, Presentation, and Infrastructure are implemented: `Workspace` with `iconName`, `accentColor`, `tags`, `favorite`, `archived`, `sortOrder`, and `updatedAt`; `Database` with versioned transactional migrations (`schema_migrations`, now up to version 5 in the text above / 6 in current code path as documented by migrations); `ActivationService`, `WindowMatcher` with global assignment and user rules, `WindowStartupTracker`, `InstanceController`, `LayoutCompatibility`, schema 4 serialization (imports 1–4), SQLite repository, and KWin v2 backend with `listDisplays`. Phase 4 adds the form editor and compatible-profile restore (ADR-0008); Phase 5 adds variables, conditions, `AutomationEngine`, `AutomationTriggerDispatcher`, per-action permissions, consent per revision, and safe repeat, with SQLite migration 6 (ADR-0009). Phase 6 adds `GlobalShortcutManager` (KF6::GlobalAccel), the `SettingsModel` facade, the quick-actions menu in `Main.qml`, and the `plugin_tool` CLI with examples — all metadata, no plugin execution (ADR-0010). On clean shutdown, `main.cpp` unregisters services and unloads the script by the full path used at load time, without affecting other scripts.

Phase 12 modularized QML: `Main.qml` is limited to the shell (window, palette, sidebar, StackView, global dialogs, and global shortcut connections); functional areas live in `src/qml/pages/`, the dialogs in `src/qml/dialogs/`, and reusable controls in `src/qml/components/`. Business rules, validation, and repository access stay in C++.
