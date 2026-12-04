# Security and privacy

## Principles

- Local-first: personal data stays on the computer.
- No account, cloud, or required telemetry.
- No root service and no `sudo` for normal use.
- Least privilege.
- Explicit confirmation for destructive operations or script execution.

## Processes and commands

- Prefer launching apps by `.desktop` ID or a validated path.
- Use `QProcess` with the program and arguments in separate fields.
- Never join user-provided text into `sh -c`, `bash -c`, or anything similar.
- Show the user the executable, arguments, and working directory before running a custom action.
- Set timeouts and allow cancellation.
- Do not treat app names, paths, or arguments as code.

## Plugins

**In this phase no plugin code is loaded or executed.** The API is declarative: it only reads JSON manifests from `$XDG_DATA_HOME/linuxcontext/plugins/`. Discovery rejects invalid JSON, IDs that are not valid reverse-DNS (at least two labels), `apiVersion` other than `1`, and capabilities outside the recognized list; rejected files are ignored with a log warning, without changing config.

A discovered plugin starts **not trusted and disabled**. `setEnabled` refuses untrusted plugins; trusting does not enable automatically; removing trust disables. Trust only happens after a dialog that shows the declared capabilities and the warning that no native code is loaded. Trust/enabled state is stored only in `$XDG_CONFIG_HOME/linuxcontext-pluginsrc`, with no root privileges and no off-device sending.

A future native plugin would not be isolated just by sitting in a plugins folder: it would run with the account's privileges. Install and enable must keep requiring consent and showing origin, author, and capabilities; loading will require an explicit security decision and a review of this section.

## Import

- Limit import file size: 1 MiB, checked before reading and again in the validator.
- Validate the exact format `org.linuxcontext.workspace` and schema version 1-4 as supported by the importer.
- Reject unknown keys, wrong types, invalid dates, and missing required fields.
- Reject paths that contain `..` and arguments that contain `;`, `|`, `` ` ``, or `$(`.
- Never run scripts found in an imported file and never build shell commands: imported values are just data, stored with prepared statements.
- Import inside a transaction: any failure rolls back every write, leaving existing contexts intact.
- Import adds a context; repeated IDs are rejected instead of replacing existing data.

## D-Bus and Wayland

- Prefer documented APIs.
- Do not open D-Bus services on the network.
- Limit local communication to the interfaces and methods that are needed.
- Do not bypass portal authorization prompts.
- Keep the main process without elevated privileges.

## Automations

- Only typed actions are accepted: `launch`, `delay`, `setDesktop`, and `openUrl`. Any other type is recorded as a failure and not executed.
- Targets are validated before execution: they must not contain `..`, shell characters (`;`, `|`, `` ` ``, `$(`), or a newline. URLs only accept `http`, `https`, `mailto`, and `file` with an existing path. A command line is never built from user data.
- Launches use the `ApplicationLauncher` port with a separate program and arguments; desktop switching requires the configured confirmation and fails explicitly when there is no backend, instead of faking success.
- `fileAppeared` and `timer` triggers only run with explicit consent; without it, the run is refused and audited.
- Every step, failure, cancellation, and final result is stored in SQLite history, written with prepared statements and limited to 50 runs. History survives context removal because it does not use a foreign key to `workspaces`.
- Export keeps the schema 1-4 contract as implemented: local action parameters are not silently invented or executed during import.

## Data

Store the database in the app's user data location. Do not store tokens, passwords, or secrets in plain SQLite. If a credential integration ever exists, evaluate KWallet or Secret Service.
