# Migration and compatibility — Linux Context 0.1.0

## Scope

Two versioned formats are different and **must not** be confused:

1. **Local SQLite database** — `linux-context.sqlite3` in the directory returned by `QStandardPaths::AppDataLocation`; numbered migrations **1 to 6**.
2. **JSON export files** — format `org.linuxcontext.workspace`, with `schemaVersion` **1 to 4**; the current export always writes **4**.

There is no earlier public release: 0.1.0 is the first one. So there is no "official" v1 database to pull a real migration from. The upgrade test builds a **representative** v1 database by hand, with three workspaces (including an empty description and accented/Unicode text), applies every migration up to v6, and checks the data. See `tests/tst_schema_migrations.cpp`, slots `upgradesRepresentativeV1DatabaseThroughV6()` and `recoversFromCorruptLayoutRowWithRollback()`. The v1 fixture has no registered version (no row in `schema_migrations`), so the slot proves the transition from a v1-shaped structure to v6 and the re-application of migration 1; resume paths with a version already recorded are covered by the v3/v4 fixtures in rollback slots; there is no published v1 database.

## SQLite migrations 1 → 6

All migrations run inside **one transaction**; the applied version is recorded in `schema_migrations` with a UTC timestamp. Migration is idempotent: versions already recorded are skipped and timestamps do not change.

| Version | Change | What is preserved |
|---|---|---|
| 1 | Creates `workspaces` (`id`, `name`, `description`, `created_at`) | Initial structure. |
| 2 | Adds to `workspaces` the columns `icon_name`, `accent_color`, `tags`, `favorite`, `archived`, `sort_order`, `updated_at` with defaults; creates `launch_entries`, `window_layouts`, and `automations` with a foreign key to `workspaces` (`ON DELETE CASCADE`) | Existing rows keep id, name, description, and `created_at`; new columns get `''`, `''`, `'[]'`, 0, 0, 0, `''`. |
| 3 | Creates `automation_history` | New history, with no change to old data. |
| 4 | Adds `window_layouts.identity_version` (INTEGER, default 0, NOT NULL) and rewrites each legacy `windows` row by adding a `selector` with `legacyWindowId` from the old `windowId` | Old fields of each window, including extras, are kept; `identity_version` becomes 1 on rewritten rows. |
| 5 | Creates `layout_profiles` and `match_rules`, with a foreign key to `workspaces` (`ON DELETE CASCADE`) | Profiles and rules now belong to the workspace, not to the volatile `window_layouts` row; nothing is deleted on recapture. |
| 6 | Adds to `automations` the columns `trigger_path`, `trigger_interval_ms`, `consent_given`, `consent_revision`, `consent_revision_at_grant`, `granted_permissions`, and `permissions_version`; creates `automation_variables` and `automation_conditions` (PK on `id`, FK to `automations`, `ON DELETE CASCADE`, unique names per automation) | v5 automations are preserved in legacy mode: `permissions_version = 0`, `consent_given = 0`, `consent_revision_at_grant = -1`, `granted_permissions = '[]'`. |

On startup, pending migrations are applied before the UI opens; if that fails, the app logs `Falha ao inicializar a base de dados: <motivo>` and exits with code 1. SQLite and config files are created with `0600` permissions in **best-effort** mode: if `QFile::setPermissions` fails, the app logs the warning `Falha ao aplicar 0600: <caminho>` and continues (the permission is not an absolute guarantee).

### Rollback on failure

- Any migration error aborts the whole transaction: no column, table, or row is left half-written, and the applied-version list goes back to its previous state. There is no "undo migration" button in the UI.
- Verified error case: a `window_layouts.windows` row with corrupt JSON aborts migration 4 with `Migração 4: JSON inválido`; `schema_migrations` stays at `{1,2,3}`, the `identity_version` column is not created, and the corrupt text and workspaces remain intact. The same pattern is tested with triggers that block migrations 4, 5, and 6 (`migration4RollsBackOnFailure`, `migration5RollsBackOnFailure`, `migration6RollsBackOnFailure`).
- Manual recovery: stop the app, restore the database backup (including `-wal`/`-shm` files if they exist), and try again. If the error persists, report the exact message through the bug channel; do not edit the database with random commands without a backup.

## JSON export — schemas 1 to 4

| Schema | Added content | Compatibility |
|---|---|---|
| 1 | Context, launch entries, window layout, and automations | Accepted on import. |
| 2 | `selector` per window (persistent identity: `legacyWindowId`, appId/class/role/title) | Accepted; old layouts are migrated on import and by SQLite migration 4. |
| 3 | `profiles` and `matchRules` in the context | Accepted; export/import preserves profiles and rules. |
| 4 | Automation variables, conditions, triggers, and permissions | Accepted; this is the version written by the current export. |

Import rejects `schemaVersion` outside `1..4` with an explicit message, requires the `format` field to equal `org.linuxcontext.workspace`, validates exact keys and types, limits the file to 1 MiB, and uses a transaction: an invalid file does not change the database. Per-window `desktop`/`screen` fields are optional to accept old exports; invalid values fail instead of being silently ignored.

## Before upgrading

1. Close the app (the KWin script is unloaded on clean shutdown).
2. For each important context, use **Exportar** on the card and save the JSON.
3. Also make a copy of `linux-context.sqlite3` and the `-wal`/`-shm` files from the `AppDataLocation` directory.
4. Upgrade the app and open it: pending migrations apply automatically. Check contexts, actions, and, if present, profiles/rules and automations.
5. If something fails, restore the copy and report the error with the exact message.

## Verification status

- `ctest --preset dev`: **21/21**, including `schema-migrations` with the two new upgrade and recovery slots (the CTest target count did not change).
- `unit-tested`: v1→v6 upgrade with data preserved, defaults for new columns, rollback on corrupt JSON and blocked migrations, legacy layout migration to v4, v4→v5 and v5→v6 preservation, and export/import round trip.
- **Not verified:** upgrade from a database published by an earlier version (that version does not exist), profile restore on real KWin, and migrations run on other compositors. See `docs/capability-matrix.md` and the four evidence levels in `docs/RELEASE_NOTES.md`.
