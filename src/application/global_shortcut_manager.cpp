#include "global_shortcut_manager.h"

#include <KGlobalAccel>
#include <QAction>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusServiceWatcher>
#include <QKeySequence>
#include <QSet>
#include <QVariantMap>
#include <memory>

namespace {

QString actionPrefix() {
    return QStringLiteral("linux-context-workspace-");
}

QString actionName(const QString& workspaceId) {
    return actionPrefix() + workspaceId;
}

QString componentName() {
    const QString name = QCoreApplication::applicationName();
    return name.isEmpty() ? QStringLiteral("linux-context") : name;
}

} // namespace

GlobalShortcutManager::GlobalShortcutManager(QObject* parent, const QString& daemonService)
    : QObject(parent), m_daemonWatcher(daemonService, QDBusConnection::sessionBus(),
                                       QDBusServiceWatcher::WatchForRegistration) {
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (bus.isConnected()) {
        for (const QString& signal :
             {QStringLiteral("yourShortcutGotChanged"), QStringLiteral("yourShortcutsChanged")}) {
            bus.connect(daemonService, QStringLiteral("/kglobalaccel"),
                        QStringLiteral("org.kde.KGlobalAccel"), signal, this,
                        SLOT(onDaemonShortcutChanged(QStringList)));
        }
    }
    // The daemon may start after the app: in that case there is no signal to receive.
    connect(&m_daemonWatcher, &QDBusServiceWatcher::serviceRegistered, this,
            &GlobalShortcutManager::refreshShortcuts);
}

GlobalShortcutManager::~GlobalShortcutManager() {
    // Do not unregister here: destroying the QAction uses KGlobalAccel's SetInactive and preserves
    // the shortcut configuration for the next startup.
    for (const QMetaObject::Connection& connection : std::as_const(m_triggerConnections)) {
        disconnect(connection);
    }
    m_triggerConnections.clear();
    m_actions.clear();
}

QStringList GlobalShortcutManager::workspaceIds() const {
    return m_actions.keys();
}

QVariantList GlobalShortcutManager::contexts() const {
    QVariantList result;
    for (auto it = m_actions.constBegin(); it != m_actions.constEnd(); ++it) {
        QVariantMap entry;
        entry.insert(QStringLiteral("id"), it.key());
        entry.insert(QStringLiteral("name"), m_names.value(it.key(), it.key()));
        entry.insert(QStringLiteral("shortcut"), m_sequences.value(it.key()));
        result.append(entry);
    }
    return result;
}

QString GlobalShortcutManager::shortcut(const QString& workspaceId) const {
    return m_sequences.value(workspaceId);
}

QString GlobalShortcutManager::errorMessage() const {
    return m_errorMessage;
}

void GlobalShortcutManager::setWorkspaceName(const QString& workspaceId, const QString& name) {
    m_names.insert(workspaceId, name);
    if (QAction* action = m_actions.value(workspaceId, nullptr)) {
        action->setText(name);
    }
}

