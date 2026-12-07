#include "automation_trigger_dispatcher.h"

#include "application/automation_engine.h"
#include "application/automation_path_guard.h"
#include "infrastructure/workspace_repository.h"

#include <QCoreApplication>
#include <QDir>
#include <QEvent>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QLoggingCategory>
#include <QRegularExpression>
#include <QTimer>
#include <QVariantMap>
#include <algorithm>
#include <memory>

namespace {

Q_LOGGING_CATEGORY(automationTriggers, "linuxcontext.automation.triggers")

bool consentValid(const Automation& automation) {
    return automation.consentGiven &&
           automation.consentRevisionAtGrant == static_cast<qint64>(automation.consentRevision);
}

bool safeTriggerPath(const QString& path) {
    if (!QDir::isAbsolutePath(path) || path.size() > 256 || path.contains(QStringLiteral("..")) ||
        path.contains(QStringLiteral("${")) || !AutomationPathGuard::insideAllowedRoots(path)) {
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

AutomationTriggerDispatcher::~AutomationTriggerDispatcher() = default;

void AutomationTriggerDispatcher::registerTriggers(bool fireSessionStart) {
    shutdown();
    if (m_repository == nullptr || m_engine == nullptr) {
        return;
    }
    QString error;
    const QList<Workspace> workspaces = m_repository->listAll(&error);
    if (!error.isEmpty()) {
        qCWarning(automationTriggers) << "Error listing workspaces:" << error;
        return;
    }
    for (const Workspace& workspace : workspaces) {
        const QList<Automation> automations = m_repository->automations(workspace.id, &error);
        if (!error.isEmpty()) {
            qCWarning(automationTriggers) << "Error reading automations:" << error;
            continue;
        }
        for (const Automation& automation : automations) {
            registerAutomation(workspace.id, automation, fireSessionStart);
        }
    }
    if (!m_registrations.isEmpty()) {
        Q_EMIT registrationsChanged();
    }
}

void AutomationTriggerDispatcher::registerAutomation(const QString& workspaceId,
                                                     const Automation& automation,
                                                     bool fireSessionStart) {
    if (!automation.enabled || !consentValid(automation)) {
        return;
    }
    switch (AutomationEngine::triggerKindOf(automation.trigger)) {
    case TriggerKind::SessionStart:
        addRegistration(workspaceId, automation, QStringLiteral("active"));
        if (fireSessionStart) {
            (void)m_engine->run(automation, automation.id, {}, true);
        }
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
    QString parent;
    if (automation.triggerPath.trimmed().isEmpty()) {
        status = QStringLiteral("trigger path unavailable");
    } else if (!resolveTriggerPath(automation, &resolved)) {
        status = QStringLiteral("trigger path invalid");
    } else {
        const QString absoluteParent = QFileInfo(resolved).absolutePath();
        const QString canonical = QDir(absoluteParent).canonicalPath();
        parent = canonical.isEmpty() ? absoluteParent : canonical;
        if (!safeTriggerPath(resolved) || !safeTriggerPath(parent)) {
            status = QStringLiteral("trigger path invalid");
        } else if (!QDir(parent).exists()) {
            status = QStringLiteral("trigger path unavailable");
        }
    }

    if (status == QStringLiteral("active")) {
        auto watcher = std::make_unique<QFileSystemWatcher>(this);
        watcher->setObjectName(automation.id);
        if (watcher->addPath(parent)) {
            connect(watcher.get(), &QFileSystemWatcher::directoryChanged, this,
                    [this, id = automation.id] { onDirectoryChanged(id); });
            m_paths.insert(automation.id, resolved);
            m_automations.insert(automation.id, automation);
            if (QFileInfo::exists(resolved)) {
                m_seenPaths.insert(automation.id, QSet<QString>{resolved});
            }
            m_watchers.insert(automation.id, watcher.release());
        } else {
            qCWarning(automationTriggers) << "Failed to watch trigger folder:" << parent;
            status = QStringLiteral("trigger path unavailable");
        }
    }
    addRegistration(workspaceId, automation, status);
}

void AutomationTriggerDispatcher::registerTimer(const QString& workspaceId,
                                                const Automation& automation) {
    if (automation.triggerIntervalMs < kMinAutomationIntervalMs ||
        automation.triggerIntervalMs > kMaxAutomationIntervalMs) {
        addRegistration(workspaceId, automation, QStringLiteral("trigger interval invalid"));
        return;
    }
    if (QTimer* const previous = m_timers.take(automation.id); previous != nullptr) {
        previous->stop();
        previous->disconnect(this);
        previous->setParent(nullptr);
        previous->deleteLater();
        QCoreApplication::sendPostedEvents(previous, QEvent::DeferredDelete);
    }
    auto timer = std::make_unique<QTimer>(this);
    timer->setObjectName(automation.id);
    timer->setInterval(automation.triggerIntervalMs);
    connect(timer.get(), &QTimer::timeout, this, [this, id = automation.id] { fire(id); });
    m_automations.insert(automation.id, automation);
    timer->start();
    m_timers.insert(automation.id, timer.release());
    addRegistration(workspaceId, automation, QStringLiteral("active"));
}

void AutomationTriggerDispatcher::onDirectoryChanged(const QString& automationId) {
    const QString path = m_paths.value(automationId);
    if (path.isEmpty()) {
        return;
    }
    const QString canonicalParent = QDir(QFileInfo(path).absolutePath()).canonicalPath();
    // The folder may have been replaced by a symlink after registration.
    if (!safeTriggerPath(path) || canonicalParent.isEmpty() || !safeTriggerPath(canonicalParent)) {
        for (Registration& registration : m_registrations) {
            if (registration.id == automationId) {
                if (registration.status == QStringLiteral("trigger path invalid")) {
                    break;
                }
                registration.status = QStringLiteral("trigger path invalid");
                Q_EMIT registrationsChanged();
                break;
            }
        }
        return;
    }
    auto seenIt = m_seenPaths.find(automationId);
    if (seenIt == m_seenPaths.end()) {
        seenIt = m_seenPaths.insert(automationId, QSet<QString>{});
    }
    QSet<QString>& seen = *seenIt;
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
    // The guard key is the id: the engine prevents re-entry and enforces cooldown for the same
    // automation.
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
        qCWarning(automationTriggers) << "Error validating consent:" << error;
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
    const QList<QFileSystemWatcher*> watchers = m_watchers.values();
    for (QFileSystemWatcher* watcher : watchers) {
        if (watcher == nullptr) {
            continue;
        }
        watcher->disconnect(this);
        watcher->setParent(nullptr);
        watcher->deleteLater();
        QCoreApplication::sendPostedEvents(watcher, QEvent::DeferredDelete);
    }
    const QList<QTimer*> timers = m_timers.values();
    for (QTimer* timer : timers) {
        if (timer == nullptr) {
            continue;
        }
        timer->stop();
        timer->disconnect(this);
        timer->setParent(nullptr);
        timer->deleteLater();
        QCoreApplication::sendPostedEvents(timer, QEvent::DeferredDelete);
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
