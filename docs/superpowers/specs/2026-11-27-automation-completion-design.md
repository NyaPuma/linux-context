# Design — Phase 5: automation completion

- Date: 2026-11-28
- Status: accepted (the user delegated the decisions; "keep going to phase 5")
- Related: `docs/ROADMAP.md` Phase 5, ADR-0007, `docs/SECURITY_AUDIT.md`

## Goal

The current engine can run typed actions, record history, accept cancellation, and check consent for `fileAppeared`/`timer`. But triggers never fire on their own, and there are no variables, conditions, per-action permissions, or safe repeat runs. This phase finishes the engine without adding any way to run arbitrary code.

## Goals

- Typed variables with `${name}` substitution in action targets, validated before saving.
- Simple conditions (equality / missing value) checked before each action, with a skip log entry.
- Real triggers: manual, session start, file appeared, and timer — always with consent.
- Per-action permissions and an explicit confirmation for actions that change the environment.
- Safe repeat runs with idempotency, cooldown, and full history.
- Versioned persistence and export that stays compatible with older schemas.

## Non-goals

- Arbitrary expressions/scripting, shell, root, network, or executed plugins.
- Phase 6 (global shortcuts/executed plugins). Phase 4 is already done.

## Approaches

| Option | Decision |
|---|---|
| Data-driven substitution/conditions | **Chosen** — predictable and testable |
| JavaScript/QML expressions | Rejected — runs user code |
| Logic in QML | Rejected — breaks the layer separation |

## Decisions

### 1. Model

- `AutomationVariable {name, kind: Text|Number|Path, value}`. Names match `[A-Za-z_][A-Za-z0-9_]*`. Values are <= 256 chars and may not contain `;`, `|`, backtick, `$()`, `..`, or a newline.
- `AutomationCondition {variableName, op: Equals|NotEquals|IsSet|IsUnset, value}` — no regex, no chained comparisons.
- `AutomationAction` gains `QList<QString> conditions` (ids). The old `QHash<QString, bool> permissions` is replaced by `QStringList requiredPermissions` (validated enum: `launch`, `openUrl`, `setDesktop`) and `bool confirmBeforeRun`.
- `Automation` gains `QList<AutomationVariable> variables`, `QList<AutomationCondition> conditions`, `int triggerIntervalMs`, `QString triggerPath`, `bool consentGiven`, `quint64 consentRevision`.

### 2. Substitution and conditions

`resolveVariables(target, variables)` replaces only `${name}`. Unknown or malformed placeholders fail the action with a log entry (`undefined variable`) and are never left as plain text. `evaluateConditions(action, variables, engineState)` runs before each action; a false condition records "action skipped: condition" and does not run the action. Nothing is evaluated as code.

### 3. Triggers and consent

- `Manual`: the existing `run()`, no extra consent.
- `SessionStart`: a new `AutomationTriggerDispatcher` registers active automations on startup; requires `consentGiven` and `enabled`.
- `FileAppeared`: a `QFileSystemWatcher` on `triggerPath` (absolute, no `..`, inside `$HOME` or the app data folder), with `consentGiven`.
- `Timer`: a `QTimer` with `triggerIntervalMs` between 60,000 and 86,400,000 ms, with `consentGiven`.
- Changing the trigger, path, interval, or actions bumps `consentRevision` and requires fresh consent (the old consent no longer counts).

### 4. Permissions and confirmation

Each action declares `requiredPermissions`; the engine refuses actions without permission granted on the automation (`grantedPermissions`). `setDesktop` still needs an extra confirmation through Preferences. Destructive operations (for now `setDesktop`) show a warning in the UI before saving. No action can raise privileges.

### 5. Safe repeat

`repeat(runId)` only works for a finished run, within 60 s, and creates a **new** run with a new UUID. There is no re-entry for the same automation (`m_activeByAutomation`), there is a 5 s cooldown between runs, and history is limited to 50 entries. A trigger that fires during a run is ignored with a log entry — runs never pile up.

### 6. Persistence and versions

- SQLite migration 6: `automation_variables` and `automation_conditions` tables, plus new columns on `automations` for trigger/consent/permissions; transactional with rollback.
- Export `schemaVersion: 4` with `variables`, `conditions`, `triggerConfig`, `permissions`; import accepts 1–4 and fills in missing fields; future versions are rejected with a clear, actionable message.

### 7. UI

A small extension to `AutomationEditor.qml`: sections for variables, conditions, trigger (with consent), and permissions; a Repeat button in the history list. Validation lives in C++ invokables; empty/error/success states and accessible names are included.

## Builder-check decisions

1. `AutomationCondition` has an `id` (UUID generated in C++ when saving); `AutomationAction.conditions` stores those ids. The `automation_conditions` table uses `id` as its key.
2. `Automation` gains `QStringList grantedPermissions` **and** `int permissionsVersion`. Version 0 = legacy automation (keeps the old behavior, with `setDesktop` still subject to confirmation); version 1 = explicit list and fail-closed. New saves use 1; migration 6 marks existing automations as 0 so they do not break.
3. `FileAppeared` watches the **parent folder** and filters by file name; if the folder does not exist, the state is "trigger path unavailable" with no watcher. `triggerPath` may contain `${...}`, is resolved, and is **revalidated** against `$HOME`/the app data folder after substitution.
4. Consent: `consentRevision` (bumped on any trigger/path/interval/action change) and `consentRevisionAtGrant` (=-1 when invalid). Automatic triggers use the saved consent; `runDraft`/`runSaved` keep the explicit flag, which is only enough when the saved revision is current.
5. `repeat(runId)` is only for `Completed` runs; it refuses `Cancelled`/`Failed`/`Refused` (to prevent consent bypass), rechecks consent, permissions, and cooldown, and requires a fresh confirmation for `setDesktop`. It always creates a new UUID.
6. `SessionStart` registers **all** active automations with valid consent, across all workspaces — there is no "active workspace" concept here. Each one is listed in the UI with its workspace for transparency; without consent it does not fire.
7. `EngineState {QString lastRunStatus; qsizetype lastActionIndex;}` exposes read-only reserved variables `lc.lastRunStatus` and `lc.lastActionIndex` (not user-writable, not user-substitutable).
8. Re-entry key: `automation.id` for saved automations; a stable `draft:<uuid>` for drafts (the same UUID during editing/running). The 5 s cooldown is per key, not global.
9. `Number` must convert with `QString::toDouble()`; `Path` must be absolute and stay inside the allowed roots **after** substitution. Substitution applies to action targets, condition values, and `triggerPath`; every resolved string is revalidated with the character rules before use.

## Verification

Tests for substitution, conditions, each trigger, consent revoked by a change, refused permissions, repeat/cooldown, migration 6/rollback/schema 4; real integration in a Wayland session; dev/release, clang-format/tidy/clazy/qmllint/validators. Nothing is claimed based on a mock backend alone.
