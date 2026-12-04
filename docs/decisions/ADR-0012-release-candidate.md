# ADR-0012 — Release candidate: persistence, permissions, repetition, and evidence

- Status: accepted as a technical RC decision; release is still blocked
- Date: 2026-11-29
- Related: ADR-0007, ADR-0008, ADR-0009, `docs/superpowers/specs/2026-11-29-release-candidate-design.md`,
  `docs/RELEASE_CHECKLIST.md`, `docs/RELEASE_PROCESS.md`, `docs/TESTING.md`, `docs/SECURITY_AUDIT.md`

## Context

Phase 9 brought the project to a technical release-candidate state for Plasma 6/Wayland without publishing artifacts, creating a tag, signing anything, changing identity (`Linux Context`, `org.linuxcontext.LinuxContext`, `linuxcontext.org`), or changing the version (`0.1.0`, technical preview). ADR-0007/0008/0009 record the original decisions from earlier phases; this ADR records only the new decisions and their verified outcome, without rewriting the earlier ones. All commands, outputs, and captures are in `docs/TESTING.md`.

## Decision

### A1 — Layout draft in a single transaction

`WorkspaceRepository::saveLayoutDraft(workspaceId, profiles, rules)` runs every DELETE/INSERT in a single SQLite transaction, with rollback on any failure (including `commit()`) and an error returned to the caller. Invalid IDs or IDs that belong to another workspace are regenerated in the model before the call, and the `workspaceId` passed to the call is always authoritative. **Profiles/rules missing from the draft are not deleted**: explicit removal already existed (`removeProfile`/`removeUserRule`) and is still limited to the workspace in the call. Atomicity is proven with a SQLite trigger in a test that aborts the second write — not with a failure-injection flag in production code (`unit-tested`). Rejected alternative: several independent transactions, which would not be atomic.

### A2 — Tighter permissions without changing `umask`

The app data folder (`AppDataLocation`, not the user-controlled parent directories) is created/adjusted to `0700`, and a symlink at that folder is rejected with a startup error. The main SQLite file, `-wal`/`-shm`, and KConfig files after `sync()` get `0600`; failures to apply permissions are reported. Sidecars are pre-created when possible. **The process-wide umask is not changed** (design decision A2): the remaining risk is that sidecars recreated by SQLite after the last re-apply fall back to the current umask. That limitation is documented in `docs/SECURITY_AUDIT.md` and is not presented as an existing protection. Verification: permission/symlink tests and an `strace` trace showing `chmod` only on the app data folder.

### B1 — Persistent repetition with the current automation

Migration 7 adds `source_workspace_id` and `source_automation_id` to `automation_history` (`DEFAULT ''`). `saveRun()` persists those ids for saved-automation runs; drafts get an empty source. `repeat(runId)` requires `Completed`, a saved source, an automation that exists in the DB, `enabled`, **current** consent, and valid permissions and actions — fail-closed with a message and a new UUID for the created run.

Builder-check decision: `repeat()` always uses the current saved state of the automation (`enabled` + `consentValid()`), **ignoring the original run's boolean**. That makes it possible to repeat after revoking and then explicitly consenting again. The same applies to the in-session path. Legacy history with no source and drafts are not repeatable (`repeatable: false`). The stored data is the automation and the run sources; a draft is only an edit proposal, with no record to re-read and no repetition. `SessionStart` still means **Linux Context app startup**, never system login (ADR-0009 §2 unchanged).

### B2 and B3 — Triggers and consent reads

`FileAppeared` uses the canonicalized parent folder, revalidates path and symlinks before firing (including folder swaps through a symlink), deduplicates events, and warns when `addPath()` fails. `Timer` validates limits and replaces old timers with the same id. Revoked consent blocks firing (`unit-tested`; no automatic fire was triggered on the compositor).

B3 decision: `consentValid()`/`allowedNow()` were measured with `QElapsedTimer` in a test (0.115 ms/read, 50 consent reads + 50 DB reads). Since the cost is well under 1 ms, **they stay synchronous** to preserve immediate revocation; no async path was added without evidence.

### C — Real restore: evidence scope

The real procedure on Plasma Wayland (Task 7) repeated close→reopen→restore with windows launched only by the procedure: new IDs/PIDs, exact geometry before/after, `windowAdded` on D-Bus, and captures. `listDisplays` returned `eDP-1`, `1920x1080`, `scale:1`, `desktopCount:1`, `serialNumber:""`; profile restore was exercised by auto-selection (**Restore windows**) and by ID (**Restore this profile**) on a single physical screen. This is `actual compositor verification` only for that scope.

Builder-check decision on barrier C: look for profile restore with exact geometry in a virtual KWin with two screens; since the live session could not be restarted and the installed `kwin-mcp` did not expose `output_count`, the partial real evidence above was recorded and **two physical monitors, mixed scale, non-empty `outputSerial`, and multi-screen restore remain `unverified`**. No full RC is claimed on that point. The `Weak`/`Probable`/ambiguity cases remain `unit-tested`.

### D — `Light` theme: limited scope

Builder-check decision: investigate on the real compositor and fix the documented symptom first, widening to other pages only if the same symptom is observed. In this Phase 9 session, the historical symptom ("dark fields in the `Light` theme") **did not reproduce** with the current binary; with `org.kde.desktop` the fields were already readable before the change. An explicit global `palette` was declared on the `ApplicationWindow` (one binding, not one per field) as a **declarative palette safeguard**, with no broad UI rewrite. No visual change attributable to that binding was observed: the captures prove readability in both themes, not the cause. So we do **not** claim the `Light` theme bug was fixed.

### E — Full CI

The workflow now configures, builds, and tests **both dev and release**, added `qmllint` with a path fallback (`/usr/lib/qt6/bin/qmllint`), and validates all example manifests with `plugin_tool --validate`. Formatting, `clang-tidy`, metadata, and existing JSON/YAML checks were kept without suppressing new warnings. Verified locally (21/21 in both presets and the workflow step outputs); the GitHub Actions run is still `unverified`.

## Evidence levels and blockers

The four evidence levels from ADR-0007 keep the same meaning. In this phase: `unit-tested` for A1/A2/B1/B2, B3, and local E; `actual compositor verification` for C on one physical screen; `unverified` for two physical monitors, mixed scale, non-empty `outputSerial`, dynamic topology, `Weak`/`Probable`/ambiguity cases in a real session, automatic triggers on the compositor, other compositors, and remote CI. The visual change for the `Light` theme was not observed (D).

The full classification of each blocker as `verified`, `partial`, or `blocked` is in `docs/RELEASE_CHECKLIST.md` and `docs/RELEASE_PROCESS.md`. Release is still blocked by identity/domain, real POCs per compositor, Flatpak/remote CI/signing, and the `unverified` items above — no tag, signature, or release was created in this phase.

## Consequences

The RC brings together fixes verified by tests and real evidence limited to one Plasma Wayland screen. The old decisions are not revoked: A1 replaces only the partial-write limitation recorded in ADR-0008, A2 details the `umask` limit from ADR-0007, B1 closes the repeat-after-restart limitation from ADR-0009, and B2/B3/E add hardening, measurement, and CI without changing contracts. The next safe steps are validation on two physical monitors/mixed scale and proof of concept per compositor, before any release or native plugin execution.
