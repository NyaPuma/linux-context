# Migration and compatibility — Linux Context 0.1.0

## Scope

Two versioned formats are different and **must not** be confused:

1. **Local SQLite database** — `linux-context.sqlite3` in the directory returned by `QStandardPaths::AppDataLocation`; numbered migrations **1 to 8**.
2. **JSON export files** — format `org.linuxcontext.workspace`, with `schemaVersion` **1 to 5**; the current export always writes **5**.

There is no earlier public release: 0.1.0 is the first one. The upgrade tests build representative old databases by hand and apply migrations up to the current version, checking preserved data and rollback behavior. See `tests/tst_schema_migrations.cpp`.

## SQLite migrations 1 → 8

All migrations run inside **one transaction**; the applied version is recorded in `schema_migrations` with a UTC timestamp. Migration is idempotent: versions already recorded are skipped and timestamps do not change.

| Version | Change | What is preserved |
|---|---|---|
| 1 | Creates `workspaces` (`id`, `name`, `description`, `created_at`) | Initial structure. |
| 2 | Adds workspace metadata columns and creates `launch_entries`, `window_layouts`, and `automations` (FK to `workspaces`, `ON DELETE CASCADE`) | Existing workspace rows keep id, name, description, and `created_at`; new columns get defaults. |
| 3 | Creates `automation_history` | Existing data unchanged. |
| 4 | Adds `window_layouts.identity_version` and rewrites legacy window rows to include a `selector` with `legacyWindowId` | Old window fields are kept; rewritten rows get `identity_version = 1`. |
| 5 | Creates `layout_profiles` and `match_rules` (FK only to `workspaces`, `ON DELETE CASCADE`) | Profiles/rules belong to the workspace; nothing is deleted on recapture. |
| 6 | Extends `automations` with trigger/consent/permission columns and creates `automation_variables`/`automation_conditions` (PK on `id`, FK to `automations`, `ON DELETE CASCADE`) | Existing v5 automations remain in legacy mode (`permissions_version = 0`, no granted consent). |
| 7 | Ensures `automation_history` exists and adds `source_workspace_id`/`source_automation_id` columns | Existing history rows remain, with empty source IDs (not repeatable across restart). |
| 8 | Adds `layout_profiles.displays` (`TEXT`, default `[]`) and converts legacy scalar output columns into a legacy display snapshot | Existing profiles keep their rules/output identity; legacy rows get a synthesized single-display snapshot. |

On startup, pending migrations are applied before the UI opens; if that fails, the app logs the initialization error and exits with code 1. SQLite and config files are created with `0600` permissions in **best-effort** mode: if permission application fails, the app logs a warning and continues.

### Rollback on failure

- Any migration error aborts the whole transaction: no column, table, or row is left half-written, and the applied-version list returns to its previous state. There is no "undo migration" button in the UI.
- Migration failures are covered by tests (including corrupt JSON rollback and blocked migration cases in `tests/tst_schema_migrations.cpp`).
- Manual recovery: stop the app, restore the database backup (including `-wal`/`-shm` files if they exist), and try again. If the error persists, report the exact message; do not edit the database manually without a backup.

## JSON export — schemas 1 to 5

| Schema | Added content | Compatibility |
|---|---|---|
| 1 | Context, launch entries, window layout, and automations | Accepted on import. |
| 2 | `selector` per window (persistent identity) | Accepted; old layouts are migrated on import and by migration 4. |
| 3 | `profiles` and `matchRules` in the context | Accepted. |
| 4 | Automation variables, conditions, triggers, and permissions | Accepted. |
| 5 | Full layout profile display topology (`displays`) for multi-monitor capture/restore | Accepted; this is the version written by the current export. |

Import rejects `schemaVersion` outside `1..5` with an explicit message, requires `format` to equal `org.linuxcontext.workspace`, validates exact keys and types, limits the file to 1 MiB, and uses a transaction: an invalid file does not change the database.

## Before upgrading

1. Close the app.
2. Export important contexts as JSON.
3. Copy `linux-context.sqlite3` and any `-wal`/`-shm` files from the `AppDataLocation` directory.
4. Upgrade and open the app; pending migrations apply automatically.
5. If something fails, restore the backup and report the exact error.

## Verification status

- `unit-tested`: migration/rollback coverage in `tests/tst_schema_migrations.cpp` and JSON round-trip/validation in `tests/tst_workspace_serializer.cpp`.
- `actual compositor verification`: only the specific KWin Wayland scenarios recorded in `docs/TESTING.md` / `docs/capability-matrix.md`.
- `unverified`: upgrade from a database published by an earlier real release (none exists), and multi-physical-monitor/mixed-scaling restore behavior.
