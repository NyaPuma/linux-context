# Design — Phase 9: Release Candidate

- Date: 2026-11-29
- Status: accepted (detailed goal; decisions delegated to the engineer)
- Related: docs/ROADMAP, TESTING, INTEGRATION_PROCEDURE, SECURITY_AUDIT, RELEASE_CHECKLIST, RELEASE_PROCESS, capability-matrix, ADR-0007..0011

## Goal

Bring the project to a technical Release Candidate state for Plasma 6/Wayland by fixing integrity, automation repeat, permissions, real validation, QML, and CI issues. Do not publish a release, tag, signature, or change identity.

## Goals

1. Atomic persistence for layout drafts, with isolated workspace scope and useful SQLite errors.
2. Automation repeat after restart, always reading the current automation from the DB.
3. A tested permission model for the data directory/SQLite files/KConfig, with no global umask.
4. Revalidate real KWin restore and screen profiles; keep the backend boundary and fail-closed behavior.
5. Fix the `Light` theme in the editor and cover QML interactions with practical tests.
6. Full CI: Debug + Release, format, tidy, qmllint, metadata, manifests.
7. Docs consistent with the code and a checklist with blockers clearly labeled.

## Non-goals

Publish, create a tag, sign artifacts, change `Linux Context`/`org.linuxcontext.LinuxContext`/`linuxcontext.org`, enable Sway/Hyprland/GNOME backends in production, native plugins, root/shell/network.

## Approaches

| Area | Choice | Rejected alternative |
|---|---|---|
| A1 | One transactional repository method; upsert every item in the draft, without deleting omitted ones | Several independent transactional calls (not atomic) |
| A1 failure | SQLite trigger in the test to abort the second write | Production-only failure-injection flag |
| A2 | 0700 data directory, 0600 files, symlink checks; pre-create sidecars when possible; keep global umask unchanged | Change the process umask (affects other components) |
| B1 | Migration 7 with source columns in `automation_history`; repeat loads the current automation from the DB | Store an executable payload in history |
| B3 | Measure read cost; change only if there is proven latency | Make everything async without evidence |
| C | Run the real procedure with windows launched by the test; virtual KWin for reproducible cases | Use a fake backend as proof |
| D | Fix control palette through QML `palette` + validate in Wayland; Qt Quick Test only for stable logic | Pixel/coordinate tests |
| E | Workflow with two jobs (Debug/Release) and explicit validations | "release preset" configured but with no build/test |

## Detailed decisions

### A1 — Draft transaction
`WorkspaceRepository::saveLayoutDraft(workspaceId, profiles, userRules)` runs DELETE+INSERT for each record in a single transaction with rollback on any failure. Provided IDs are validated against the workspace (a new UUID is used if invalid/belongs to another workspace); `workspaceId` is always the one from the call. Explicit removal stays in `removeProfile`/`removeUserRule` — profiles missing from the draft are **not** deleted, preserving the current contract.

### A2 — Permissions
`Database::open()` checks that the data directory is not a symlink, creates the directory with 0700, and applies 0600 to the main file and to `-wal`/`-shm` after opening in WAL mode. `Settings` applies 0600 after `sync()`. Failures are reported by `qWarning` and through the init error when they prevent opening. If SQLite recreates sidecars later, that limit is documented — the global umask is not changed.

### B1 — Persistent repeat
Migration 7 adds `source_workspace_id` and `source_automation_id` to `automation_history` (DEFAULT ''). `saveRun()` stores those IDs for runs of saved automations. `repeat(runId)` requires `Completed` state, saved sources, an automation that exists in the DB, `enabled`, current consent, and valid permissions and actions; it fails closed with a message. Drafts are still not repeatable. The new run gets its own UUID. Old history with no source is not repeatable (explicit explanation).

### B2 — Triggers
`SessionStart` still means "Linux Context app startup", never system login. `FileAppeared` uses the canonicalized parent folder, dedupes events, and reports `addPath()` failure; `Timer` validates limits and replaces old timers in the registry. Revoked consent prevents firing.

### B3 — GUI thread
Measure `consentValid()`/`allowedNow()` with QElapsedTimer in a test; if <1 ms typical, keep it synchronous (and critical for immediate revocation) and document the measurement.

### C — Real restore
Use `session_connect`, windows launched only by the procedure, XDG isolation, `window_geometry` before/after, real screenshots. For `listDisplays`/profiles, use a two-screen virtual KWin if the live session cannot be restarted; label it `virtual`, never physical.

### D — QML
Apply an explicit `palette` to editor controls from `SettingsModel` colors, making sure contrast works in the `Light` theme. Qt Quick Test: integrate it only if `Qt6::QuickTest` exists and the tests are stable; focus on validation/removal/confirmation, not pixels.

### E — CI
Add configure/build/ctest for Release, `qmllint` with a path fallback, validation of every example manifest through `plugin_tool --validate`, and the JSON/YAML checks already present. Do not suppress new warnings.

## Builder-check decisions

1. **Consent on repeat after restart:** DECISION — `repeat()` ALWAYS uses the current state of the saved automation (`enabled` + `consentValid()`), ignoring the boolean from the original run. This allows repeating after revoking and giving explicit consent again, and it matches "load the current automation, not an old copy". The in-session path will also be updated.
2. **Acceptance bar for C:** DECISION — look for at least ONE profile restore with exact before/after geometry in a two-screen virtual KWin. If the session does not allow it, record `listDisplays` + fail-closed refusal as partial evidence and keep "profile restore in real KWin" as `unverified`, without declaring RC complete on that point.
3. **Pre-existing data directory:** DECISION — tighten permissions to 0700 on the app-specific data directory (`AppDataLocation`), never on user-controlled parent dirs (`XDG_DATA_HOME`), and reject a symlink on that directory. `setPermissions` failure is reported.
4. **`Light` theme scope:** DECISION — investigate in the real compositor; fix `LayoutEditor.qml` first (the documented symptom), and extend to other pages only if the same symptom is observed. Prefer a global fix through shared palette/QML over duplicating bindings, with no large redesign.
5. **Decisions:** DECISION — new `ADR-0012-release-candidate.md` for A1/A2/B1 and cross-references in ADR-0007/0008/0009, without rewriting earlier decisions.

## Verification

All commands and real outputs go into `docs/TESTING.md`; screenshots only from a real session; blockers (hardware, credentials) stay explicit.