// reason: public API; workspaceId/sequence order is stable
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
bool GlobalShortcutManager::setShortcut(const QString& workspaceId, const QString& sequence) {
    QAction* action = m_actions.value(workspaceId, nullptr);
    if (action == nullptr) {
        setError(QStringLiteral("Unknown context."));
        return false;
    }

    const QString candidate = sequence.trimmed();
    const QKeySequence keySequence =
        QKeySequence::fromString(candidate, QKeySequence::PortableText);
    if (keySequence.isEmpty()) {
        setError(QStringLiteral("Invalid key sequence."));
        return false;
    }
    const QString normalized = keySequence.toString(QKeySequence::PortableText);
    // Same validation as the local shortcut: the entered sequence must be canonical.
    const auto comparable = [](QString value) {
        value.remove(QLatin1Char(' '));
        return value.toLower();
    };
    if (comparable(normalized) != comparable(candidate)) {
        setError(QStringLiteral("Invalid key sequence."));
        return false;
    }
    // Even when the sequence is already cached, KGlobalAccel may have changed it
    // ou removido entretanto: validar disponibilidade e read-back antes de aceitar.
    for (auto it = m_sequences.constBegin(); it != m_sequences.constEnd(); ++it) {
        if (it.key() != workspaceId && it.value() == normalized) {
            setError(QStringLiteral("That shortcut is already assigned to another workspace."));
            return false;
        }
    }
    if (!isGlobalShortcutAvailable(keySequence, componentName())) {
        // KGlobalAccel considers it "taken" even for our own registered key. Only the
        // accept it if the value read for this action confirms we still own it.
        bool ownedByAction = false;
        for (const QKeySequence& stored : storedShortcut(action)) {
            if (stored == keySequence) {
                ownedByAction = true;
                break;
            }
        }
        if (!ownedByAction) {
            setError(QStringLiteral("That shortcut is already used by another application."));
            return false;
        }
    }
    if (!registerShortcut(action, keySequence)) {
        setError(QStringLiteral("Could not register the global shortcut."));
        return false;
    }

    // KGlobalAccel may return a different sequence (or none) after a conflict.
    QString kept;
    for (const QKeySequence& stored : storedShortcut(action)) {
        if (!stored.isEmpty()) {
            kept = stored.toString(QKeySequence::PortableText);
            break;
        }
    }
    if (kept.isEmpty()) {
        setError(QStringLiteral("Could not register the global shortcut."));
        return false;
    }

    m_sequences.insert(workspaceId, kept);
    setError({});
    Q_EMIT shortcutChanged(workspaceId, kept);
    Q_EMIT contextsChanged();
    return true;
}

bool GlobalShortcutManager::clearShortcut(const QString& workspaceId) {
    QAction* action = m_actions.value(workspaceId, nullptr);
    if (action == nullptr) {
        setError(QStringLiteral("Unknown context."));
        return false;
    }

    removeStoredShortcuts(action);
    m_sequences.remove(workspaceId);
    setError({});
    Q_EMIT shortcutChanged(workspaceId, QString());
    Q_EMIT contextsChanged();
    return true;
}

void GlobalShortcutManager::sync(const QStringList& workspaceIds) {
    const QSet<QString> desired(workspaceIds.begin(), workspaceIds.end());
    for (const QString& existing : m_actions.keys()) {
        if (!desired.contains(existing)) {
            removeAction(existing);
        }
    }

    bool changed = false;
    for (const QString& workspaceId : workspaceIds) {
        if (m_actions.contains(workspaceId)) {
            continue;
        }
        auto action = std::make_unique<QAction>(this);
        action->setObjectName(actionName(workspaceId));
        action->setText(m_names.value(workspaceId, workspaceId));
        auto* actionPtr = action.release();
        m_actions.insert(workspaceId, actionPtr);
        m_triggerConnections.insert(
            workspaceId, connect(actionPtr, &QAction::triggered, this, [this, workspaceId] {
                Q_EMIT globalActivationRequested(workspaceId);
            }));

        // Autoloading restores the saved sequence. KGlobalAccel has already resolved conflicts
        // external: checking availability here would make the shortcut itself look like a conflict.
        autoloadShortcut(actionPtr);
        for (const QKeySequence& stored : storedShortcut(actionPtr)) {
            if (stored.isEmpty()) {
                continue;
            }
            const QString normalized = stored.toString(QKeySequence::PortableText);
            if (m_sequences.values().contains(normalized)) {
                removeStoredShortcuts(actionPtr);
                setError(QStringLiteral(
                    "Saved shortcut conflicts with another workspace; it was removed."));
            } else {
                m_sequences.insert(workspaceId, normalized);
            }
            break;
        }
        changed = true;
    }
    if (changed) {
        Q_EMIT contextsChanged();
    }
}

