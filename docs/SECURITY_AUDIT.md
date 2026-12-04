# Security audit — Linux Context 0.1.0

- Date: 2026-11-28 (Phases 5 and 6 added; the base audit from 2026-11-27 is kept below)
- Scope: all C++/QML code on the `phase6-extensibility` branch (succeeds the
  `phase32-real-validation` branch and the `phase5-automation` branch), including packaging, the
  2026-11-26 final-fixes round, Phase 3.1 (persistent identity and reliable restore,
  `55730dc..34dfcda`), and all of Phase 3.2 (`ca75f00..25ee669`): global matching, single
  instance, D-Bus/`0600` hardening, the real cycle, and two-display validation in virtual KWin.
  Adds Phase 4 on this branch (`086efb4..b024551` + QA closeout): profiles, user rules, editor,
  migration 5, and schema 3; decisions in ADR-0008. Adds Phase 5 on `phase5-automation`
  (`64da716..bbdb209`, final docs in `ee21b49`, final fix round in `5afdaf8`): data-driven
  variables/conditions, triggers with consent, per-action permissions, safe repeat, migration 6, and
  schema 5 (current export) / migration 8 (current DB); decisions in ADR-0009/ADR-0016. Adds Phase 6 on this branch (`8acd690..365dc65`): global
  shortcuts with `KF6::GlobalAccel`, the quick-actions menu, and declarative plugin tools/examples;
  decisions in ADR-0010. Adds Phase 7 in this worktree (`e331b39..2876ab4` + final QA): investigation
  adapters for Sway/i3 and Hyprland (local IPC) and a GNOME adapter that is explicitly
  `Unsupported`; decisions in `docs/decisions/ADR-0011-portability.md`. None is registered in
  `main.cpp` and none moves windows. Adds Phase 9 in this worktree (Tasks 1–8): atomic draft
  recording, a `0700` data folder with symlinks rejected, migration 7 for restart repeat with
  current consent, hardened triggers, a declarative QML palette, and full CI; decisions in ADR-0012.
  Adds Phase 10 in this worktree (Tasks 1–9): refusal cooldown, shortcut cache revalidation,
  `userRuleId` validation, workspace-scoped `DELETE`, real `listDisplays` in virtual KWin, triggers
  run in a real session, and two a11y-only `Accessible.description` labels on the remove buttons.
  No new dependency, privilege, root, network, telemetry, identity, or confirmation behavior;
  decisions in `docs/superpowers/specs/2026-11-29-desktop-integration-design.md`. Adds Phase 11
  (Tasks 1–5): `GlobalShortcutManager` now mirrors `KGlobalAccel` D-Bus signals at runtime (the
  handler is **read-only**, no polling and no writes to the daemon; ADR-0013), QuickTest entered
  CTest, the AT-SPI tree was read with `pyatspi` in isolated KWin, and a single physical output was
  confirmed. No new dependency, privilege, root, network, telemetry, identity, version, or
  publishing; decisions in `docs/superpowers/specs/2026-11-30-hardware-and-api-design.md`.
- Method: directed static review of the code, with runtime behavior already recorded in earlier
  phases (real Plasma Wayland session with KWin 6.8.3, including virtual KWin with two displays)
  and in automated tests (16/16 in dev and release in the Phase 4 QA). Phase 4 is `unit-tested` and
  the editor UI was viewed on real Wayland; `listDisplays` and profile restore were not exercised on
  a real compositor until Phase 9 (see §Phase 9: one physical screen, `eDP-1`, empty serial). Phase
  5 is `unit-tested` (17/17 targets in dev and release; `automation-engine` 32 cases and
  `automation-triggers` 12 cases; 15 slots after Phase 9 Task 5) and the editor was exercised on
  real Plasma Wayland in Task 4; automatic triggers were not observed firing on the compositor
  **until Phase 10**. In Phase 10 Task 7, `SessionStart`, `FileAppeared`, and `Timer` fired in the
  real app on live Plasma Wayland, with raw `automation_history` lines in
  `docs/evidence/p10-automation-triggers.md` — `actual compositor verification` for those cases;
  UI state labels, < 60 s re-entry, and some sub-cases remain `unverified`/`unit-tested`. Phase 7
  is `unit-tested` against fake IPC servers (21/21 targets in dev and release) and statically
  reviewed; **no** real Sway/Hyprland/GNOME session was run and no D-Bus absence was observed with
  a bus spy. **No** fuzzing, penetration testing, third-party review, or Flatpak/CI execution was
  done on this machine. The claims below distinguish "verified" from "to do"; the final-disposition
  sections assign a status to each open finding.

## Summary

| Area | Verdict | Main residual risk |
|---|---|---|
| Process execution | No shell; separate arguments; `flatpak run <id>` validated | Wrapper denylist (except the narrow Flatpak case); timeout covers only startup |
| JSON import | Strict validation before writing, including icon/color and full actions | Argument rules are weaker on import than on launch |
| D-Bus / KWin script | Session bus only; v3 protocol validated (v1/v2 rejected); `PushState` separate from results; caller verified by UID and payload ≤ 64 KiB | Same-UID processes are still allowed; KWin script world-readable (0644) because the compositor needs it |
| Matching / restore | Global one-to-one assignment with only `High`/`Exact` moving windows; all-or-nothing; timeout and cancellation | Ambiguity remains for dynamic titles without a window role; two physical monitors not yet validated |
| Plugins | Declarative metadata only; explicit trust; manifests up to 256 KiB | Trust is tied to the ID, not the content |
| Local data | User SQLite/KConfig; no network; app data folder `0700` with symlink rejected; `0600` on SQLite, `-wal`, `-shm`, and KConfig after `sync()`, without changing the global `umask` | `-wal`/`-shm` recreated after the last reapply depend on `umask`; a directory shared with other UIDs is outside the app's control; KWin script `0644` because the compositor needs it |
| Profiles/rules (Phase 4 + RC) | Validation in C++, `safeRuleText`, exact equality, fail-closed compatibility, FK only for `workspaces`; removal wired in the UI and scoped to the workspace; `saveLayoutDraft` in a single transaction with no deletion of omitted items | `userRuleId` in a selector does not go through `safeRuleText` (it is a link id validated in C++); `user-rule:<id>` reason is a de facto contract; remove buttons not revalidated by AT-SPI |
| Automation (Phase 5 + RC) | Data-driven data (no expressions), revalidation after substitution, conditions by id, consent by revision, v1 permissions *fail-closed*, repeat only for `Completed` with a new UUID, transactional migrations and schema 5 import/export; restart repeat uses the current automation and current consent from the DB | Orphan condition ids in legacy records are refused on re-save; consent warning is inaccurate for a new automation; `consentValid()` reads SQLite on the UI thread (measured: 0.115 ms/read, kept); legacy drafts and history without origin are not repeatable; `setDesktop` has no backend (`Weak`/`Probable` and UI labels remain `unverified`) |
| Global shortcuts (Phase 6) | No default shortcut; explicit registration in Preferences; internal duplicates and occupied sequences are refused without stealing; read-back after registration; activation uses `confirmBeforeActivate=true` through the existing confirmation dialog | Persistence depends on `kglobalacceld`; inter-process conflict, rejected duplicate, idempotency, and cleanup observed in `virtual` KWin (Phase 10 Task 8), not on two physical monitors; with the preference off the shortcut activates directly (existing contract, unchanged in this phase); since Phase 11 daemon signals are mirrored with no polling (ADR-0013), observed in `virtual` in the helper; kcm inside the GUI process and `setShortcut` without a signal remain `unverified` |
| Quick actions (Phase 6) | Reuse existing invokables/dialogs; removal and activation keep confirmation; accessible names and tab focus; no new business logic in QML | Dark theme, 150% scaling, and arrow navigation inside the menu not exercised; some AT-SPI observations have no committed artifact |
| IPC adapters (Phase 7 / Phase 14-15) | Sway/Hyprland use validated local sockets, payload ≤ 4 MiB, node/item limits, timeout/cancellation, and fail-closed JSON. Sway Phase 14: `RUN_COMMAND` only through typed `SwayCommandBuilder` (allowlist, IDs `1..2^53-1`, pre-validated inventory), no shell/arbitrary payload; POC-gated, empty A1, C1 all-or-nothing with no rollback. Hyprland Phase 15: `dispatch hl.dsp.*` only through typed `HyprlandCommandBuilder` (allowlist `[A-Za-z0-9_.:-]`, `address:0x...`, version >=0.57.0 for writes), no shell/`exec_cmd`/`exec_raw`/`keyword`/arbitrary Lua; POC-gated, empty A1, C1 all-or-nothing with no rollback; no invented serial. Session-only IDs. | Real Sway/Hyprland compositors `unverified` on this machine; fake IPC does not prove a compositor. Sway rejects invalid IDs/names/fields as a block; Hyprland rejects names with spaces and volatile ids through validation/builder; workspaces/outputs fail closed. Caller must keep the adapter alive until callbacks finish. |
| GNOME (Phase 7) | Synchronous `Unsupported` on all operations, no `QtDBus`, no async calls | No Shell or D-Bus API was confirmed in a real session; D-Bus absence is proven by code/test, not by a spy |

