# Phase 14 — Sway Environment Audit

Date: 2026-12-02
Worktree: `/home/puma/.local/share/opencode/worktree/c6eb2c/phase14-sway-backend`
Branch: `phase14-sway-backend`

## Local environment

Commands run:

```bash
echo "SWAYSOCK=${SWAYSOCK:-}" 
echo "XDG_SESSION_TYPE=${XDG_SESSION_TYPE:-}"
command -v sway >/dev/null && sway --version || echo "sway not installed"
command -v swaymsg >/dev/null && swaymsg -t get_version || echo "swaymsg unavailable"
```

Output:

```text
SWAYSOCK=
XDG_SESSION_TYPE=wayland
sway not installed
swaymsg unavailable
```

Result: **no real Sway session in this environment** (`SWAYSOCK` unset, `sway`/`swaymsg` not installed). Any Sway IPC write/capture/restore behavior remains `unverified` in production here; the fake IPC server used by tests is never real compositor proof.

## Official Sway IPC references consulted

- Arch Linux man page: <https://man.archlinux.org/man/extra/sway/sway-ipc.7.en> (package `extra/sway` 1:1.12-4, manual date 2026-06-23, fetched 2026-12-02).
- Upstream source document: <https://github.com/swaywm/sway/blob/master/sway/sway-ipc.7.scd> (fetched 2026-12-02).

## Relevant IPC semantics (from sway-ipc.7)

### Framing (i3-ipc compatible)

Messages/replies are: `<magic-string> <payload-length> <payload-type> <payload>`.

- `<magic-string>`: `i3-ipc`
- `<payload-length>`: 32-bit integer, native byte order
- `<payload-type>`: 32-bit integer, native byte order
- Reply payload is valid serialized JSON.

Socket discovery: `SWAYSOCK` (and `I3SOCK` for i3 compatibility), or `sway --get-socketpath`.

### Message types relevant to Phase 14

| Type | Name | Purpose |
|---:|---|---|
| 0 | `RUN_COMMAND` | Runs the payload as sway commands |
| 1 | `GET_WORKSPACES` | Get the list of current workspaces |
| 3 | `GET_OUTPUTS` | Get the list of current outputs |
| 4 | `GET_TREE` | Get the node layout tree |
| 7 | `GET_VERSION` | Get the version of sway that owns the IPC socket |

### `RUN_COMMAND` (type 0)

- Request payload: sway command(s) as text.
- Reply: JSON array, one object per parsed command.
- Each object has `success` (boolean). On failure it may include `error` (human-readable) and `parse_error` (boolean; true when command unknown/unparseable).

Example from docs:

```json
[
  { "success": true },
  { "success": false, "parse_error": true, "error": "Invalid/unknown command" }
]
```

### `GET_WORKSPACES` (type 1)

Reply array objects include: `num` (integer, -1 for non-numeric names), `name`, `visible`, `focused` (focused by default seat `seat0`), `urgent`, `rect` (`x`,`y`,`width`,`height`), `output`.

### `GET_OUTPUTS` (type 3)

Reply array objects include: `name` (DRM connector name), `make`, `model`, `serial`, `active`, `power` (`dpms` deprecated), `primary` (false for i3 compat), `scale`, `subpixel_hinting`, `transform`, `current_workspace`, `modes` (`width`,`height`,`refresh`), `current_mode`, `rect`, `hdr`.

### `GET_TREE` (type 4)

Reply is a node tree. Relevant node properties include: `id`, `name`, `type` (`root|output|workspace|con|floating_con`), `layout`, `rect`, `focused`, `focus` (child IDs in focus order), `nodes`, `floating_nodes`, `app_id` (xdg-shell), `pid`, `visible`, `shell` (`xdg_shell|xwayland`), `window_properties` (xwayland: `title/class/instance/window_role/window_type/transient_for`), `fullscreen_mode`, `floating`, `sticky`, `marks`.

### `GET_VERSION` (type 7)

Reply object includes: `major`, `minor`, `patch`, `human_readable`, `loaded_config_file_name`. Useful for capability/compatibility checks; must be treated as untrusted data from a local socket.

## Notes for implementation

- Validate all IPC JSON and socket data as untrusted input.
- `RUN_COMMAND` success is per command; callers must inspect every element, not only transport success.
- Output/workspace/window identity and geometry fields come from compositor state; no production capability should be announced without real-session verification.
- This audit records documentation and local environment only; it does not prove Sway backend behavior.
