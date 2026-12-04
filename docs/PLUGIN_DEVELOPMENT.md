# Plugin development

The Linux Context plugin API is **declarative**. A plugin is just a JSON manifest with metadata; **no native code is loaded or executed** (ADR-0001, `SECURITY_AUDIT.md`). The examples in `examples/plugins/` are data, not programs: copy one of them as a starting point.

## Manifest

The file must be a JSON object with these fields:

| Field | Type | Rule |
| --- | --- | --- |
| `id` | string | Required. Reverse-DNS with at least two labels, starting with a letter; letters, digits, `_`, and `-` are allowed; no spaces and no `../`. Maximum 255 characters. Example: `org.example.report`. |
| `name` | string | Required. Short name shown in the UI. |
| `version` | string | Required. Plugin version, for example `0.1.0`. |
| `author` | string | Required. Author or organization. |
| `license` | string | Required. License identifier, for example `MIT`. |
| `apiVersion` | number | Required. Must be `1`. Future versions will need a new API version. |
| `capabilities` | string array | Required. List of declared capabilities; names outside the known list are rejected. |
| `description` | string | Optional. Text shown on the **Plugins** page. |

Capabilities recognized in API 1: `workspace.read`, `workspace.write`, `window.list`, `window.move`, `desktop.switch`, `app.launch`, `automation.run`. Only declare what the plugin actually describes: the list is shown to the user in the trust dialog.

Minimal example:

```json
{
  "id": "org.example.report",
  "name": "Report",
  "version": "0.1.0",
  "author": "Ana Example",
  "license": "MIT",
  "apiVersion": 1,
  "capabilities": ["workspace.read"]
}
```

## Command-line tool

The `plugin_tool` CMake target (built as `build/dev/bin/plugin_tool`) uses the exact same `PluginManifest::parse` parser and the same `PluginManifest::maxManifestBytes` constant (256 KiB) as the app. That means `--validate` applies the same size limit and field rules as discovery:

```sh
plugin_tool --validate examples/plugins/read-only.json   # exit 0 if valid, 1 if invalid
plugin_tool --template org.example.report "Report"      # writes JSON to standard output
```

`--validate` prints the error and file path to standard error when it fails, including files larger than 256 KiB (the CLI checks the size before `readAll()`). `--template` validates `id` and `name` with the same parser, uses `version=0.1.0`, `license=MIT`, `apiVersion=1`, `capabilities=["workspace.read"]`, and `author=$USER` (or `desconhecido` if `USER` is empty). No arguments or an invalid argument ends with `exit 1`. The tool does not load or run plugin code. **Duplicate ID** rejection happens only during discovery, which compares multiple files; the CLI validates one manifest at a time and does not keep that set.

## Install and trust

1. Put the manifest in `$XDG_DATA_HOME/linuxcontext/plugins/` with a `.json` extension (by default `~/.local/share/linuxcontext/plugins/`). Files larger than 256 KiB or with a duplicate ID are ignored with a warning in the logs.
2. On the **Plugins** page, a discovered plugin shows up as **not trusted and disabled**, with its origin, author, and capabilities. Review that information before going further.
3. Trusting requires an explicit confirmation in a warning dialog. Trusting **does not enable** the plugin.
4. Enable the plugin separately. Removing trust disables it automatically.
5. State is stored only in `$XDG_CONFIG_HOME/linuxcontext-pluginsrc`, with permissions limited to the user. There is no root use, no network access, no telemetry, and no remote sync.

Because no code is executed in this phase, trusting and enabling only record that you accepted the metadata; they do not open system permissions or run automatic actions. Any future support for native plugins will need an explicit security decision, a new API version, and a review of `docs/SECURITY.md`.