There is no native plugin code, telemetry, remote sync, account, `sudo`, or root service.

## 1. Subprocess execution

**Verified.** `ProcessLauncher::launch()` calls `QProcess::start(program, arguments)` with the
program and arguments in separate fields (`src/infrastructure/process_launcher.cpp:70`); there is
no `sh -c`, `bash -c`, or command-line construction from user text.

The input chain is validated at several points:

- `XdgDesktopEntry::find()` requires a `.desktop` ID with no `..` and a restricted character set
  (`xdg_desktop_entry.cpp:20-31`), limits the file to 1 MiB (`:12`, `:201`), and reads only the
  `[Desktop Entry]` group.
- `tokenizeExec()` rejects `;`, `|`, `` ` ``, `$`, `>`, `<`, `&`, newlines, unclosed quotes, and
  unknown field codes (`xdg_desktop_entry.cpp:50-64`, `:127-176`).
- Known shells and wrappers (`sh`, `bash`, `env`, `sudo`, `pkexec`, `xargs`, …) are refused, as are
  `-c`/`/c` in `Exec` tokens (`xdg_desktop_entry.cpp:66-113`). The only exception is
  `flatpak run <id>`, accepted when the identifier has at least three valid alphanumeric segments;
  `flatpak` without `run`, with an invalid ID, or with `-c` is still refused.
- `buildLaunchCommand()` validates entry arguments (`xdg_desktop_entry.cpp:257-271`), requires
  existing paths with no `..` for `%f/%F/%u/%U` (`:281-399`), and an existing working folder
  (`:404-410`).
- `ActivationService::openTarget()` accepts only `http`, `https`, `mailto`, and `file` and confirms
  that local files exist (`src/application/activation_service.cpp:688-712`).
- The automation engine only runs typed actions; `safeTarget()` rejects `..`, shell characters, and
  newlines (`src/application/automation_engine.cpp:16-20`, `:444-447`), delays are limited to 5
  minutes (`:203`, `:299`; constant in `src/domain/automation_action.h:10`), and `setDesktop` fails
  explicitly while there is no backend (`:353-368`).

The 30 s timeout and cancellation apply to **startup**, not to the lifetime of the launched
application — a known and accepted MVP limitation.

**Residual risks (left open, not fixed in this phase):**

- Wrapper protection is still a denylist; unlisted variants are not detected. The Flatpak exception
  covers only `flatpak run <id>` with a validated ID.
- `-c`/`/c` are refused only in `.desktop` tokens; arguments supplied by the user are passed as
  separate values (no shell), but they can still be interpreted by the target application. This can
  block legitimate entries and was not tested by automated click.
- The real 30 s timeout test was not run; only the simulated timeout/cancellation paths were.
- The per-item index is not shown in the UI, and activation completion does not visually distinguish
  success from error (UI findings from Tasks 5/7, deferred).

## 2. Import validation

**Verified.** `WorkspaceSerializer::validate()` (`src/application/workspace_serializer.cpp`) limits
input to 1 MiB, requires a JSON root object, exact keys (no unknown keys), `format ==
org.linuxcontext.workspace`, `schemaVersion` 1, 2 **or 3** (Phase 4), correct types, ISO 8601
dates, a non-empty identifier and name, and validates every entry, layout, and automation. Paths
with `..` and arguments with `;`, `|`, `` ` ``, or `$(` are rejected. Future versions are rejected
with an actionable message; no field is silently discarded.

In schema 2, each window rule can carry a `selector` object with closed keys and checked types
(`desktopFileName`, `resourceClass`, `resourceName`, `windowRole`, `normalizedTitle`, `titleKey`,
`outputName`, `outputSerial`, `legacyWindowId`, `userRuleId`, `normalWindow`, `transient`,
`ordinal`). Selectors with unknown keys, wrong types, or a non-integer `ordinal` are rejected
before any write. When importing schema 1, the old `windowId` is copied into `legacyWindowId` — it
is data, not code: no selector value is executed or used as a command. SQLite migration 4 applies
the same rewrite in a transaction, with rollback on any failure (tests
`migration4AddsSelectorsAndRollsBack`, `migration4RollsBackOnFailure`).

`importWorkspace()` validates before touching the database and
`WorkspaceRepository::importWorkspaceData()` performs the whole write in a transaction with
rollback on any failure, including `commit()` failure (`src/infrastructure/workspace_repository.cpp:466-505`).
Repeated IDs fail on the primary key and abort the transaction. All writes use prepared statements.
No imported value is executed as code.

**Residual risks:**

- `safeArgument()` in the serializer (`workspace_serializer.cpp:146-153`) is weaker than the launch
  validator (`xdg_desktop_entry.cpp:57-64`): it accepts `>`, `<`, `&`, and a plain `$`. Those values
  do not become execution — they are revalidated at launch — but an import can accept an entry that
  then fails to activate. There is no fuzzing of the validator.
- The `importWorkspace(data, nullptr, &error)` test does not prove rejection by itself (early
  return); the real coverage comes from the `validate()` test (Task 4, deferred).
- The `commit()` branches in `duplicate()` and `reorder()` now roll back before reporting the error,
  for symmetry with import; a SQLite `commit()` failure is not reproducibly testable (coverage only
  for normal error paths).
- `reorder()` now rejects empty lists and repeated IDs before opening a transaction. Full-list
  validation is not applied because archived views legitimately submit a subset.

## 3. D-Bus and KWin script

**Verified.** The agent is registered only on the session bus as `org.linuxcontext.Agent`, object
`/linuxcontext`, with `NextCommand()`, `PushResult()`, and `PushState()`
(`src/infrastructure/kwin/kwin_window_backend.h:27-30`, `kwin_window_backend.cpp:312-315`). There
is no TCP service, no network socket, and no `--system` D-Bus. The adapter requires the payload
`id` to match the received `requestId` and rejects invalid JSON (`kwin_window_backend.cpp:104-116`).

The `org.linuxcontext.kwin.v3` protocol validates envelope, exact name/version (earlier versions
rejected), allowed commands, targets, geometry (max 100000 per coordinate), up to 256 items, IDs up
to 256 characters, titles up to 512, and messages up to 1024 characters in both directions
(`src/infrastructure/window_protocol.cpp`). Invalid commands never reach the script. No payload can
request program execution. Each `WindowInfo` and each `WindowTarget` v2 has its fields size-limited
(`MAX_STRING = 256`), including `outputName`/`outputSerial`.

**Channel separation (fix from Task 6 review):** `PushResult(id, json)` is the only channel that
completes requests and requires `id` to match the `requestId`. `PushState(id, json)` only publishes
`windowAdded`/`windowRemoved` events; the agent validates the `kind` and the event structure and
forwards it to `WindowStartupTracker`. A `PushState` with a valid request ID **cannot** complete,
forge, or cancel that request (test `pushStateEmitsWindowEventWithoutCompleting`; malformed events
in `pushStateRejectsMalformedEvents`).

