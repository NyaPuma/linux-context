#include "automation_trigger_dispatcher.h"

#include "application/automation_engine.h"
#include "infrastructure/workspace_repository.h"

#include <QDir>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QLoggingCategory>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTimer>
#include <QVariantMap>
#include <algorithm>

namespace {

Q_LOGGING_CATEGORY(automationTriggers, "linuxcontext.automation.triggers")

bool consentValid(const Automation& automation) {
    return automation.consentGiven &&
           automation.consentRevisionAtGrant == static_cast<qint64>(automation.consentRevision);
}

bool insideAllowedRoots(const QString& path) {
    // canonicalFilePath resolve symlinks: um atalho dentro de $HOME não pode apontar para fora.
    const QFileInfo info(path);
    QString canonical = info.canonicalFilePath();
    if (canonical.isEmpty()) {
        // O ficheiro ainda não existe (é o que o gatilho espera): resolve a pasta-mãe.
        const QString parent = QFileInfo(info.absolutePath()).canonicalFilePath();
        if (!parent.isEmpty()) {
            canonical = QDir(parent).filePath(info.fileName());
        }
    }
    const QString clean = QDir::cleanPath(canonical.isEmpty() ? path : canonical);
    QStringList roots{QDir::homePath()};
    for (const auto location :
         {QStandardPaths::AppDataLocation, QStandardPaths::AppLocalDataLocation}) {
        const QString root = QStandardPaths::writableLocation(location);
        if (!root.isEmpty()) {
            roots.append(root);
        }
    }
    for (const QString& root : roots) {
        const QFileInfo rootInfo(root);
        const QString rootCanonical = rootInfo.canonicalFilePath();
        const QString cleanRoot = QDir::cleanPath(rootCanonical.isEmpty() ? root : rootCanonical);
        if (clean == cleanRoot || clean.startsWith(cleanRoot + QStringLiteral("/"))) {
            return true;
        }
    }
    return false;
}

bool safeTriggerPath(const QString& path) {
    if (!QDir::isAbsolutePath(path) || path.size() > 256 || path.contains(QStringLiteral("..")) ||
        path.contains(QStringLiteral("${")) || !insideAllowedRoots(path)) {
        return false;
    }
    return !path.contains(u';') && !path.contains(u'|') && !path.contains(u'`') &&
           !path.contains(QStringLiteral("$("));
}

bool substituteVariables(const QString& input, const QList<AutomationVariable>& variables,
                         QString* output) {
    static const QRegularExpression namePattern(QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*$"));
    QString result;
    qsizetype index = 0;
    while (index < input.size()) {
        if (input.at(index) != u'$') {
            result.append(input.at(index));
            ++index;
            continue;
        }
        if (index + 1 >= input.size() || input.at(index + 1) != u'{') {
            return false;
        }
        const qsizetype end = input.indexOf(u'}', index + 2);
        if (end < 0) {
            return false;
        }
        const QString name = input.mid(index + 2, end - index - 2);
        if (!namePattern.match(name).hasMatch()) {
            return false;
        }
        const auto found =
            std::find_if(variables.cbegin(), variables.cend(),
                         [&name](const AutomationVariable& item) { return item.name == name; });
        if (found == variables.cend()) {
            return false;
        }
        result.append(found->value);
        index = end + 1;
    }
    *output = result;
    return true;
}

bool resolveTriggerPath(const Automation& automation, QString* path) {
    QString resolved;
    if (!substituteVariables(automation.triggerPath, automation.variables, &resolved) ||
        !safeTriggerPath(resolved)) {
        return false;
    }
    *path = resolved;
    return true;
}

} // namespace

AutomationTriggerDispatcher::AutomationTriggerDispatcher(WorkspaceRepository* repository,
                                                         AutomationEngine* engine, QObject* parent)
    : QObject(parent), m_repository(repository), m_engine(engine) {}

AutomationTriggerDispatcher::~AutomationTriggerDispatcher() {
    shutdown();
}

void AutomationTriggerDispatcher::registerTriggers() {
    shutdown();
    if (m_repository == nullptr || m_engine == nullptr) {
        return;
    }
    QString error;
    const QList<Workspace> workspaces = m_repository->listAll(&error);
    if (!error.isEmpty()) {
        qCWarning(automationTriggers) << "Erro ao listar workspaces:" << error;
        return;
    }
    for (const Workspace& workspace : workspaces) {
        const QList<Automation> automations = m_repository->automations(workspace.id, &error);
        if (!error.isEmpty()) {
            qCWarning(automationTriggers) << "Erro ao ler automatizações:" << error;
            continue;
        }
        for (const Automation& automation : automations) {
            registerAutomation(workspace.id, automation);
        }
    }
    if (!m_registrations.isEmpty()) {
        Q_EMIT registrationsChanged();
    }
}

void AutomationTriggerDispatcher::registerAutomation(const QString& workspaceId,
                                                     const Automation& automation) {
    if (!automation.enabled || !consentValid(automation)) {
        return;
    }
    switch (AutomationEngine::triggerKindOf(automation.trigger)) {
    case TriggerKind::SessionStart:
        addRegistration(workspaceId, automation, QStringLiteral("active"));
        (void)m_engine->run(automation, automation.id, {}, true);
        break;
    case TriggerKind::FileAppeared:
        registerFileAppeared(workspaceId, automation);
        break;
    case TriggerKind::Timer:
        registerTimer(workspaceId, automation);
        break;
    case TriggerKind::Manual:
        break;
    }
}

void AutomationTriggerDispatcher::registerFileAppeared(const QString& workspaceId,
                                                       const Automation& automation) {
    QString status = QStringLiteral("active");
    QString resolved;
    if (automation.triggerPath.trimmed().isEmpty()) {
        status = QStringLiteral("trigger path unavailable");
    } else if (!resolveTriggerPath(automation, &resolved)) {
        status = QStringLiteral("trigger path invalid");
    } else if (!QDir(QFileInfo(resolved).absolutePath()).exists()) {
        status = QStringLiteral("trigger path unavailable");
    }

    if (status == QStringLiteral("active")) {
        auto* watcher = new QFileSystemWatcher(this);
        watcher->setObjectName(automation.id);
        const QString parent = QFileInfo(resolved).absolutePath();
        if (watcher->addPath(parent)) {
            connect(watcher, &QFileSystemWatcher::directoryChanged, this,
                    [this, id = automation.id]() { onDirectoryChanged(id); });
            m_watchers.insert(automation.id, watcher);
            m_paths.insert(automation.id, resolved);
            m_automations.insert(automation.id, automation);
            if (QFileInfo::exists(resolved)) {
                m_seenPaths[automation.id].insert(resolved);
            }
        } else {
            delete watcher;
            status = QStringLiteral("trigger path unavailable");
        }
    }
    addRegistration(workspaceId, automation, status);
}

void AutomationTriggerDispatcher::registerTimer(const QString& workspaceId,
                                                const Automation& automation) {
    if (automation.triggerIntervalMs <= 0) {
        addRegistration(workspaceId, automation, QStringLiteral("trigger interval invalid"));
        return;
    }
    auto* timer = new QTimer(this);
    timer->setObjectName(automation.id);
    timer->setInterval(std::clamp(automation.triggerIntervalMs, kMinAutomationIntervalMs,
                                  kMaxAutomationIntervalMs));
    connect(timer, &QTimer::timeout, this, [this, id = automation.id]() { fire(id); });
    m_timers.insert(automation.id, timer);
    m_automations.insert(automation.id, automation);
    timer->start();
    addRegistration(workspaceId, automation, QStringLiteral("active"));
}

void AutomationTriggerDispatcher::onDirectoryChanged(const QString& automationId) {
    const QString path = m_paths.value(automationId);
    if (path.isEmpty()) {
        return;
    }
    QSet<QString>& seen = m_seenPaths[automationId];
    if (!QFileInfo::exists(path)) {
        seen.remove(path);
        return;
    }
    if (seen.contains(path)) {
        return;
    }
    seen.insert(path);
    fire(automationId);
}

void AutomationTriggerDispatcher::fire(const QString& automationId) {
    Automation current;
    if (!allowedNow(automationId, &current)) {
        return;
    }
    // A chave de guarda é o id: o motor impede reentrância e cooldown para a mesma automatização.
    (void)m_engine->run(current, automationId, {}, true);
}

void AutomationTriggerDispatcher::addRegistration(const QString& workspaceId,
                                                  const Automation& automation,
                                                  const QString& status) {
    m_registrations.append(
        {automation.id, workspaceId, automation.name, automation.trigger, status});
}

bool AutomationTriggerDispatcher::allowedNow(const QString& automationId,
                                             Automation* automation) const {
    const auto known = m_automations.constFind(automationId);
    if (known == m_automations.cend() || m_repository == nullptr) {
        return false;
    }
    QString error;
    const QList<Automation> stored = m_repository->automations(known->workspaceId, &error);
    if (!error.isEmpty()) {
        qCWarning(automationTriggers) << "Erro ao validar consentimento:" << error;
        return false;
    }
    for (const Automation& candidate : stored) {
        if (candidate.id == automationId) {
            if (!candidate.enabled || !consentValid(candidate)) {
                return false;
            }
            *automation = candidate;
            return true;
        }
    }
    return false;
}

QVariantList AutomationTriggerDispatcher::registeredTriggers() const {
    QVariantList result;
    for (const Registration& registration : m_registrations) {
        result.append(QVariantMap{{QStringLiteral("id"), registration.id},
                                  {QStringLiteral("workspaceId"), registration.workspaceId},
                                  {QStringLiteral("name"), registration.name},
                                  {QStringLiteral("trigger"), registration.trigger},
                                  {QStringLiteral("status"), registration.status}});
    }
    return result;
}

void AutomationTriggerDispatcher::shutdown() {
    for (QFileSystemWatcher* watcher : m_watchers) {
        delete watcher;
    }
    for (QTimer* timer : m_timers) {
        timer->stop();
        delete timer;
    }
    m_watchers.clear();
    m_timers.clear();
    m_paths.clear();
    m_automations.clear();
    m_seenPaths.clear();
    const bool wasRegistered = !m_registrations.isEmpty();
    m_registrations.clear();
    if (wasRegistered) {
        Q_EMIT registrationsChanged();
    }
}
