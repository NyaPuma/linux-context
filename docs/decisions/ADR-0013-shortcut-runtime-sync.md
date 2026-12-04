# ADR-0013 — Runtime sync for externally changed shortcuts

- Status: accepted
- Date: 2026-11-30
- Related: design and plan in `docs/superpowers/specs/2026-11-30-hardware-and-api-design.md`
  (implementation decisions 1–2 and builder-check 2–3), ADR-0010, ADR-0012, `docs/ROADMAP.md`

## Context

ADR-0010 recorded that a change made in kcm while the app was running was not re-read: you had to restart or save a different value. Real session introspection confirmed that `org.kde.KGlobalAccel` emits `yourShortcutGotChanged(QStringList, int[])` and `yourShortcutsChanged(QStringList, a(ai))`, so the information is available without polling.

## Decision

`GlobalShortcutManager` subscribes, in the constructor, to both signals on the `QDBusConnection::sessionBus()` connection for service `org.kde.kglobalaccel`, object `/kglobalaccel`, interface `org.kde.KGlobalAccel`. Both are routed to the same handler, which ignores action ids that do not start with `linux-context-workspace-`. The public API `refreshShortcuts()` is idempotent and reusable; a `QDBusServiceWatcher` in `WatchForRegistration` mode connects `serviceRegistered` to `refreshShortcuts()` to cover a daemon that starts after the app (in the Qt 6 API these are the real names for `WatchForNameCreated`/`serviceCreated`).

The handler is **read-only**: for each known action it re-reads `storedShortcut(action)` and updates `m_sequences`, emitting `shortcutChanged(id, sequence)` and `contextsChanged()` only when the value changes. If the daemon cleared the key, the local value becomes `""`. If the new value duplicates another local workspace, the mirror is kept (the daemon is the source of truth) and an error message is reported in Portuguese; the daemon entry is **never** deleted. `removeStoredShortcuts`, `registerShortcut`, and `isGlobalShortcutAvailable` are not called from the handler, and `m_errorMessage` is not cleared globally — it may belong to a `setShortcut` call that is still in progress.

**Polling rejected:** there is no periodic daemon polling and no timer; the signals and the watcher cover both cases (change and late start), with no idle cost and no need for new UI surface.

## Consequences and limitations

- Two workspaces can temporarily show the same key; the state is truthful and non-destructive. The informational error stays until a later operation clears `m_errorMessage`.
- The service name is injectable in the constructor for tests only; production always uses `org.kde.kglobalaccel`. The seam tests verify external removal, duplicates, and — through a D-Bus service with a unique name on the real session — receipt of both signals and filtering by action id.
- Activation confirmation still happens in `Main.qml:activateWorkspace()`; the handler never activates a workspace.
- Manual verification with a real `kglobalacceld` and `setShortcut` from an independent process is outside CTest (builder-check 4, deferred to Task 2), because of the risk of interfering with the user's shortcuts.
