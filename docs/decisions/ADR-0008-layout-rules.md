# ADR-0008 — Layout profiles, explicit rules, and the layout editor

- Status: accepted
- Date: 2026-11-27
- Related: ADR-0004, ADR-0006, ADR-0007, Phase 4 design and plan in
  `docs/superpowers/specs/2026-11-27-layout-editor-design.md`, `docs/ROADMAP.md`,
  `docs/capability-matrix.md`, `docs/TESTING.md`, `docs/SECURITY_AUDIT.md`
- RC update (2026-11-29): decisions and outcome for Phase 9 are in `docs/decisions/ADR-0012-release-candidate.md`; the text below records the original decision.

## Context

Phase 3.2 could capture and restore windows with persistent selectors in a virtual KWin with two screens, but the layout was a volatile row in `window_layouts`: there were no per-output profiles, no user-written rules, and no way to detect incompatibility before moving windows. Phase 4 adds visual editing, profiles, matching rules, screen inventory, and data versioning without changing the legacy restore path. This ADR records the decisions and, especially, the evidence limits — no fake-backend result is presented as proof of real compositor behavior.

## Decision

### 1. Form editor, not a canvas

The editor (`src/qml/LayoutEditor.qml`) is a Kirigami page with structured lists of profiles, window rules, and user rules, plus **Validate**, **Save**, **Cancel**, **Restore this profile**, and **Add**/**Remove** buttons per row. A drag-and-drop canvas was rejected: Wayland does not allow arbitrary manipulation of other apps' windows, and that change would have been a large UI rewrite. All validation lives in C++ (`validateLayoutDraft`, `saveProfile`, `saveUserRule` in `WorkspaceListModel`); QML only builds maps and shows the result. Accessible names, tab focus, and empty/error states were checked in the AT-SPI tree in a real Plasma Wayland session (captures `task5-*.png`).

### 2. Profiles belong to the workspace

`LayoutProfile {id, workspaceId, name, outputKey, outputSerial, width, height, scalePercent, isDefault, rules}` is a child of the workspace, not of the volatile `window_layouts` row. Capturing the raw layout again creates/updates the profile for the current output and keeps the others (test `captureUpdatesCurrentProfileWithoutDeletingOthers`). The canonical output identity is non-empty `serialNumber` → `outputName` → legacy index; `scalePercent = round(ratio * 100)`. Resolution and scale are compatibility metadata, not the primary key. Recapturing an existing profile replaces its rules; since there is no `userEdited` flag, the replacement is announced explicitly in `layoutStatus` ("existing rules replaced by recapture") before saving (`captureUpdatesCurrentProfileWithoutDeletingOthers`). Legacy restore through `window_layouts` stays intact when there are no profiles.

### 3. User rules by exact equality

`UserMatchRule` requires an app identity (`desktopFileName` **or** `resourceClass`) and at least one distinguishing criterion (`windowRole` **or** `normalizedTitle`). It only produces a `High` edge when the rule is active, complete, and resolves to exactly one candidate; disabled, incomplete, or ambiguous rules do not produce an edge. There are no wildcards or regex: explicit criteria are the safety guarantee. The same one-to-one global matching from ADR-0007 still applies — `Weak`/`Probable` never move windows. `WindowSelector.userRuleId` is an editable field in the editor that links a window rule to a saved `UserMatchRule`; the id by itself is not a trust signal — the rule must exist, be active, and be complete (`userRuleIdLabelIsNotATrustSignal` and `savedUserRuleIdIsConsumedByMatcher`). The returned reason is `user-rule` when the id is empty and `user-rule:<id>` otherwise; this format is a **de facto contract**: consumers should use `startsWith("user-rule:")` (or accept the exact value `user-rule`), not compare by equality with a known id.

### 4. Screen inventory and fail-closed compatibility

New command `listDisplays` in `org.linuxcontext.kwin.v2` returns `{name, serialNumber, width, height, scale, desktopCount}`; `desktopCount` comes from `workspace.desktops.length`, using only the documented KWin API. An outdated script returns `unsupported` and the backend reports inventory unavailable — it never invents a list. `LayoutCompatibility::check(profile, displays, desktopCount)` produces explicit reasons: missing output, different resolution, desktop out of range, rules with no app, different scale, profile with no identity, or empty inventory. No window is moved when compatibility is unknown, the profile has no rules, or matching is ambiguous. The current `desktopCount` argument is authoritative, not the copy stored in the inventory.

### 5. Restore with automatic profile selection and manual recovery

`restoreWorkspaceLayout(workspaceId)` auto-selects the default profile that is compatible with the current outputs (or the only profile whose output matches); ambiguity or incompatibility fails explicitly. Normal activation uses only this automatic selection and does not interrupt the flow with dialogs. `restoreWorkspaceLayoutForProfile(workspaceId, profileId)` allows trying again after the user edits or picks another profile in the editor, and it also validates compatibility before moving windows. The editor exposes this invokable as a **Restore this profile** button per row (disabled for drafts that do not have an id yet). With no profiles, the legacy path still works.

### 6. Versioned persistence

- SQLite migration 5 creates `layout_profiles` and `match_rules` with a FK **only to `workspaces`** and `ON DELETE CASCADE`, inside the migration transaction with rollback. `window_layouts` is not referenced by these tables: it is raw, legacy data.
- Export `schemaVersion: 3` adds `profiles` and `matchRules`; import accepts 1, 2, and 3, migrating missing fields to defaults, and rejects future versions with an actionable message. No old field is removed. `WorkspaceSerializer::exportWorkspace` has no default values for the two new parameters: `WorkspaceListModel::exportWorkspaceToFile` loads profiles and rules from the repository and passes them explicitly, avoiding an empty schema 3 export (`exportsAndImportsProfilesAndRules`).
- Profile and user-rule fields go through `safeRuleText` (no `..`, newlines, `;`, `|`, `` ` ``, `$(`; size limit). **Known limitation:** in `WindowSelectorJson`/`validSelector()`, `userRuleId` is checked only as a size-limited string, not by `safeRuleText`. It is a linking id used in the match reason, never executed or used as a trust key; the referenced rule is validated in C++ before producing an edge. Consumers should treat the reason as data and use `startsWith`.

## Limitations and accepted risk

- **Two physical monitors and mixed scale:** not verified. The real two-screen evidence comes from an isolated **virtual** KWin 6.8.3 (Phase 3.2) and `output.serialNumber` was empty; profiles and compatibility have `unit-tested` coverage, not coverage on a compositor with two physical monitors.
- **`listDisplays` on real KWin:** command, payload, and script validated by C++ tests and `node --check`; it was not run against a real compositor in this phase (`unverified`).
  > **Superseded by ADR-0012 / Phase 10:** run on real KWin with one screen (Task 7) and with two **virtual** outputs (Task 5); still `unverified` for two physical monitors.
- **GTK / XWayland / transient windows:** not validated in restore with profiles; the existing policy of excluding transient and non-normal windows remains (`unverified`).
- **Deleting persisted records:** the editor wires **Remove profile** and **Remove user rule** buttons to the model invokables and reloads the page on success. `removeProfile` and `removeUserRule` take `workspaceId` and use `WHERE id = :id AND workspace_id = :workspace_id`, so a valid id from another workspace deletes nothing (`editorDraftValidationAndWorkspaceIsolation`). `saveLayoutDraft` still does not delete anything. The UI removal was wired in C++/QML, but it was not revalidated with AT-SPI navigation on real Wayland after this change (`unverified`).
  > **Verified in Phase 10 Task 9:** names, descriptions, states, focus, and dialogs read through AT-SPI (in isolated KWin); the remove buttons now have `Accessible.description`.
- **`saveLayoutDraft` is not transactional:** it validates all drafts before writing, but saves profiles and rules in a loop of separate `saveProfile`/`saveUserRule` calls. A mid-way SQLite failure can leave a partial write (`partial-write`). Accepted in this iteration; if composed saving becomes a requirement, it should move to a repository transaction with rollback.
  > **Superseded by ADR-0012 (A1):** draft saving became atomic in Phase 9.
- **Light theme:** the editor page follows the app's tokens, but fields keep the KDE style's dark palette. This is pre-existing behavior on the other pages, visible in `task5-editor-light.png`; it is not a C++ validation failure, but a visual limitation to fix.
  > **Superseded by ADR-0012 (D) / Phase 10 Task 9:** palette declared on the window; the symptom did not reproduce and the bug is **not claimed as fixed**. Matrix in `docs/evidence/p10-theme-a11y.md`.
- The four evidence levels from ADR-0007 (`unit-tested`, `simulated backend`, `actual compositor verification`, `unverified`) still apply with the same meaning. In particular, running the editor on real Wayland proves the UI, not restore with profiles or screen inventory on the compositor.

## Consequences

Phase 4 delivers editing, links to user rules, UI removal, and configurable persistence without breaking compatibility with the old format. The next safe work is to make composed saving transactional and to validate profiles/`listDisplays` on a KWin with two physical monitors and with GTK/XWayland windows — before any other-compositor backend or plugin execution.
