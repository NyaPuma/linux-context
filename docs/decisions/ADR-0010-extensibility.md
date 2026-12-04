# ADR-0010 — Phase 6 extensibility: global shortcuts, quick actions, and declarative plugins

- Status: accepted
- Date: 2026-11-28
- Related: design and plan in `docs/superpowers/specs/2026-11-27-extension-completion-design.md`,
  `docs/ROADMAP.md` (Phase 6), ADR-0001, ADR-0006, ADR-0007, ADR-0009,
  `docs/SECURITY_AUDIT.md`, `docs/TESTING.md`, `docs/PLUGIN_DEVELOPMENT.md`

## Context

Phase 6 left three gaps: the activation shortcut was app-local only, there was no quick-actions menu, and the plugin API had metadata and trust but no tooling for authors. The security boundary from ADR-0001 stays the same: manifests are data, never executed code. There was no need for a new dependency, a custom daemon, root, network access, or telemetry.

## Decision

### 1. Global shortcuts with `KF6::GlobalAccel`

`GlobalShortcutManager` (Application layer) creates a `QAction` per workspace with a stable objectName `linux-context-workspace-<uuid>` and uses `KGlobalAccel` to register, read, and remove sequences. Recording is done in **Preferences**, per workspace; **no shortcut is assigned by default**. `sync(workspaceIds)` is called at startup and after `modelReset` (create/remove/archive/import): it registers actions with `Autoloading` to restore what the user saved and removes actions for workspaces that no longer exist. Individual removal uses `removeAllShortcuts()`; the destructor only disconnects `triggered` connections and deletes the `QAction` objects, leaving KGlobalAccel's `SetInactive` to preserve the config for the next start. `unregisterAll()` exists only for explicit cleanup in tests: it clears sequences, keeps the `QAction` objects, and is not used for remove/archive in production.

**Confirmation is preserved.** The manager does not call `ActivationService`: it emits `globalActivationRequested(workspaceId)`. `Main.qml` forwards that signal to `root.activateWorkspace()`, exactly the same path as the Activate button — preview and confirmation dialog still respect `confirmBeforeActivate`. No activation happens "inside" the shortcut registration.

**Conflict policy.** Invalid sequences and internal duplicates are rejected with a message; a shortcut already taken by another app is rejected by `KGlobalAccel::isGlobalShortcutAvailable(sequence, component)` — we never steal the key. Re-recording the same sequence for the same workspace is idempotent. After registering, the manager reads back `KGlobalAccel::shortcut(action)` and reports the sequence the daemon kept, failing if there is none. On restore (`sync()`), it does not check availability: KGlobalAccel has already resolved external conflicts, and a genuine internal collision is resolved by removing that workspace's sequence with a warning. Persistence depends on KDE's `kglobalacceld` and the `QCoreApplication::applicationName()` component; there is no custom file and no remote sync.

**Rejected alternatives:** an external hotkey library (new dependency, inconsistent Wayland behavior) and registering shortcuts only inside the app (that already existed and does not cover "global").

### 2. Quick actions and context menu

The card delegate in `Main.qml` gained a "Quick actions" button and a right-click menu with seven items in a stable order: Activate, Capture, Restore, Favorite, Duplicate, Archive/Restore, Remove. The existing buttons call the same functions, so the button and the menu do not drift apart. Each function only forwards to existing invokables and dialogs: activation goes through the preview/confirmation path and removal goes through the remove dialog. QML adds no business rules and no state; favorite/archive labels reflect the current state, names are accessible, `activeFocusOnTab` is present, and colors come from Kirigami tokens.

### 3. Declarative plugin API, with tooling and examples

`PluginManifest::parse` is still the only source of validation: reverse-DNS ID (≤ 255), required fields, `apiVersion` exactly 1, and a closed list of capabilities. `PluginRegistry` discovers `$XDG_DATA_HOME/linuxcontext/plugins/*.json`, rejects files larger than **256 KiB** and duplicate IDs, and stores trust/activation in `$XDG_CONFIG_HOME/linuxcontext-pluginsrc`. `tools/plugin_tool.cpp` reuses the same parser and the same size-limit constant (`PluginManifest::maxManifestBytes`) in `--validate` (exit 0/1, readable error) and `--template` (id/name validated, `author=$USER` or `unknown`, `apiVersion=1`, `workspace.read`). `examples/plugins/read-only.json` and `automation.json` are valid manifests ready to copy. The CLI does not know the discovered file set: duplicate-ID rejection belongs only to discovery. **No plugin is loaded or executed**; trusting and enabling only records acceptance of metadata. Future changes require a new API version and a new security decision.

## Consequences and limitations

- The four evidence levels from ADR-0007 keep their meaning: `unit-tested` (manager and CLI, with persistence and D-Bus dispatch exercised), `simulated backend` (virtual `isGlobalShortcutAvailable` stub; no real cross-process key theft), `actual compositor verification` (only the menu and dialogs on real Plasma Wayland, captures `task2-*.png`); the startup smoke run with no runtime errors is not compositor verification, and persistence is `unit-tested` with a live `kglobalacceld` (without Plasma Wayland). `unverified` (real cross-process conflict in a live session, changes made in kcm **inside the GUI process** while the app is running — **superseded by ADR-0013** for D-Bus signals, with `virtual` evidence in the helper and no polling —, executed plugins, arrow-key navigation inside the menu, dark theme and 150% scale in the menu).
- Persistence depends on KDE (`kglobalacceld`). **Superseded by ADR-0013:** before ADR-0013, an external change made in kcm while the app was running was not re-read in real time — you had to restart or save a different value. Since ADR-0013, the daemon's D-Bus signals are mirrored at runtime, with no write to the daemon from the handler. Re-saving the same sequence is idempotent by design. Each workspace supports one sequence: `sync()` uses only the first one returned by the daemon; archiving/removing a workspace clears its shortcut without preserving it.
- `grim` does not work in this session; the `task2-*` captures were taken with the `kwin-mcp` `screenshot2` backend. Some AT-SPI observations from Task 2 do not have a committed artifact (the names and states are in the Task 2 report; the images cover the menu and confirmations).
- Phase 7 (other compositors) was **not** started: it should only begin with real proofs of concept per environment. Native plugin execution remains out of scope.
  > **Superseded by ADR-0011 / ADR-0012:** Phase 7 closed with investigation adapters marked `unverified`; no non-KWin compositor was proven in a real session.

## Phase 11 reconciliation (2026-11-30)

- The four evidence levels from ADR-0007 remain; `virtual` (isolated KWin, including the shortcut helper and the Phase 11 `pyatspi` probe) is not a fifth level and does not prove a physical monitor. This phase confirmed a single physical output `eDP-1` (`docs/evidence/p11-hardware.md`).
- The QuickTest entered CTest as `qml-layout-editor` (3 cases; suite **23/23** in dev and release), with no pixel diff and without changing the decision about declarative plugins or native code execution.
- CI runs `https://github.com/NyaPuma/linux-context/actions/runs/46283717225` and
  `https://github.com/NyaPuma/linux-context/actions/runs/46306674576` finished 19/19 `success`, but they predate Phase 11; CI for the current code on this branch did not run.
