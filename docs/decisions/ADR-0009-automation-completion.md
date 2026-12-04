# ADR-0009 — Automation completion: data, consent, and safe repetition

- Status: accepted
- Date: 2026-11-28
- Related: Phase 5 design and plan in `docs/superpowers/specs/2026-11-27-automation-completion-design.md`,
  `docs/ROADMAP.md`, ADR-0007, `docs/SECURITY_AUDIT.md`, `docs/TESTING.md`,
  `docs/capability-matrix.md`
- RC update (2026-11-29): decisions and outcome for Phase 9 are in `docs/decisions/ADR-0012-release-candidate.md`; the text below records the original decision.

## Context

Before Phase 5, the engine ran typed actions, recorded history, and refused triggers that were missing consent, but triggers did not fire on their own. There were no variables, conditions, per-action permissions, or auditable repetition. Phase 5 completes the engine without adding expressions, scripting, shell, root, network access, or plugin execution. All decision logic stays in C++; QML remains focused on presentation and building drafts.

## Decision

### 1. Data-driven variables and conditions

`AutomationVariable {id, name, kind: Text|Number|Path, value}` accepts names matching `[A-Za-z_][A-Za-z0-9_]*` and values up to 256 characters, with no `..`, `;`, `|`, `` ` ``, `$(`, or newline. `Number` requires a finite `toDouble()`; `Path` requires an absolute path inside `$HOME` or the app data folder. `resolveVariables()` replaces only `${name}` in action targets, condition values, and `triggerPath`; unknown or malformed placeholders fail the action with a log entry, never as text. Both the input **and** the resolved string are revalidated, and a `Path` is revalidated after substitution.

`AutomationCondition {id, variableName, op: Equals|NotEquals|IsSet|IsUnset, value}` has no regex, no chained comparisons, and no expressions. Conditions are identified by **id** (a UUID minted in C++ when saving), and `AutomationAction.conditions` stores those ids — not expression text and not indexes. A false condition records "action skipped: condition" and skips the action; an invalid id, variable, or value fails closed with a log entry. `lc.lastRunStatus` and `lc.lastActionIndex` are reserved names, provided by `EngineState` for read-only use and not replaceable by user variables. We rejected JavaScript/QML expressions: that would be user code execution and would break the layer separation.

### 2. Real triggers and consent by revision

`registerTriggers()` walks **all** workspaces — there is no concept of an active workspace — and only registers automations that are `enabled` with `consentGiven && consentRevisionAtGrant == consentRevision`. Each registration is listed in the UI with its workspace and an explicit state (`active`, `trigger path unavailable`, `trigger path invalid`, `trigger interval invalid`).

- `SessionStart` fires on registration and is global by design: we do not invent a current workspace. Only app startup calls `registerTriggers(true)`; the editor calls `registerTriggers(false)` when saving, to rebuild watchers without re-running sessions.
- `FileAppeared` resolves `${name}` in `triggerPath`, revalidates the result (including allowed root after substitution and symlink canonicalization), and watches the **parent folder** with `QFileSystemWatcher`, filtering by file name. A file that already exists at registration time is marked as seen; only a new appearance fires. A missing folder or a failed `addPath()` results in `trigger path unavailable`, with no watcher.
- `Timer` uses a periodic `QTimer` and accepts only intervals between 60,000 and 86,400,000 ms; values outside that range become `trigger interval invalid` and do not create a timer (they are not silently clamped).
- `Manual` keeps the previous contract; extra consent is still required by the engine for `FileAppeared`/`Timer` and by the dispatcher for all automatic triggers.

Any change to the trigger, path, interval, actions, variables, conditions, or permissions bumps `consentRevision` and forces `consentGiven=false` and `consentRevisionAtGrant=-1`. Only a **second** save, with no changes, can grant consent for the new revision. Before each automatic fire, the automation is re-read from the repository: a later revocation or disable blocks the fire. `AutomationEngine::consentValid()` is the single source of truth for that rule in the UI. The editor calls `registerTriggers(false)` after saving to apply config changes without firing `SessionStart` again.

### 3. Per-action permissions and confirmation

`AutomationAction` now has `requiredPermissions` (validated names: `launch`, `openUrl`, `setDesktop`) and `confirmBeforeRun`; `Automation` now has `grantedPermissions` and `permissionsVersion`. Version **0** is the legacy mode for migrated automations: it keeps the old behavior, with `setDesktop` still subject to confirmation. Version **1** is the explicit, *fail-closed* list: every required permission must be granted; an empty list does not require any grant. New saves always use 1. The UI shows a warning before saving a `setDesktop` action ("changing the desktop requires confirmation and changes the environment"). No action can elevate privileges, and `setDesktop` still fails explicitly while there is no desktop backend.

### 4. Safe repetition and history

`repeat(runId)` only accepts `Completed` runs: it refuses `Cancelled`/`Failed`/`Refused`, creates a **new** UUID, and re-reads the saved automation to re-check consent, permissions, and cooldown. `Cancelled`/`Failed`/`Refused` runs cannot be reused to bypass consent. The re-entry key is `automation.id` for saved runs and a stable `draft:<uuid>` for drafts; the 5 s cooldown is per key and uses a monotonic clock. A trigger during a run is refused with a log entry, never queued. History is capped at 50 runs and is persisted. Drafts are refused on purpose: there is no saved record to re-read.

### 5. Versioned persistence

SQLite migration **6**, transactional with rollback, creates `automation_variables` and `automation_conditions` (PK on `id`, `UNIQUE(automation_id, name)` for variables, FK `ON DELETE CASCADE`) and adds the trigger/consent/permission columns to `automations`. Preserved v5 rows get `permissions_version = 0` by default, so existing automations do not break. Tests: `migration6PreservesV5AutomationsAsLegacy` and `migration6RollsBackOnFailure`.

Export uses `schemaVersion: 4` with `variables`, `conditions`, `triggerConfig`, and `permissions`; actions gain `conditions`, `requiredPermissions`, and `confirmBeforeRun`. Import accepts 1–4, migrates missing fields to legacy defaults, and rejects future versions with an actionable message. Keys are closed and types are strict in the new sections. Import validation checks for dangling references (a condition with a different `automationId`, a missing variable, or a condition id referenced by an action with no matching condition) before any write (`rejectsDanglingAutomationReferences`). See ADR-0006 and ADR-0008 for earlier versions.

## Limitations and accepted risk

- **Orphan ids in legacy records on re-save:** `validConditionReferences()` also runs in the editor save path (`saveAutomationDraft`). An old automation with orphan condition ids is refused with an actionable message instead of being silently cleaned up; migration 6 does not sanitize this. There is no data migration for this case — the user must remove the reference or recreate the condition. `unit-tested`; no real data from a released version to confirm how often it happens.
- **Draft consent refused by design:** repeating a draft run returns "Cannot repeat a draft run. Save the automation first." (`draftRepeatIsRefusedInProduction`); this is a security decision, not a pending defect.
- **Repeat after engine restart:** history comes from the database, but the run source (`m_runSources`) lives in memory. After a restart, `repeat()` refuses the run even if it is `Completed`. Persisting the run source would require a new column/migration and is out of scope for this phase.
  > **Superseded by ADR-0012 (B1):** migration 7 persists the source; `repeatWorksAfterEngineRestart()` passes with current consent.
- **Imprecise consent warning for a new automation:** the message "Configuration changed: consent revoked. Authorize and save again." also appears on the first save of a new automation with a trigger that requires consent, when nothing changed. The behavior (requiring consent) is correct; the text is misleading.
- **Synchronous reads in the UI:** `consentValid()` does a short SQLite read from QML on the UI thread. The query is local and small, but it is not async — if the repository gets slow, it can delay a frame. It was not measured under load.
  > **Superseded by ADR-0012 (B3):** measured at 0.115 ms/read; kept synchronous on purpose.
- **Static registrations:** after `registerTriggers(false)`, changing the trigger/path/interval revokes consent and re-reading blocks fires, but only a new `registerTriggers(false)` call (the editor does it on save) applies the new watcher type. There is no automatic hot reload.
- **Global `SessionStart`:** it fires all active automations with valid consent, across all workspaces. The UI lists the workspace for each registration for transparency; there is no active-workspace filter in this phase.
- **No plugin execution and no global shortcuts:** the plugin API is still declarative and the shortcut is app-local only. No plugin code is loaded (Phase 6, out of scope).
  > **Superseded by ADR-0010 / Phase 10 Task 8:** global shortcuts exist and go through the confirmation dialog; no plugin is executed (unchanged).
- **No new physical monitor:** no new capture was made in Phase 5; the visual evidence is from Phase 4 and from the editor flow on real Wayland recorded in the Task 4 report. No fake-backend result is presented as compositor proof.
- **Analysis tools:** `clang-tidy` with the original `compile_commands.json` exits with code 1 because of `unknown argument: '-mno-direct-extern-access'` (a GCC-only flag), with 0 code errors. The filtered compile DB, the same one used in CI, finishes with no errors; the real count is in `docs/TESTING.md`.

## Final-round fixes (2026-11-28)

- **Repeated fire on save:** `registerTriggers(bool fireSessionStart)` separates watcher rebuild from `SessionStart` fire; the editor passes `false` and `main.cpp` passes `true`. Cooldown is no longer the only barrier. Test: `savingRebuildsTriggersWithoutRefiringSessionStart`.
- **Path validation:** `AutomationPathGuard` canonicalizes symlinks in a single implementation used by the engine, dispatcher, and serializer. The serializer resolves `${name}` to an allowed root before requiring an absolute path, closing the schema 4 export→import loop (`schema4VariableTriggerPathRoundTrips`). Schema 4 import requires every `${name}` in `triggerPath` to match a variable declared in the same automation (`triggerPathRequiresDeclaredVariables`); malformed or reserved names with a dot are rejected by path validation and the dispatcher still revalidates the resolved value before watching.
- **Condition values:** draft validation uses `safeInputText` (accepts `${`, still rejects `..`, shell metacharacters, and newlines), aligned with `evaluateConditions()` and import (`draftValidationAcceptsPlaceholderConditionValue`).
- **Action encoding:** more than six fields is now rejected explicitly, instead of being accepted without the extra options (`overlongEncodedActionIsRejected`).
- **Confirmation:** `setDesktop` asks only for the specific confirmation, even with `confirmBeforeRun` active (`setDesktopAsksOnceEvenWithGenericConfirmation`).
- **Editor run:** with a saved automation loaded, the primary button runs the saved one and changes label; the list button is still available.
- **Timer interval:** out-of-range values are flagged, not clamped (`timerOutOfRangeIsFlaggedAndValidFires`).

## Consequences

Phase 5 delivers predictable variables/conditions, consent-gated triggers, explicit permissions, auditable repetition, and versioned persistence without accepting user code. The four evidence levels from ADR-0007 (`unit-tested`, `simulated backend`, `actual compositor verification`, `unverified`) keep the same meaning: triggers and the engine are `unit-tested`, the editor was exercised on real Wayland, and dual physical monitors, executed plugins, and global shortcuts remain `unverified`/out of scope. The next safe work is Phase 6 (global shortcuts through `GlobalAccel` and plugin execution, with an explicit security decision), without starting GNOME/Sway/Hyprland backends.
> **Superseded by ADR-0012 / Phase 10:** Phase 6 closed; `unit-tested` and `virtual` evidence for global shortcuts in Task 8; triggers executed in the real app in Task 7. Dual physical monitors, executed plugins, and other compositors remain `unverified`.