**Peer check and limit (Phase 3.2):** `PushState`/`PushResult` reject payload strings larger than
64 KiB **before** `QJsonDocument::fromJson` and reply `InvalidArgs` when the call comes from the
bus. `NextCommand()` goes through the **same** UID check before consuming the queue: a caller with a
different UID cannot read window IDs/geometry or drain the queue. For D-Bus calls, the adapter
queries the `QDBusContext` of the exported object (the agent, not the adapter — a Qt requirement),
resolves the owner with `QDBusConnectionInterface::serviceOwner()/serviceUid()`, and refuses
(`AccessDenied` + warning) a UID different from the process UID or a lookup failure. Direct
in-process calls (tests) have no D-Bus context and are still allowed. There is no polkit and no
network; see tests `oversizedPushPayloadsAreRejected`, `dbusPushFromOwnUidIsAccepted`,
`peerUidIsComparedWithProcessUid`, and `nextCommandChecksPeerUid`.

**Documented exclusion:** the KWin script installed at
`$XDG_DATA_HOME/kwin/scripts/linux-context/` remains `0644` (`ReadOwner|WriteOwner|ReadGroup|ReadOther`)
because the KWin compositor, running in another context, needs to read it. `0600` is not applied to
that file; in return, installation rejects symlink targets and limits the embedded resource to
64 KiB.

Startup only installs the script when `XDG_SESSION_TYPE=wayland`, `XDG_CURRENT_DESKTOP` contains
KDE, `WAYLAND_DISPLAY` exists, `org.kde.KWin` is registered, and the version is ≥ 6
(`kwin_window_backend.cpp:259-296`). The script is written per user to
`$XDG_DATA_HOME/kwin/scripts/linux-context/`, with no root, rejects symlink targets, and limits the
embedded resource to 64 KiB (`:26`, `:56-94`). According to the "Protocol" section of
`docs/capability-matrix.md`, the script uses only KWin scripting APIs and does not run external
commands. The capability matrix (`src/infrastructure/compositor_backends.cpp:3-19`) advertises
window operations only for Plasma Wayland; GNOME, Sway, Hyprland, and X11 get an empty set and the
UI says "no validated backend — capabilities to validate".

**Residual risks:**

- Processes **with the same UID** and session-bus access can still call `NextCommand()` and
  `PushResult()`/`PushState()`. The UID is checked, but there is no polkit, shared secret, or
  distinction between processes of the same user. The impact is limited: it is possible to spy on
  commands (window IDs and geometry, no secrets), forge states/results in the UI, or cause timeouts
  by draining the queue. It does not allow code execution or affect other users. Accepted as an MVP
  limit.
- The 64 KiB limit is applied to the received UTF-8 string; simulating a real caller with a foreign
  UID was not possible on this machine (user without `CAP_SETUID`). The `nextCommandChecksPeerUid`
  test exercises the refusal branch with a synthetic expected UID injected into the adapter, and
  `dbusPushFromOwnUidIsAccepted` covers the real D-Bus flow with the process's own UID.
- `org.kde.kwin.Scripting.start()` starts all loaded scripts, not just this one; if the agent exits
  abruptly, the script may remain loaded and polling with no effect (see "Documented limitations" in
  `docs/capability-matrix.md`).
- Individually declared capabilities were not verified one by one; the live probe was repeated in
  Tasks 4 and 5 (live session with 1 screen and virtual KWin with 2 screens) and the UI was
  validated in a real Wayland session. `MoveWindowBetweenDesktops` is still unverified in a
  multi-desktop session; see the final disposition and `docs/capability-matrix.md`.
- In Flatpak, `$XDG_DATA_HOME` is private to the app, so the host KWin cannot see the installed
  script: window control becomes unavailable and is reported as such. No write access to
  `xdg-data/kwin` was granted — that would allow sandboxed code to influence the compositor. The
  Flatpak manifest **was not built or run** on this machine.
- **Resolved:** session exclusivity is enforced by `InstanceController` through
  `org.linuxcontext.App` (`main.cpp:43-49`, `instance_controller.cpp:48-67`), before any backend is
  started: a second instance **raises the first** via `Raise()` and exits with code 0, without
  registering `org.linuxcontext.Agent`. This is intentional single-instance behavior, not a backend
  error — the first instance remains functional. Without a session bus the guard cannot enforce
  exclusivity and startup continues normally. `Raise()` does not guarantee an active-window change
  (KWin focus policy) and, by explicit decision, does not verify the peer UID: it only asks to
  `show`/`raise` its own window (ADR-0007 §1.6). Live transcript in
  `docs/evidence/p32-single-instance.md`.

### 3.1 Matching and restore trust

**Verified.** `WindowMatcher::match()` is a pure function: it does not touch D-Bus, SQLite, or the
compositor. Movement is allowed only with `High` or `Exact`; `Weak`, `Probable`, `None`, a tie at
the best level, transient windows, and non-normal windows block the operation. Restore is
all-or-nothing: if any selector does not resolve, no window is moved and the message names the
missing selectors (`allOrNothingWhenSelectorMissing`, `ambiguousMatchIsRejectedWithoutMovingWindows`,
`tieAtBestLevelIsAmbiguous`, `transientAndNonNormalWindowsAreExcluded`). Session IDs
(`internalId`/PID) are never stored as the primary key: `legacyWindowId` only preserves the old
behavior when the original instance still exists (`originalInstanceKeepsLegacyBehaviour`). After
matching, `matchedWindowId` is validated against the rule index before replacing the target
(`correspondência incompleta` fails instead of moving the wrong window).

**Residual risks:** matching by normalized title still depends on a stable
`desktopFileName`/`windowRole`; dynamic titles without a window role can drop to `Probable` and,
correctly, block restore. This is an explicit failure, not a silent move. Validation with real GTK,
XWayland, and transient dialogs remains to be done.

### 3.2 Startup tracking

**Verified.** `WindowStartupTracker` is asynchronous and uses `QTimer` plus v2 events; it does not
block the GUI thread. The timeout is central (20 s by default, configurable), cancellation stops
tracking and clears progress, and `finished` reports missing IDs/titles instead of success
(`timeoutReportsMissingSelector`, `cancelWhileWaitingClearsReasonAndProgress`, `cancelIgnoresLateCallbacks`).
Callbacks from `listWindows` and from events use destruction guards so they do not touch an object
that has already been freed (`destroyedTrackerIgnoresWindowEvents`, fix from Task 6). Progress is
monotonic (`progressIsMonotonic`) and removals observed before the snapshot are honored
(`removalBeforeListSnapshotIsHonoured`).

**Residual risks:** the 20 s timeout is a heuristic; apps that take longer fail explicitly and can
be retried by the user (observed in cycles A/B/E in a real session). The tracker does not by itself
detect monitor-topology changes — that depends on the script's `unavailable` response; the
missing-output-name path was exercised in virtual KWin with two screens, but real
disconnect/reconnect remains unverified.

### 3.3 Profiles, user rules, and editor (Phase 4)

**Verified.** User rules are compared by exact equality: only active, complete rules with a single
candidate produce a `High` edge; disabled, incomplete, or ambiguous rules produce no edge.
The selector's `userRuleId` is a label, not a trust source — the
`userRuleIdLabelIsNotATrustSignal` test confirms that a label does not promote a weak match. The
returned reason is `user-rule` or `user-rule:<id>`; consumers must use `startsWith` because the
suffix is data (de facto contract, ADR-0008).

`LayoutCompatibility::check()` is pure and fail-closed: empty inventory, missing output,
different resolution/scale, desktop out of range, rule without an app, or profile without rules
prevent any movement. `restoreWorkspaceLayoutForProfile()` reapplies validation before moving.
`listDisplays` uses only `workspace.screens`, `output.name`/`serialNumber`, geometry,
`devicePixelRatio`, and `workspace.desktops.length`; an outdated script returns `unsupported` and
never produces an invented inventory.