void GlobalShortcutManager::refreshShortcuts() {
    QHash<QString, QString> mirrored;
    for (auto it = m_actions.constBegin(); it != m_actions.constEnd(); ++it) {
        mirrored.insert(it.key(), QString());
        for (const QKeySequence& stored : storedShortcut(it.value())) {
            if (!stored.isEmpty()) {
                mirrored.insert(it.key(), stored.toString(QKeySequence::PortableText));
                break;
            }
        }
    }

    QSet<QString> seen;
    bool duplicate = false;
    for (auto it = mirrored.constBegin(); it != mirrored.constEnd(); ++it) {
        if (it.value().isEmpty()) {
            continue;
        }
        if (seen.contains(it.value())) {
            duplicate = true;
        }
        seen.insert(it.value());
    }

    bool changed = false;
    for (auto it = mirrored.constBegin(); it != mirrored.constEnd(); ++it) {
        if (m_sequences.value(it.key()) == it.value()) {
            continue;
        }
        m_sequences.insert(it.key(), it.value());
        Q_EMIT shortcutChanged(it.key(), it.value());
        changed = true;
    }
    if (changed) {
        Q_EMIT contextsChanged();
    }
    // The daemon is the source of truth: we keep the mirrored value and do not erase the entry. We
    // also do not clear m_errorMessage — it may belong to an in-progress setShortcut.
    if (duplicate) {
        setError(QStringLiteral("Saved shortcuts conflict with another workspace; values from "
                                "KGlobalAccel mirrored."));
    }
}

void GlobalShortcutManager::onDaemonShortcutChanged(const QStringList& actionIds) {
    for (const QString& actionId : actionIds) {
        if (actionId.startsWith(actionPrefix())) {
            refreshShortcuts();
            return;
        }
    }
}

bool GlobalShortcutManager::isGlobalShortcutAvailable(const QKeySequence& sequence,
                                                      const QString& component) const {
    return KGlobalAccel::isGlobalShortcutAvailable(sequence, component);
}

bool GlobalShortcutManager::registerShortcut(QAction* action, const QKeySequence& sequence) {
    return KGlobalAccel::self()->setShortcut(action, {sequence}, KGlobalAccel::NoAutoloading);
}

QList<QKeySequence> GlobalShortcutManager::storedShortcut(QAction* action) const {
    return KGlobalAccel::self()->shortcut(action);
}

void GlobalShortcutManager::autoloadShortcut(QAction* action) {
    KGlobalAccel::self()->setShortcut(action, QList<QKeySequence>(), KGlobalAccel::Autoloading);
}

void GlobalShortcutManager::removeStoredShortcuts(QAction* action) {
    KGlobalAccel::self()->removeAllShortcuts(action);
}

void GlobalShortcutManager::unregisterAll() {
    for (QAction* action : m_actions) {
        removeStoredShortcuts(action);
    }
    const QStringList ids = m_sequences.keys();
    m_sequences.clear();
    for (const QString& id : ids) {
        Q_EMIT shortcutChanged(id, QString());
    }
    if (!ids.isEmpty()) {
        Q_EMIT contextsChanged();
    }
    setError({});
}

void GlobalShortcutManager::removeAction(const QString& workspaceId) {
    QAction* action = m_actions.take(workspaceId);
    if (action == nullptr) {
        return;
    }
    disconnect(m_triggerConnections.take(workspaceId));
    removeStoredShortcuts(action);
    m_sequences.remove(workspaceId);
    m_names.remove(workspaceId);
    action->setParent(nullptr);
    action->deleteLater();
    Q_EMIT shortcutChanged(workspaceId, QString());
    Q_EMIT contextsChanged();
}

void GlobalShortcutManager::setError(const QString& message) {
    if (m_errorMessage == message) {
        return;
    }
    m_errorMessage = message;
    Q_EMIT errorMessageChanged();
}
