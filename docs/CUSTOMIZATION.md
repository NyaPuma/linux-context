# Customization and extensibility

Customization should be a product feature, not a pile of scattered options.

## 1. Interface customization

Planned/available areas:

- light, dark, and follow-system themes;
- accent colors and icons per context;
- compact/comfortable density;
- grid or list view;
- context order and grouping;
- configurable global shortcuts;
- panel and quick-action visibility;
- confirmation preferences for each action type.

Use Kirigami/Qt Quick Controls as the base. Only build custom components when the product experience really needs them. Avoid hardcoded colors: use tokens and theme colors.

### Current state

The **Preferências** page already lets you choose:

- theme: `System`, `Light`, or `Dark` (colors read from `Breeze Light` / `Breeze Dark` schemes through `KColorScheme`);
- density: `Comfortable` or `Compact` (spacing and title size);
- context view: `List` or `Grid`;
- confirmation before activating a context;
- local shortcut to activate the first context;
- global shortcut per context (saved with `KF6::GlobalAccel`), in the "Atalhos globais por contexto" section in Preferences — no default shortcut.

Each context card also has an "Acções rápidas" button and a right-click context menu with activate, capture, restore, favorite, duplicate, archive/restore, and remove. The actions use the same dialogs and invokables as the buttons, including activation and removal confirmation. See ADR-0010.

Preferences are saved only in the user file `~/.config/linuxcontextrc`, `[General]` group, with keys `theme`, `density`, `viewMode`, `confirmBeforeActivate`, and `shortcut`. Invalid values read from the file fall back to defaults (`System`, `Comfortable`, `List`, confirmation on, no shortcut). There is no global write, telemetry, or sync.

**Note:** turning confirmation off also removes the resolved-command preview (executable, arguments, and working directory). In that mode, the "Activar contexto" button and the shortcut run actions directly, without opening the "Confirmar acções" window. The launcher still validates, but the user no longer sees what will run before it runs. The default is confirmation on and should not be changed without understanding this effect.

**Known limits:** the `shortcut` key in `~/.config/linuxcontextrc` is still the **local** shortcut (it only works while the app window has focus); global shortcuts are saved by KDE's `kglobalacceld` and appear in Preferences, not in that file. There is no default global shortcut, sequences already taken by other apps are rejected without stealing them, and activation through a global shortcut goes through the same preview/confirmation dialog. Since Phase 11, external changes announced by `KGlobalAccel` are mirrored in real time with no polling and no write to the daemon (ADR-0013); real evidence is in an isolated KWin (`virtual`), so the live-session kcm is still to validate. Each context stores **one** global sequence: `sync()` reads only the first one returned by `KGlobalAccel` and ignores the rest. Archiving or removing a context clears that context's shortcut — it is not preserved for a possible restore. The `org.kde.desktop` style uses Plasma's global palette for some controls, and modal dialogs are separate windows, so those elements do not change when the app theme changes; the app applies the chosen palette to the `QApplication` palette and to the `Kirigami.Theme` tokens on pages.

## 2. Context customization

Each context should be able to define:

- name, description, icon, color, and tags;
- apps, arguments, and working directories;
- files, folders, and URLs;
- window layout and target per monitor;
- preferred virtual desktop;
- automations on activate and deactivate;
- behavior when an app is not installed;
- launch order and delays between actions.

## 3. Plugin model

### Current state (Task 10)

The API is **declarative only**: the app reads metadata from JSON manifests and **does not load or run plugin code in this phase**. There are no runnable extension points, no dynamic libraries, and no plugin scripts.

Each manifest in `$XDG_DATA_HOME/linuxcontext/plugins/*.json` (by default `~/.local/share/linuxcontext/plugins/`) must provide:

- `id`: reverse-DNS identifier with at least two labels (for example `org.example.clock`);
- `name`, `version`, `author`, `license`: required text;
- `apiVersion`: currently only version `1` is compatible;
- `capabilities`: list of recognized capabilities — `workspace.read`, `workspace.write`, `window.list`, `window.move`, `desktop.switch`, `app.launch`, `automation.run`;
- `description`: optional.

Example:

```json
{
  "id": "org.example.clock",
  "name": "Focus clock",
  "version": "1.2.0",
  "author": "Ana Example",
  "license": "MIT",
  "apiVersion": 1,
  "capabilities": ["window.list", "app.launch"],
  "description": "Shows the time in the context"
}
```

Manifests with an invalid ID, incompatible `apiVersion`, unknown capability, wrong types, or invalid JSON are rejected and ignored during discovery (with a warning in the app log). The origin shown in the UI is the discovered file path.

The **Plugins** page lists origin, author, license, API version, and capabilities. Trust requires confirming a dialog with an explicit warning; trust **does not enable** the plugin. Trust and enabled state are stored only in `$XDG_CONFIG_HOME/linuxcontext-pluginsrc` (`[Plugins][id]` groups), with no root, telemetry, or sync. Removing trust disables it immediately.

Tools and examples are already available: `build/dev/bin/plugin_tool --validate <file>` (validates with the same parser and 256 KiB limit) and `--template <id> <name>` (generates a starter manifest), plus the examples in `examples/plugins/`; see `docs/PLUGIN_DEVELOPMENT.md`.

Still to do: declarative plugin configuration, typed actions, error/timeout policy docs, and — in a future phase, with consent and a security review — native plugin loading. Native plugins run with the user's privileges and should keep being treated as trusted software.

## 4. Import and export

Use a versioned declarative format. Conceptual example:

```json
{
  "format": "org.linuxcontext.workspace",
  "schemaVersion": 1,
  "workspace": {
    "name": "Development",
    "description": "Code projects and tools",
    "launchEntries": [],
    "windowLayout": null,
    "automations": []
  }
}
```

Import must validate size, version, types, paths, arguments, and allowed actions before changing the database. Import must be transactional.

## 5. Advanced configuration

Simple preferences can be edited in the UI. For power users, consider a config-editing mode with validation, field docs, and a reset button. Do not expose internal options without explaining what they do.