In the editor, `validateLayoutDraft()` validates all drafts in C++ before any write;
`saveProfile()`/`saveUserRule()` use `resolvedRecordId()`, which regenerates ids that do not belong
to the requested workspace (including `../`, `;`, newlines, and a UUID from another context) and
forces the call's `workspaceId`. Profile/rule fields go through `safeRuleText` (no `..`, newlines,
`;`, `|`, `` ` ``, `$(`; size limit). Export uses `schemaVersion: 5` (current) with profiles/match rules and full display topology;
import accepts 1/2/3 and rejects future versions. Migration 5 creates tables with FK only for
`workspaces` and `ON DELETE CASCADE`, in a transaction with rollback.

**Residual risks:**

- **Resolved in RC:** `saveLayoutDraft()` now writes all DELETE/INSERT operations in a single
  transaction with rollback on any failure, without deleting profiles/rules missing from the draft;
  the rollback test uses a SQLite trigger (`saveLayoutDraftRollsBackWholeDraftOnFailure`). Explicit
  removal is still scoped to the workspace by `WHERE id = :id AND workspace_id = :workspace_id`
  (ADR-0012 §A1).
- In `validSelector()`/`WindowSelectorJson`, `userRuleId` is checked only as a size-limited string,
  not by `safeRuleText`. In practice it is a link id echoed into the match reason; it is not
  executed, not a trust key, and the pointed rule is validated in C++ before generating an edge.
- `WorkspaceRepository::removeProfile()`/`removeUserRule()` are now wired to buttons in the editor
  and receive `workspaceId`: the `WHERE id = :id AND workspace_id = :workspace_id` clause prevents a
  valid id from another context from deleting data. Button interaction was not revalidated by
  AT-SPI on real Wayland after this change (`unverified`).
- `listDisplays` and profile restore gained `actual compositor verification` in Phase 9 (Task 7),
  but **only on one physical screen** (`eDP-1`, empty serial, scale 1). Two physical monitors, mixed
  scale, non-empty `outputSerial`, GTK/XWayland/transient windows with profiles, and a real desktop
  switch remain `unverified`.
- `Light` theme: the historical dark-fields symptom (`task5-editor-light.png`) **did not reproduce**
  with the current binary in the Task 6 session. A global palette binding was added in QML as a
  declarative safeguard; with the `org.kde.desktop` style no visual change attributable to that
  binding was observed. This is not a C++ validation failure, nor is it claimed as a fixed bug.

## 4. Plugin trust

**Verified.** In this version **no plugin code is loaded or executed**: manifests are metadata only
(`src/domain/plugin_manifest.h:14-15`, `src/main.cpp:78-83`). The parser requires a JSON object,
required fields, a reverse-DNS ID with at least two labels (≤ 255 characters), `apiVersion`
exactly 1, and capabilities from a closed list (`plugin_manifest.h:36-107`). Discovery reads only
`$XDG_DATA_HOME/linuxcontext/plugins/*.json`, ignores invalid files with a warning, and ignores
duplicate IDs (`src/infrastructure/plugin_registry.cpp:48-84`).

A plugin starts untrusted and disabled: `setEnabled()` refuses untrusted plugins, `trust()` never
enables automatically, and `untrust()` disables (`:132-173`). State is stored only in
`$XDG_CONFIG_HOME/linuxcontext-pluginsrc`, with no root and no off-device sending.

**Residual risks:**

- `discover()` ignores manifests larger than 256 KiB before reading them; the `plugin_tool` CLI now
  shares the same limit (`PluginManifest::maxManifestBytes`). Declarative examples and
  validation/generation tools exist and are documented in `docs/PLUGIN_DEVELOPMENT.md` (Task 3).
- Trust is tied only to the ID *string*: replacing the file with another one with the same ID keeps
  trust, even if declared capabilities change. Today the impact is only wrong information in the UI;
  it would become serious when native loading exists — which will require a new security decision
  and a review of this section.
- The trust dialog shows capabilities and origin, but "automated-click confirmation" was not
  exercised (deferred finding from Task 5, applicable to the dialog pattern).

## 5. Data storage and privacy

**Verified.** The database lives at `QStandardPaths::AppDataLocation/linux-context.sqlite3`
(`src/main.cpp:51-52`), inside the user's data folder; root is not required. `Database::open()`
enables `PRAGMA foreign_keys = ON` and `journal_mode = WAL` (`src/infrastructure/database.cpp:70-106`);
migrations run inside a transaction (`database.cpp:128-190`). Preferences and plugin trust use
KConfig (`main.cpp:70-82`). No network calls (`QNetwork*`, sockets, HTTP) were found in the code;
there are no tokens, passwords, or secrets in SQLite.

**Residual risks:**

- The app-specific folder is set to `0700` and a symlink there is rejected with an initialization
  error; user-controlled parents (for example `XDG_DATA_HOME`) are not touched. `0600` is applied to
  the main SQLite file and to `-wal`/`-shm` (pre-created when possible) after opening and
  migrations, and to KConfig files after `sync()` (`settings`, preferences, and plugin trust). RC
  tests: `databaseFilesAreOwnerOnly` (which dirties the folder permission before `initialize()`) and
  `symlinkedDataDirectoryIsRejected`; `strace` trace confirms `chmod` only on the app folder. The
  KWin script is the deliberate exception (`0644`, see §3) because the compositor needs to read it.
  The process global umask is not changed.
- Known and accepted limitation (A2): SQLite can recreate `-wal`/`-shm` after a checkpoint or a new
  connection. In those recreations **after the last reapply**, permissions fall back to the process
  `umask`. There is no reliable hook point without involving SQLite's internal lifecycle, and
  changing the global umask would affect other components; if the folder is shared, that risk adds
  to the file-replacement risk below.
- If the data folder is shared with other UIDs, file permission does not protect against
  deletion/replacement by someone with write permission on the folder; the app does not create that
  configuration.
- The second SQLite connection used for automation history has no concurrency test (Task 9,
  deferred).
- `Database::open()/initialize()/applyMigrations()` accept `error == nullptr` (a harmless interface
  widening). Migration failures now propagate the error from the query that failed, with a dedicated
  test that blocks insertion into `schema_migrations`.
- Migrations are tested in isolation (`schema-migrations`); there is no upgrade from a published
  version yet, because 0.1.0 has not been released.

## 5.1 Automation (Phase 5, 2026-11-28)

**Verified.** `resolveVariables()` (`src/application/automation_engine.cpp`) accepts only `${name}`
with `[A-Za-z_][A-Za-z0-9_]*` or the reserved `lc.lastRunStatus`/`lc.lastActionIndex` (the latter
supplied by `EngineState`, not writable). Unknown/malformed placeholders fail with a log. The input
and the resolved string are revalidated (≤256 characters, no `..`, `;`, `|`, `` ` ``, `$()`, or
newline, and no unresolved `${`); `Path` variables are absolute and stay inside `$HOME`/the app
data folder **after** substitution, and `Number` requires finite `toDouble()`. The launch backend
validates the resolved value again (`tst_activation_service.cpp`), so a variable cannot introduce a
shell argument. Conditions (`Equals`/`NotEquals`/`IsSet`/`IsUnset`) are evaluated by id before each
action: a false condition records `acção ignorada: condição`; missing id/variable/value fails
closed. Nothing is evaluated as code; there are no expressions, regexes, or QML with business
logic.

Permissions: `permissionsVersion == 0` preserves migrated automations (previous behavior, with
`setDesktop` still subject to confirmation); version 1 requires each `requiredPermissions` entry to
be a valid name and to be in `grantedPermissions` — an empty list requires no grant. New saves use
1. `setDesktop` requires confirmation in both modes and fails explicitly while no desktop backend
exists; no action elevates privileges. The editor shows the warning before saving a `setDesktop`
action.

Consent: any change to trigger/path/interval/actions/variables/conditions/permissions increments
`consentRevision` and forces `consentGiven=false`/`consentRevisionAtGrant=-1`. The editor shows the
saved state via `consentValid()`, the single source of the rule. The dispatcher registers only
active automations with valid consent, across all workspaces, and reloads each automation before
firing — later revocation or deactivation blocks the trigger. `FileAppeared` watches the parent
folder with `QFileSystemWatcher`, filters by file name, and canonicalizes symlinks to prevent
targets outside allowed roots; without a folder, state is `trigger path unavailable` and there is no
watcher. `Timer` limits the interval to 60,000–86,400,000 ms.

Repeat: `repeat(runId)` requires `Completed`, refuses `Cancelled`/`Failed`/`Refused`, creates a new
UUID, reloads the saved automation, and re-evaluates consent/permissions/cooldown. Re-entry is
prevented by a stable key (`automation.id` or `draft:<uuid>`) with a 5 s cooldown on a monotonic
clock; history is limited to 50 runs. Persistence: transactional migration 6 with rollback (migrates
v5 to `permissionsVersion = 0`) and schema 5 export that accepts 1–5, rejects future
versions, and checks for orphan condition references before writing
(`migration6PreservesV5AutomationsAsLegacy`, `migration6RollsBackOnFailure`,
`rejectsDanglingAutomationReferences`, `draftRepeatIsRefusedInProduction`).

**Residual risks (disposition in the table below):** legacy records with orphan condition ids are
refused on re-save (no migration cleanup); the consent message is inaccurate for a new
automation; `consentValid()` reads SQLite on the UI thread, but the Phase 9 measurement (0.115
ms/read) did not justify making it async — the synchronous read preserves immediate revocation;
**resolved in RC:** migration 7 persists run origin and `repeat()` now reloads the current
automation from the DB (including consent), so it works after restart; drafts and legacy history
without origin are not repeatable by security decision; automatic triggers lacked compositor
observation **until Phase 10** (Task 7: `SessionStart`, `FileAppeared`, and `Timer` fired in the
real app on Plasma Wayland — `actual compositor verification`).

## 5.2 Global shortcuts, quick actions, and plugin tools (Phase 6, 2026-11-28)

**Verified.** `GlobalShortcutManager` keeps one `QAction` per context with a stable objectName
`linux-context-workspace-<uuid>` and registers sequences only by explicit user action in
Preferences — no shortcut is created by default. Invalid or non-canonical sequences and internal
duplicates are refused; a shortcut occupied by another app is refused by
`KGlobalAccel::isGlobalShortcutAvailable(sequence, component)`, without stealing. After
registering, the sequence returned by `KGlobalAccel::shortcut(action)` is the source of truth; if
the daemon keeps none, the save fails with an error. `sync()` restores saved sequences with
`Autoloading` and removes actions for missing/archived contexts; the destructor does not erase the
configuration (it only disconnects `triggered` and deletes the `QAction`s). `unregisterAll()` is
used only in tests and clears sequences without removing the `QAction`s. The component is
`QCoreApplication::applicationName()`; the live-daemon persistence test uses that default name,
with no Plasma Wayland session.

The global shortcut **does not** activate directly: the manager emits
`globalActivationRequested(id)` and `Main.qml` calls `root.activateWorkspace()`, the same path as
the button — preview and confirmation still respect `confirmBeforeActivate`. Real KGlobalAccel
dispatch was exercised via `getComponent`/`invokeShortcut` in a **unit** D-Bus test with
`kglobalacceld` alive (no Plasma Wayland; without the service the case is `QSKIP`). There is no
root, network, plugin script, or shell command in the shortcut path.

Quick actions call only existing invokables and dialogs: activate and remove go through
confirmations; favorite/duplicate/archive/capture/restore use the same paths as the buttons. Order
is stable, items have `Accessible.name` and `activeFocusOnTab`, and no business logic was added in
QML.

`tools/plugin_tool.cpp` reuses `PluginManifest::parse` and the `PluginManifest::maxManifestBytes`
constant (256 KiB), shared with `PluginRegistry::discover()`. `--validate` checks size before
`readAll()` and fails with exit 1; `--template` validates the result with the same parser before
writing. No manifest is executed: the examples in `examples/plugins/` are data. Duplicate-ID
rejection remains exclusive to discovery, which compares multiple files.

**Residual risks (disposition in the table below):** persistence depends on `kglobalacceld`; a real
inter-process conflict was observed in `virtual` KWin in Phase 10 Task 8 (real isolated bus and
sequences; no two physical monitors); a change made in kcm was not re-read until Phase 11, which
now mirrors `yourShortcutGotChanged`/`yourShortcutsChanged` D-Bus signals in a **read-only**
handler, with no polling, timers, or daemon writes (ADR-0013); the mirror was observed in compiled
product code in a helper (`virtual`), but inside the GUI process it remains `unverified`; saving the
same sequence again is idempotent; the menu was not exercised in dark theme, at 150% scale, or with
arrow/Enter inside it, and some AT-SPI observations have no committed artifact.

## 6. Process quality (deferred findings relevant to release)

- There is pre-existing formatting drift: 74 violations in 8 files from
  `clang-format --dry-run -Werror` between the configured style (LLVM/Attach) and the Allman style
  already committed (Task 1, deferred). `git clang-format --diff HEAD` is clean and CI checks only
  changed lines; global alignment was not done in this phase to avoid a wide, unrelated reformat.
- Discovered manifests have a size limit but still no signature (see §4). Context removal asks for
  confirmation; the remaining dialogs were not exercised by automated click.
- The Task 5 report mentioned "12 cases" when there are 11 slots in `tst_activation_service.cpp`
  (deferred); no versioned document repeats that count.

## Final disposition of residual risks (Phase 3.2, 2026-11-27)

All open findings in the sections above now have an explicit status. `Fixed`/`Verified` means
observed evidence; `Accepted` is an MVP decision, not a security confirmation; `Unverified` belongs
to the `unverified` grade in ADR-0007 and must not be read as success.

| § | Residual finding | Status | Disposition and evidence |
|---|---|---|---|
| 1 | Wrapper denylist | Accepted (MVP) | No shell: `QProcess::start(program, arguments)`; shells/`-c` and `flatpak run <id>` covered by `xdg_desktop_entry` tests. Unlisted variants remain out of scope. |
| 1 | `-c`/`/c` rejected only in `.desktop` tokens; user args; no UI click | Accepted / Unverified (UI) | Arguments are revalidated in `buildLaunchCommand` and passed separately; interpretation by the target app depends on that app. No automated-click proof. |
| 1 | Real 30 s timeout not run | Unverified | Coverage through simulated timeout/cancellation paths; real 30 s run not repeated. |
| 1 | Per-item index missing; completion does not distinguish success/error visually | Partially verified / Deferred (Phase 4) | `p32c-08-restore-success.png`, `p32d-09-missing-application.png`, and `p32e-10-ambiguous-same-app.png` show distinct messages; per-item index still has no dedicated UI. |
| 2 | Serializer `safeArgument()` weaker than launch | Accepted / Unverified (fuzzing) | Values revalidated at launch; no validator fuzzing. |
| 2 | `importWorkspace(data, nullptr, &error)` test does not prove rejection | Verified by another test | Real coverage in `validate()` tests; test limitation stated, no contract change. |
| 2 | `commit()` failure in `duplicate()`/`reorder()` not reproducible | Accepted | Symmetric rollback implemented; SQLite `commit()` failure is not deterministically reproducible. |
| 2 | `reorder()` does not validate the full list | Accepted | Empty lists and repeated IDs rejected; subsets from archived views are legitimate. |
| 3 | Same-UID processes allowed | Accepted (decision) | ADR-0007: no polkit, secret, or network; impact limited to window commands with no secrets. |
| 3 | Real foreign-UID caller not exercised (no `CAP_SETUID`); 64 KiB limit on UTF-8 string | Partially verified / Unverified | `nextCommandChecksPeerUid` exercises the refusal branch with a synthetic UID and does not consume the queue; `dbusPushFromOwnUidIsAccepted` covers the real D-Bus flow with the process's own UID; `oversizedPushPayloadsAreRejected` covers the limit. No real foreign caller on this machine. |
| 3 | `start()` starts all scripts; script stays loaded after abrupt exit | Fixed (clean) / Accepted (abrupt) | `dbus-monitor` captured `unloadScript(<full path>)` and `isScriptLoaded` became `false` on clean shutdown; other scripts untouched. With `SIGTERM` the script remains loaded (documented). |
| 3 | Capabilities not verified one by one | Partially verified | Tasks 4/5: probe in live session and virtual KWin; `MoveWindowBetweenDesktops` and switching across multiple desktops remain `unverified`. |
| 3 | Flatpak with private `$XDG_DATA_HOME`; manifest not built | Unverified / Accepted | No local Flatpak build; no write permission to `xdg-data/kwin`; `docs/PLATFORM_SUPPORT.md` and `docs/RELEASE_CHECKLIST.md` record the limitation. |
| 3 | Second instance showed "Backend unavailable" | **Fixed** | `InstanceController` + `org.linuxcontext.App.Raise()`; name-conflict test and live verification with `busctl`; second instance exits with code 0. Live evidence in `docs/evidence/p32-single-instance.md`. `Raise()` does not guarantee focus and does not verify UID (decision in ADR-0007 §1.6). |
| 3.1 | Dynamic titles without a stable role; GTK/XWayland/transient | Verified (safe failure) / Unverified (GTK…) | Cycles A/B failed explicitly without moving windows; cycle C succeeded with a stable title; screenshots and logs in `docs/screenshots/`. Real GTK/XWayland/transient windows remain `unverified`. |
| 3.1 | Matcher cost on dense/symmetric graphs (Phase 3.2 finding) | Accepted with documented limit | 100,000 states, memoization up to 100,000 entries, and 1,000,000 edge checks; dense 16×16 and symmetric 32×32 tests (fast failure, 4 s test threshold for loaded CI). Above the limit, conservative `ambiguous`; RSS peak not measured. |
| 3.2 | 20 s timeout is a heuristic | Verified (explicit behavior) | Cycles A and E showed `tempo esgotado (20000 ms)` and did not move windows; in cycle B the same failure was inferred from the message/state, with no timed text saved. Real startup above 20 s not exercised. |
| 3.2 | Tracker does not detect topology change | Partially verified | `unavailable` with a missing `outputName` exercised in virtual KWin with two screens; physical disconnect/reconnect remains `unverified`. |
| 4 | Manifest between 256 KiB and 1 MiB still parsed; no examples/tools | **Fixed** (Phase 6) | 256 KiB limit applied in `discover()` and in the CLI via `PluginManifest::maxManifestBytes`; examples in `examples/plugins/` and guide in `docs/PLUGIN_DEVELOPMENT.md`; no code is executed. |
| 4 | Trust tied only to ID | Accepted while declarative | No native plugin is loaded; content swap only shows wrong information in the UI. New decision required before executing plugins. |
| 4 | Trust dialog without automated click | Unverified | State tested in `tst_plugin_registry`; automated click not exercised. |
| 5 | `-wal`/`-shm` recreated later depend on `umask` | Accepted / Partially verified | `0600` applied in `open()`/migrations and tested (`databaseFilesArePrivate`, `configFilesArePrivateAfterSync`); post-checkpoint recreation depends on `umask`, with no reliable hook point without interfering with SQLite. |
| 5 | Shared data directory allows file replacement | Accepted (outside app control) | The app does not create shared directories and does not require root; risk depends on system configuration. |
| 5 | Second SQLite connection has no concurrency test | Unverified / Deferred | No deterministic concurrency test in this phase. |
| 5 | `error == nullptr` accepted; migration errors propagate | Fixed / Verified | Dedicated test blocks insertion into `schema_migrations` and verifies the propagated message. |
| 5 | Migrations isolated; no published-version upgrade | Deferred (Phase 8) | 0.1.0 has not been published yet; migration 4 tested with rollback. |
| 6 | Formatting drift | Verified and accepted | `clang-format` 23.1.5 measured 74 pre-existing violations in 8 files; `git clang-format --diff HEAD` clean; wide unrelated reformat avoided. |
| 6 | Manifests without signature; dialogs without automated click | Accepted / Unverified | Signature depends on a release decision (Phase 8); automated click not exercised (see §4). |
| 6 | Task 5 report said "12 cases" when there are 11 slots | Fixed | No versioned document repeats the count. |
| 3.3 | `saveLayoutDraft` not transactional | **Fixed in RC (Phase 9, Task 1)** | Full validation before write and all DELETE/INSERT in one transaction with rollback (`saveLayoutDraftRollsBackWholeDraftOnFailure`, SQLite trigger in test). Profiles/rules missing from the draft are not deleted (ADR-0012 §A1). |
| 3.3 | `userRuleId` in selector without `safeRuleText` | Accepted / Verified as label | `validSelector()` only checks type/size; the value is echoed in the `user-rule:<id>` reason and never executes or scores. Consumers must use `startsWith`. |
| 3.3 | `user-rule:<id>` reason as de facto contract | Accepted / Documented | Matcher reason tests; ADR-0008 and `docs/ARCHITECTURE.md` record the format and the `startsWith` requirement. |
| 3.3 | Profile/rule removal in UI | Fixed in fix wave / Unverified (UI) | The editor wires `removeProfile`/`removeUserRule` with `workspaceId` in the SQL clause; `unit-tested` coverage (`editorDraftValidationAndWorkspaceIsolation`), no AT-SPI revalidation on real Wayland. |
| 3.3 | `listDisplays` and profile restore | **Verified in RC, 1 screen** | Task 7: real KWin, `eDP-1`, empty serial, 5 rules, auto-selection, and restore by ID with exact geometry (`docs/evidence/p7-real-kwin-*.log`). |
| 3.3 | Two physical monitors, mixed scale, non-empty `outputSerial`, GTK/XWayland | Unverified (`unverified`) | The two-display virtual KWin is still labeled `virtual`; no multi-display cycle with physical monitors; see `docs/capability-matrix.md`. |
| 3.3 | Dark fields in `Light` theme | Partial / `unverified` | In the Task 6 session the historical symptom did not reproduce; a global palette binding was added as a declarative safeguard, with no attributable visual change under `org.kde.desktop`. |

## Disposition of Phase 5 residual risks (2026-11-28)

| § | Residual finding | Status | Disposition and evidence |
|---|---|---|---|
| 5.1 | Orphan condition ids in a legacy automation on re-save | Accepted / Documented | `validConditionReferences()` rejects the save with an actionable message; migration 6 does no data cleanup and there is no cleanup migration. Schema 4 import already checks references before writing (`rejectsDanglingAutomationReferences`). No data from a published version to measure incidence; ADR-0009. |
| 5.1 | Consent warning inaccurate for a new automation | Accepted / Documented | The message "Configuração alterada: consentimento revogado…" (literal UI string) also appears on the first save with a trigger that requires consent. The revocation/requirement behavior is correct; only the text is misleading. ADR-0009. |
| 5.1 | `consentValid()` does a synchronous SQLite read on the UI thread | Accepted / **Measured in RC** | `synchronousConsentChecksStayCheap()`: 0.115 ms/read (50 `consentValid` + 50 DB reads). Kept synchronous for immediate revocation; no network call and no long I/O; ADR-0009 and ADR-0012 §B3. |
| 5.1 | `repeat()` did not work for runs from previous engine sessions | **Fixed in RC (Phase 9, Task 3)** | Migration 7 persists `source_workspace_id`/`source_automation_id`; `repeatWorksAfterEngineRestart()` passes with a new UUID. Consent and `enabled` are always read from the current automation in the DB; legacy history without origin fails closed (ADR-0012 §B1). |
| 5.1 | Draft repeat refused | Security decision | With no saved record there is no way to re-evaluate consent/permissions; message "Guarde a automatização primeiro." (`draftRepeatIsRefusedInProduction`). |
| 5.1 | `setDesktop` without backend; no plugin execution | Out of scope / Verified as explicit failure | The action asks for confirmation and fails with "troca de área de trabalho indisponível". Plugins remain declarative; the Phase 6 global shortcuts do not run automations directly — they go through the same confirmation dialog (§5.2). |
| 5.1 | Automatic triggers not observed on the compositor | **`verified` in Phase 10 Task 7** (the `unverified` text is historical from Task 5) | `unit-tested` (12 cases in Phase 5, 15 slots after Phase 9 Task 5) and run list visible in the UI on real Wayland (`p5-automation-*.png`); in Phase 10 `SessionStart`/`FileAppeared`/`Timer` were observed in the real app with SQLite history (`docs/evidence/p10-automation-triggers.md`). |
| 5.1 | `clang-tidy` with original compile DB | Tooling / no code error | Exits with code 1 only because of `unknown argument: '-mno-direct-extern-access'` (GCC flag). With the filtered compile DB used in CI, 0 errors; real outputs in `docs/TESTING.md`. |

Outdated line references were fixed in this section (`activation_service.cpp`,
`automation_engine.cpp`, `xdg_desktop_entry.cpp`, `workspace_serializer.cpp`,
`workspace_repository.cpp`, `plugin_registry.cpp`, `main.cpp`, `kwin_window_backend.h`) and
`docs/capability-matrix.md` references now cite sections instead of line numbers. Final QA commands,
outputs, and screenshots are in `docs/TESTING.md`.

## Disposition of Phase 6 residual risks (2026-11-28)

| § | Residual finding | Status | Disposition and evidence |
|---|---|---|---|
| 5.2 | Real inter-process shortcut conflict | `unverified` | `isGlobalShortcutAvailable` is the contract used; the test replaces that virtual with a seam, with no second process competing for the key. No shortcut is stolen by design; ADR-0010. |
| 5.2 | Persistence depends on `kglobalacceld` | Accepted / Partially verified | `unit-tested` with a live daemon (no Plasma Wayland session): read-back after save and restore in a new manager with the same `applicationName`; without the service the case is `QSKIP`. `KGlobalAccel` uses the KDE daemon and there is no own file or documented fallback outside KDE. |
| 5.2 | Change in kcm while the app runs | **Superseded by ADR-0013** (Phase 11) | Before: `sync()` only on startup/`modelReset`, no listener. Since ADR-0013: handler connected to KGlobalAccel D-Bus signals, read-only, no polling and no writes to the daemon; public `refreshShortcuts()` and `QDBusServiceWatcher` for a late-starting daemon. Mirror observed in `virtual` in the helper (`docs/evidence/p11-shortcut-external-change.md`); GUI-process internal state and the live-session kcm remain `unverified`. |
| 5.2 | Saving the same sequence again is idempotent | Accepted | Avoids confusing its own shortcut with an external conflict; if another process changed the key, a different value is needed. |
| 5.2 | D-Bus test with default `applicationName` | Partially verified | `getComponent`/`invokeShortcut` reaches the manager by the unique action ID; the component name is the app name, with no test using an explicitly custom name. |
| 5.2 | Menu: dark theme, 150% scale, arrows/Enter, AT-SPI without artifact | `unverified` / Partially verified | `task2-*.png` screenshots on real Wayland cover button/right-click opening and confirmations; `activeFocusOnTab` and accessible names observed in the AT-SPI tree, with no screenshot for every observation. |
| 5.2 | CLI `--validate` with `readAll()` without limit | **Fixed** | `PluginManifest::maxManifestBytes` shared with discovery; size checked before reading and `validateRejectsOversizedManifest` test. |
| 5.2 | Duplicate-ID rejection not applied by CLI | Documented | A duplicate ID only exists across multiple files; the CLI validates one at a time. Discovery still rejects duplicates. |

## Phase 7 — investigation adapters (2026-11-28)

The Sway/i3 and Hyprland adapters connect only to local sockets whose path is validated
(`$SWAYSOCK` absolute with no `..`; `$XDG_RUNTIME_DIR/hypr/$HYPRLAND_INSTANCE_SIGNATURE/.socket.sock`).
There is no `QProcess`, `sh -c`, shell commands, `RUN_COMMAND`, or `dispatch`: `captureLayout()`
and `restoreLayout()` return `Unsupported`, even when they return observed windows as diagnostics.
The data contract is treated as untrusted: payload up to 4 MiB, limited Sway tree traversal (5000
nodes, depth 32), up to 2000 items in Hyprland, 1500 ms timeouts, one-request queue, and socket
close per request. An unreadable ID, invalid version, invalid JSON, or wrong type fails instead of
producing a partial inventory.

Window identity in these adapters is **session-only**: `container.id` (Sway) and `address`
(Hyprland) become strings for the current `WindowInfo` and are never stored as a persisted key —
matching/restore will continue to depend on `WindowSelector` if and when a POC authorizes
capabilities. `resourceClass`/`resourceName` come from `class`/`instance` (Sway); Hyprland does not
publish `instance`, so `resourceName` is deliberately equal to `resourceClass` and must not be read
as two independent signals. `desktopFileName` and serial numbers are left empty when the IPC does
not provide them.

Review carry-forwards, with explicit disposition:

| Finding | Status | Disposition |
|---|---|---|
| Sway `boundedInt()` uses `static_cast<int>` | Accepted / documented | Fractional geometry components and `num` are truncated; there is no evidence the IPC returns fractions. Upgrade: validate in the POC and only then consider explicit rounding. |
| Sway IDs missing, non-numeric, > 4096 chars, or outside `[0, 2^53-1]` | Fixed / fail-closed | `parseWindows()` returns empty and an error (`all-or-nothing`); no partial window is exposed (test `rejectsUnsafeWindowIds`). |
| Hyprland `resourceName == resourceClass` | Accepted / documented | Only class field available in `clients`; not interpreted as persistent identity. |
| Hyprland workspace parsing | Fixed / fail-closed | `countWorkspaces()` returns `bool` + error for invalid JSON, non-array, > 2000 items, or non-object element; `listDisplays()` propagates `Failed`. |
| Sway outputs/workspaces parsing | Fixed / fail-closed | `countWorkspaces()` returns `bool` + error; invalid output names and elements fail; `listDisplays()` propagates `Failed` (tests `rejectsInvalidOutputsJson`/`rejectsInvalidWorkspacesJson`). |
| GNOME without bus-spy D-Bus verification | `unverified` / documented | Code has no `QtDBus` and test requires synchronous callbacks; no bus was monitored and no Shell extension was written. |
| No real session on the three compositors | `unverified` | Fake `QLocalServer` servers are `unit-tested`: they prove protocol and validation, not compositor behavior. Global matrix remains empty for non-Plasma. |
| Task 3 without `clang-tidy`/release | **Fixed in Task 4** | Release build and `clang-tidy`/`clazy-standalone` with filtered compile DB run; 0 errors; outputs in `docs/TESTING.md`. |

## Phase 9 — security changes and RC status (2026-11-29)

- **A1:** `saveLayoutDraft()` now writes all profiles/rules in a single transaction with rollback,
  without deleting omitted items; explicit removal already existed and remains workspace-scoped.
- **A2:** the app data folder is now `0700` with symlink rejection; DB/sidecars/KConfig `0600`,
  with no global `umask`. The residual risk of sidecars recreated after the last reapply remains
  documented above.
- **B1/B2:** migration 7 persists run origin; `repeat()` uses the current automation from the DB,
  including current consent, after restart. Legacy history without origin and drafts are not
  repeatable. `SessionStart` is app startup, not system login. `FileAppeared` canonicalizes and
  revalidates the folder before firing; `Timer` replaces old timers for the same id.
- **B3:** consent reads measured at 0.115 ms/read and kept synchronous (immediate revocation).
- **D/E:** global palette binding in QML, with no attributable visual change under the
  `org.kde.desktop` style; CI with dev + release, `qmllint`, and manifest validation, without
  suppressing warnings.

None of this adds network, root, native plugins, telemetry, new compositors, or support for two
physical monitors. Decisions in ADR-0012; classification in `docs/RELEASE_CHECKLIST.md` and
`docs/RELEASE_PROCESS.md`; commands, outputs, and screenshots in `docs/TESTING.md`.

## Phase 14 — Sway backend (A1/B1/C1, 2026-12-02)

- **IPC surface:** Sway uses only the local `$SWAYSOCK` socket with i3-ipc framing, payload ≤ 4
  MiB, one-request queue, timeout, and fail-closed validation. No shell, no `sh -c`, no `QProcess`,
  no public arbitrary-payload API.
- **Typed `RUN_COMMAND`:** `SwayCommandBuilder` produces only the four confirmed forms
  (`move absolute position`, `resize set`, `move container to output`, `move container to workspace`)
  from validated inputs. `con_id` is strict decimal in `1..2^53-1` (no leading zero, no
  injectables); output/workspace names use a strict allowlist `[A-Za-z0-9_\-.:]`, reject `; " ' \n
  \r \t`, backticks, control chars, `..`, `/`, and invalid formats; coordinates/dimensions are
  limited. Restore overloads require a name present in the pre-validated inventory.
- **Response validation:** a `RUN_COMMAND` response must be a non-empty JSON array; each element
  must be an object with a boolean `success`; `success:false` or malformed fails closed. Tests cover
  non-JSON, non-array, missing `success`, empty array, and per-command failures.
- **A1/B1/C1:** A1 keeps Sway capabilities unadvertised in production; detection/init/fake IPC do
  not promote. B1 maps identity fail-closed (`app_id` primary; XWayland `class/instance`;
  `con_id`/PID session-only, never persisted). C1 does all-or-nothing preflight before the first
  `RUN_COMMAND`; preflight failure sends zero commands; failure after dispatch reports partial with
  detail and explicitly declares **no rollback**.
- **Injection/security tests (fake IPC, `unit-tested`):** rejection of malformed/injected con_id,
  names with metacharacters/control chars/path traversal, out-of-range geometry, malformed
  `RUN_COMMAND` responses, IDs/names missing from inventory. No test is proof of a real Sway
  compositor.
- **Limitations:** real Sway compositor `unverified` on this machine (`SWAYSOCK` missing,
  `sway`/`swaymsg` not installed); no full Sway support claimed; POC seam is test-only. Workspaces
  with spaces remain rejected by allowlist until safe syntax is confirmed.

## Phase 15 — Hyprland backend (A1/B1/C1, 2026-12-03)

- **IPC surface:** Hyprland uses only the local `.socket.sock` under
  `$XDG_RUNTIME_DIR/hypr/$HYPRLAND_INSTANCE_SIGNATURE/` (never `.socket2.sock`), one command per
  connection, 1500 ms timeout, payload ≤ 4 MiB, 2000 items, 4096 text, 4096 path, and 1..128
  signature with allowlist `[A-Za-z0-9_.-]`. No shell, no `sh -c`, no `QProcess`, no `exec_cmd`,
  `exec_raw`, `keyword`, arbitrary Lua, or public arbitrary-payload API.
- **Typed dispatch:** `HyprlandCommandBuilder` produces only the four confirmed forms
  (`dispatch hl.dsp.window.move/resize` with `address:0x...`, `relative=false`, and moves to named
  monitor/workspace). Addresses are strict hex, geometry is limited, monitor/workspace names use
  allowlist `[A-Za-z0-9_.:-]`; names with spaces, metacharacters, and invalid formats are rejected.
  Malformed `ok`/error responses fail closed.
- **A1/B1/C1:** A1 keeps Hyprland capabilities unadvertised in production; detection/init/fake IPC
  do not promote. B1 keeps volatile ids (`address`, PID, monitor index) out of persistent identity.
  C1 does all-or-nothing preflight before the first dispatch; preflight failure sends zero commands;
  failure after dispatch reports partial with detail and explicitly declares **no rollback**. Writes
  require documented version >= 0.57.0.
- **Task 5 follow-up (identity persistence):** `ActivationService::captureWorkspaceLayout()` no
  longer persists session `windowId`/`legacyWindowId` when stable signals exist or when the id is
  volatile (`0x...`), closing the Hyprland-address persistence path through capture. Legacy-only
  rules with no stable signals and a non-volatile id keep legacy behavior. Legacy data already
  persisted may still contain session ids; reads/backfill keep compatibility, but those values are
  treated as session hints, not stable identity.
- **Limitations:** real Hyprland compositor `unverified` on this machine
  (`HYPRLAND_INSTANCE_SIGNATURE` missing, `hyprland`/`hyprctl` not installed); no full Hyprland
  support claimed; POC seam is test-only. No reliable monitor serial (`serialNumber` empty). Names
  with spaces remain rejected by allowlist until safe syntax is confirmed.

## Conclusion

For the 0.1.0 scope (local prototype, no native plugins, no network), the main barriers are
implemented and tested: no shell, boundary validation (including schema 2 selectors), transactions,
closed KWin v3 protocol with separate state/result channels, conservative global assignment with
explicit failure, UID check and byte limit in the agent, `0600` on local data, single instance, and
explicit plugin trust. Phase 3.2 closed the findings that could be closed and gave status to the
rest in the table above; no `Unverified` risk is presented as existing protection. Phase 4 added C++
validation for profiles/rules, exact equality, fail-closed compatibility, and versioned
schema/migration, with its own risks recorded in §3.3 and the final table. Phase 5 added data-driven
data (no expressions), conditions by id, consent by revision, v1 *fail-closed* permissions, repeat
only for `Completed`, and versioned migrations/schema 5, with risks disposed in the Phase 5 table
and in ADR-0009. Phase 6 added global shortcuts under confirmation, quick actions that reuse
existing dialogs, and declarative tools/examples, with the "manifests are data" boundary intact;
risks are in §5.2, the Phase 6 table, and ADR-0010.

Before a wide release, priorities should be: binding trust to manifest content (before any native
plugin), validation with two physical monitors, mixed scale, non-empty `outputSerial`, and real
GTK/XWayland/transient windows, a permission reapply point for recreated `-wal`/`-shm`, cleanup of
orphan ids and the Phase 5 consent warning text, and, in Phase 6, re-reading kcm changes in real
time — **resolved in Phase 11 by ADR-0013** for changes that arrive through D-Bus signals (no
polling), with the limitation that the live-session kcm and GUI internal state remain `unverified`;
inter-process conflict has `virtual` evidence in Phase 10 Task 8. Transactional composed draft save,
`listDisplays` on real KWin (one screen), and restart repeat were resolved in Phase 9 (ADR-0012),
without claiming two physical monitors. Phase 7 added investigation adapters with validated local
sockets, strict limits, explicit failure, and session IDs. Phase 14 hardened Sway with A1/B1/C1 and
POC-gated typed `RUN_COMMAND` (no shell/arbitrary payload), and Phase 15 hardened Hyprland with
A1/B1/C1 and POC-gated typed `dispatch hl.dsp.*`, but both keep **no capabilities advertised in
production** and real compositor `unverified`; risks in ADR-0011/ADR-0014/ADR-0015. No full
Sway/Hyprland support is claimed. Release remains dependent on real POCs per compositor,
identity/domain, and release decisions already recorded — without starting native plugin execution
without a new security decision.

## Phase 11 — shortcut sync, tests, and hardware (2026-11-30)

- **Attack surface:** the `yourShortcutGotChanged`/`yourShortcutsChanged` signal handler filters by
  the `linux-context-workspace-` prefix and **only reads** the saved value; it does not call
  `setShortcut`, `registerShortcut`, `removeStoredShortcuts`, or `isGlobalShortcutAvailable`, does
  not delete daemon entries, and does not clear `m_errorMessage` from other operations (ADR-0013).
  There is no polling, no timers, and no own daemon; the watcher covers only late daemon startup. A
  local duplicate is kept as a truthful mirror with an informational error, without destroying the
  KGlobalAccel configuration.
- **Evidence and limits:** `setForeignShortcut` from an independent D-Bus connection was mirrored in
  the compiled product code in a helper (`virtual`, `docs/evidence/p11-shortcut-external-change.md`);
  GUI-process internal state and the `setShortcut` mirror are `unverified`. The AT-SPI tree read
  with `pyatspi` in isolated KWin (`virtual`) does not revalidate the user's live session;
  confirmation dialog and "Remove rule" for a window rule were not exercised
  (`docs/evidence/p11-atspi.md`). QuickTest entered CTest (`qml-layout-editor`, 3 cases; suite
  23/23 in dev and release), with no pixel diff and no new UI surface.
- **Hardware and privacy:** `kscreen-doctor -o`/`wayland-info` in the real session observed only
  `eDP-1` (`1920x1080@60`, scale 1); no virtual output was created and no user data was read or
  changed. Two physical monitors, mixed scale, serial, and dynamic topology remain
  `unverified`/`blocked`; the four ADR-0007 grades and the `virtual` label remain without promotion.
- **Process:** no tag, signature, publishing, telemetry, network, root, identity change, or version
  change. The CI runs with 19/19 steps
  (`https://github.com/NyaPuma/linux-context/actions/runs/46283717225` and
  `https://github.com/NyaPuma/linux-context/actions/runs/46306674576`) predate this phase; CI for
  the current code did not run.
