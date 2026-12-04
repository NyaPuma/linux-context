# Design — Phase 6: global shortcuts, quick actions, and plugin tools

- Date: 2026-11-28
- Status: accepted (the user delegated the decisions; "keep going to phase 6")
- Related: ROADMAP Phase 6, ADR-0001, ADR-0006, ADR-0007, ADR-0009

## Goal

Finish the missing Phase 6 items: configurable global shortcuts, quick actions/context menus, and development tools/examples for the plugin API. Keep the security boundary: manifests are data, never executed code.

## Goals

- Register/change/remove global shortcuts per context with `KF6::GlobalAccel`, with no silent conflicts.
- Offer a context menu with the quick actions that already exist (activate, capture, restore, favorite, archive, duplicate, remove).
- Provide a CLI for validating/generating manifest examples and docs for authors.
- No telemetry, root, network, executed plugins, or new dependencies.

## Non-goals

- Loading/running native plugins (the security decision stays; ADR-0001/SECURITY_AUDIT).
- Phase 7 (other compositors), UI redesign.

## Approaches

| Option | Decision |
|---|---|
| `KGlobalAccel` (KF6) | **Chosen** — documented KDE API, user-managed persistence, no custom daemon |
| External hotkey library | Rejected — new dependency and inconsistent Wayland behavior |
| In-app shortcut only | Already exists; does not meet the "global" requirement |
| Python plugin tool | Rejected — would duplicate validation; the C++ CLI reuses `PluginManifest::parse` |

## Decisions

### 1. Global shortcuts

`GlobalShortcutManager` (Application) owns one `QAction` per context, with a stable objectName `linux-context-workspace-<uuid>`. It uses `KGlobalAccel::self()->setShortcut(action, {sequence})`, `shortcut(action)` for reading, and `removeAllShortcuts(action)` for removal. Before saving, `isShortcutAvailable()` checks for conflicts with shortcuts already registered by the app; external conflicts are reported by KGlobalAccel itself (`GlobalShortcutLoading::NoAutoload` when needed). No global shortcut is assigned by default. The action's `activated` signal connects to the matching context activation through `ActivationService`, with no dialog in the middle of activation.

Tests use a unique objectName per test and clean up shortcuts in the destructor; when the bus does not allow global registration, the test checks only the management logic and records the limitation.

Builder-check decisions:
- Q1 — the global shortcut does **not** activate directly: the manager emits `globalActivationRequested(workspaceId)` and QML routes it through the same preview/confirmation dialog as a normal activation, respecting `confirmBeforeActivate`.
- Q2 — in-app per-context setup in a Preferences section; `sync(workspaceIds)` registers actions for all non-archived contexts and calls `removeAllShortcuts()` for removed ones (called on startup and after create/remove).
- Q3 — `KGlobalAccel::isGlobalShortcutAvailable(sequence, component)` is the source of truth; internal duplicates and external conflicts are refused with a message, never "stolen"; two contexts do not share a sequence.
- Q4 — `--template <id> <name>` validates the ID/name, writes JSON to standard output with `version=0.1.0`, `author=$USER` (or `desconhecido`), `license=MIT`, `apiVersion=1`, `capabilities=["workspace.read"]`; invalid ID or missing arguments => exit 1.

### 2. Quick actions

A context menu in the context list delegate with the actions that already exist in the model/service. QML only shows them and calls invokables; no new business logic. Stable order, accessible names, `activeFocusOnTab`, Kirigami themes. No destructive action without the existing confirmation.

### 3. Plugins

- `tools/plugin-tool.cpp`: CLI with `--validate <manifest.json>` (uses `PluginManifest::parse`, prints readable errors, exit 0/1) and `--template <id> <name>` (generates a starter manifest). No plugin code is executed.
- `examples/plugins/*.json`: two valid manifests (read-only and automation) that authors can copy; documented as declarative examples.
- `PluginRegistry` keeps discovering/validating/trusting/activating metadata; the CLI reuses the exact same parser to avoid drift.
- The versioned API stays at `apiVersion: 1`; future changes require a new version.

## Security

- Global shortcuts are only registered by an explicit user action; never by default.
- No plugin runs code; trust is still tied to the ID with a UI warning; examples are data.
- No root, network, shell, or writes outside the user profile.

## Verification

C++ tests for the manager (register/read/remove/conflict), QML validated and exercised in a real Plasma Wayland session with screenshots, CLI tested with a valid/invalid manifest, dev/release 17+ targets, clang-format/tidy/clazy/qmllint/validators. Document anything that could not be verified in the compositor (for example, a real conflict with another app).
