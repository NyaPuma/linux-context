# Design — Phase 4: layouts and rules

- Date: 2026-11-27
- Status: accepted (the user delegated the decisions; "keep going to phase 4")
- Related: ADR-0004, ADR-0005, ADR-0006, ADR-0007, `docs/ROADMAP.md` Phase 4

## Goal

Phase 3.2 validated real restore and the selectors it depends on. What is still missing is making layouts configurable by the user: editing captured rules, saving profiles per monitor/resolution, defining explicit matching rules, mapping windows to virtual desktops, and detecting incompatible layouts before moving any window.

## Goals

- A form-based visual editor (not a canvas) for window rules: app, class, role, normalized title, monitor, desktop, and geometry.
- Named profiles by output identity (`outputName`/`outputSerial`) and resolution.
- User rules with explicit criteria, validated, and given high confidence only when the criteria are unambiguous.
- Compatibility check against the current environment; an explicit failure and a recovery mode that does not move unrelated windows.
- Versioned SQLite persistence and versioned export, with no loss of old layouts.

## Non-goals

- Dragging windows on a canvas, GNOME/Sway/Hyprland backends, or executed plugins.
- Claiming support for two physical monitors or mixed scaling without real evidence.
- Redesigning other UI pages.

## Approaches

| Option | Advantage | Decision |
|---|---|---|
| Drag-and-drop canvas | Intuitive | Rejected: Wayland blocks arbitrary window control; large redesign |
| Structured form + profiles + rules | Reuses capture/restore, testable, simple QML | **Chosen** |
| JSON-only editing | Minimal code | Rejected: not visual and not accessible |

## Architecture decisions

### 1. Model

- Builder-check decision Q1: `LayoutProfile {id, workspaceId, name, outputKey, outputSerial, width, height, scalePercent, isDefault, rules}` belongs to the **workspace**, not to the volatile `window_layouts` row. A new capture updates the profile for the current output and never deletes the others. `window_layouts` stays in place for legacy data and raw capture; the legacy restore path stays intact.
- Builder-check decision Q2: `LayoutProfile.rules` is a `QList<WindowRule>` (geometry + selector); `UserMatchRule` is a separate source of edges with `workspaceId`, compared by exact equality (no wildcards/regex). `WindowSelector.userRuleId` is only an optional label that links a captured rule to a user rule; it does not replace automatic scoring.
- Builder-check decision Q5: canonical output identity = non-empty `serialNumber` → `outputName` → index only as a last legacy fallback. `scalePercent = round(devicePixelRatio * 100)`; the column is INTEGER. Resolution/scale are compatibility metadata, not the primary key.

### 2. Matching with user rules

`WindowMatcher::match(selectors, windows, QList<UserMatchRule> userRules = {})` keeps the existing contract (when the list is empty). An active rule with `desktopFileName` or `resourceClass` plus an unambiguous `windowRole`/`normalizedTitle` produces a `High` edge with the `user-rule` reason; the selector's `userRuleId` is only echoed in the reason for traceability. Disabled, incomplete, or multi-candidate rules produce no edge; `Weak`/`Probable` are never used to move a window. The legacy `legacyWindowId` keeps `Exact` priority. Decision: exact equality, not patterns — explicit criteria are the safety guarantee.

### 3. Profiles and compatibility

Builder-check decision Q3: a new `listDisplays` command in the `org.linuxcontext.kwin.v2` protocol returns `{name, serialNumber, width, height, scale, desktopCount}` — `desktopCount` comes from `workspace.desktops.length`, using only documented API. An outdated script returns `unsupported` and the backend reports unknown compatibility, never a made-up list. `LayoutCompatibility::check(profile, displays, desktopCount)` produces explicit reasons: missing output, different resolution, desktop out of range, rules with no app.

Builder-check decision Q4: `restoreWorkspaceLayout(workspaceId)` auto-selects the default profile that is compatible with the current outputs (or the profile whose output matches); if it is incompatible, it fails explicitly. `restoreWorkspaceLayoutForProfile(workspaceId, profileId)` lets the user try again after picking another profile in the editor. The automatic activation at the end of `activateWorkspace()` uses only the automatic selection — it never interrupts the flow with a dialog. No window is moved in a partial apply.

### 4. Persistence and versions

- SQLite migration 5: `layout_profiles` and `match_rules` tables, with a FK **only to `workspaces`** and `ON DELETE CASCADE`; transactional with rollback. `window_layouts` stays as raw/legacy data, with no FK from these tables.
- Export `schemaVersion: 3` adds `profiles` and `matchRules`; import accepts 1, 2, and 3, filling missing values with defaults; future versions are rejected with a clear, actionable message.
- No old field is removed; old layouts still restore through the legacy path.

### 5. UI

A new `LayoutEditor.qml` dialog connected to the existing capture/restore button: a rule list with editable fields, a profile list, and a user-rule list; Save, Validate, and Cancel buttons. All validation lives in C++ (`Q_INVOKABLE` on the model/service); QML only displays and reports errors. Empty/error/success states, accessible names, keyboard navigation, light/dark themes.

## Security

- No user rule may contain shell, `..`, newlines, or command characters.
- No window is moved when compatibility is unknown or the match is ambiguous.
- No root, network, executed plugins, or writes outside the user profile.

## Verification

Unit tests for profiles, rules, migration 5, schema 3, validation, and compatibility; real integration in a Plasma Wayland session with editing and restore; dev/release 15+ targets, static checks, validators, and light/dark screenshots. Real results go into the report; nothing is claimed with a mock.
