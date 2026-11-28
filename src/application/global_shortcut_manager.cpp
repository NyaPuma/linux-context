#include "global_shortcut_manager.h"

#include <KGlobalAccel>
#include <QAction>
#include <QCoreApplication>
#include <QKeySequence>
#include <QSet>
#include <QVariantMap>

namespace {

QString actionName(const QString& workspaceId) {
    return QStringLiteral("linux-context-workspace-") + workspaceId;
}

QString componentName() {
    const QString name = QCoreApplication::applicationName();
    return name.isEmpty() ? QStringLiteral("linux-context") : name;
}

} // namespace

GlobalShortcutManager::GlobalShortcutManager(QObject* parent) : QObject(parent) {}

GlobalShortcutManager::~GlobalShortcutManager() {
    for (QAction* action : m_actions) {
        KGlobalAccel::self()->removeAllShortcuts(action);
    }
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
    for (auto it = m_sequences.constBegin(); it != m_sequences.constEnd(); ++it) {
        if (it.key() != workspaceId && it.value() == normalized) {
            setError(QStringLiteral("Essa sequência já está atribuída a outro contexto."));
            return false;
        }
    }
    if (!isGlobalShortcutAvailable(keySequence, componentName())) {
        setError(QStringLiteral("Essa sequência está ocupada por outra aplicação."));
        return false;
    }
    if (!KGlobalAccel::self()->setShortcut(action, {keySequence}, KGlobalAccel::NoAutoloading)) {
        setError(QStringLiteral("Não foi possível registar a sequência global."));
        return false;
    }

    m_sequences.insert(workspaceId, normalized);
    setError({});
    Q_EMIT shortcutChanged(workspaceId, normalized);
    Q_EMIT contextsChanged();
    return true;
}

bool GlobalShortcutManager::clearShortcut(const QString& workspaceId) {
    QAction* action = m_actions.value(workspaceId, nullptr);
    if (action == nullptr) {
        setError(QStringLiteral("Contexto desconhecido."));
        return false;
    }

    KGlobalAccel::self()->removeAllShortcuts(action);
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
        connect(action, &QAction::triggered, this,
                [this, workspaceId]() { Q_EMIT globalActivationRequested(workspaceId); });

        // Autoloading restaura a sequência guardada pelo KGlobalAccel, se existir.
        KGlobalAccel::self()->setShortcut(action, QList<QKeySequence>(), KGlobalAccel::Autoloading);
        const QList<QKeySequence> loaded = KGlobalAccel::self()->shortcut(action);
        if (!loaded.isEmpty()) {
            const QString normalized = loaded.first().toString(QKeySequence::PortableText);
            if (!m_sequences.values().contains(normalized) &&
                isGlobalShortcutAvailable(loaded.first(), componentName())) {
                m_sequences.insert(workspaceId, normalized);
            } else {
                KGlobalAccel::self()->removeAllShortcuts(action);
                setError(QStringLiteral("Sequência guardada em conflito; foi removida."));
            }
        }
        changed = true;
    }
    if (changed) {
        Q_EMIT contextsChanged();
    }
}

bool GlobalShortcutManager::isGlobalShortcutAvailable(const QKeySequence& sequence,
                                                      const QString& component) const {
    return KGlobalAccel::isGlobalShortcutAvailable(sequence, component);
}

void GlobalShortcutManager::removeAction(const QString& workspaceId) {
    QAction* action = m_actions.take(workspaceId);
    if (action == nullptr) {
        return;
    }
    KGlobalAccel::self()->removeAllShortcuts(action);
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
