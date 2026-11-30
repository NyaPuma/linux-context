#include "global_shortcut_manager.h"

#include <KGlobalAccel>
#include <QAction>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusServiceWatcher>
#include <QKeySequence>
#include <QSet>
#include <QVariantMap>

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
    // O daemon pode arrancar depois da app: nesse caso não há sinal a receber.
    connect(&m_daemonWatcher, &QDBusServiceWatcher::serviceRegistered, this,
            &GlobalShortcutManager::refreshShortcuts);
}

GlobalShortcutManager::~GlobalShortcutManager() {
    // Não desregistar aqui: a destruição da QAction usa o SetInactive do KGlobalAccel e preserva
    // a configuração do atalho para o próximo arranque.
    for (const QMetaObject::Connection& connection : m_triggerConnections) {
        disconnect(connection);
    }
    m_triggerConnections.clear();
    qDeleteAll(m_actions);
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

bool GlobalShortcutManager::setShortcut(const QString& workspaceId, const QString& sequence) {
    QAction* action = m_actions.value(workspaceId, nullptr);
    if (action == nullptr) {
        setError(QStringLiteral("Contexto desconhecido."));
        return false;
    }

    const QString candidate = sequence.trimmed();
    const QKeySequence keySequence =
        QKeySequence::fromString(candidate, QKeySequence::PortableText);
    if (keySequence.isEmpty()) {
        setError(QStringLiteral("Sequência de teclas inválida."));
        return false;
    }
    const QString normalized = keySequence.toString(QKeySequence::PortableText);
    // Mesma validação do atalho local: a sequência introduzida deve ser canónica.
    const auto comparable = [](QString value) {
        value.remove(QLatin1Char(' '));
        return value.toLower();
    };
    if (comparable(normalized) != comparable(candidate)) {
        setError(QStringLiteral("Sequência de teclas inválida."));
        return false;
    }
    // Mesmo quando a sequência já está cacheada, o KGlobalAccel pode tê-la alterado
    // ou removido entretanto: validar disponibilidade e read-back antes de aceitar.
    for (auto it = m_sequences.constBegin(); it != m_sequences.constEnd(); ++it) {
        if (it.key() != workspaceId && it.value() == normalized) {
            setError(QStringLiteral("Essa sequência já está atribuída a outro contexto."));
            return false;
        }
    }
    if (!isGlobalShortcutAvailable(keySequence, componentName())) {
        // O KGlobalAccel considera "ocupada" até a nossa própria tecla registada. Só a
        // aceitamos se o valor lido para esta acção confirmar que ainda a detemos.
        bool ownedByAction = false;
        for (const QKeySequence& stored : storedShortcut(action)) {
            if (stored == keySequence) {
                ownedByAction = true;
                break;
            }
        }
        if (!ownedByAction) {
            setError(QStringLiteral("Essa sequência está ocupada por outra aplicação."));
            return false;
        }
    }
    if (!registerShortcut(action, keySequence)) {
        setError(QStringLiteral("Não foi possível registar a sequência global."));
        return false;
    }

    // O KGlobalAccel pode devolver uma sequência diferente (ou nenhuma) após um conflito.
    QString kept;
    for (const QKeySequence& stored : storedShortcut(action)) {
        if (!stored.isEmpty()) {
            kept = stored.toString(QKeySequence::PortableText);
            break;
        }
    }
    if (kept.isEmpty()) {
        setError(QStringLiteral("Não foi possível registar a sequência global."));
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
        setError(QStringLiteral("Contexto desconhecido."));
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
        auto* action = new QAction(this);
        action->setObjectName(actionName(workspaceId));
        action->setText(m_names.value(workspaceId, workspaceId));
        m_actions.insert(workspaceId, action);
        m_triggerConnections.insert(
            workspaceId, connect(action, &QAction::triggered, this, [this, workspaceId]() {
                Q_EMIT globalActivationRequested(workspaceId);
            }));

        // Autoloading restaura a sequência guardada. O KGlobalAccel já resolveu os conflitos
        // externos: consultar disponibilidade aqui faria o próprio atalho parecer um conflito.
        autoloadShortcut(action);
        for (const QKeySequence& stored : storedShortcut(action)) {
            if (stored.isEmpty()) {
                continue;
            }
            const QString normalized = stored.toString(QKeySequence::PortableText);
            if (m_sequences.values().contains(normalized)) {
                removeStoredShortcuts(action);
                setError(QStringLiteral(
                    "Sequência guardada em conflito com outro contexto; foi removida."));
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
    // O daemon é a verdade: mantemos o valor espelhado e não apagamos a entrada. Também não
    // limpamos m_errorMessage — pode pertencer a um setShortcut em curso.
    if (duplicate) {
        setError(QStringLiteral("Sequências guardadas em conflito com outro contexto; valores do "
                                "KGlobalAccel espelhados."));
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
    delete action;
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
