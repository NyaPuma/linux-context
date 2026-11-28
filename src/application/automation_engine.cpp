#include "automation_engine.h"

#include <QDesktopServices>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QTimer>
#include <QUrl>
#include <QUuid>
#include <QVariantMap>
#include <algorithm>

namespace {

Q_LOGGING_CATEGORY(automationEngine, "linuxcontext.automation")

bool hasShellCharacters(const QString& text) {
    return text.contains(u';') || text.contains(u'|') || text.contains(u'`') ||
           text.contains(QStringLiteral("$(")) || text.contains(u'\n');
}

} // namespace

AutomationEngine::AutomationEngine(WorkspaceRepository* repository, ApplicationLauncher* launcher,
                                   AutomationRepository* history, QObject* parent)
    : QObject(parent), m_repository(repository), m_launcher(launcher), m_history(history) {
    if (m_history != nullptr) {
        m_runs = m_history->history();
        while (m_runs.size() > AutomationRepository::kMaxRuns) {
            m_runs.removeLast();
        }
    }
}

QString AutomationEngine::run(const Automation& automation, Callback callback, bool consentGiven) {
    PendingRun pending;
    pending.automation = automation;
    pending.callback = std::move(callback);
    pending.run.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    pending.run.startedAt = QDateTime::currentDateTimeUtc();
    pending.run.status = QStringLiteral("Running");
    const QString runId = pending.run.id;
    m_pending.insert(runId, pending);
    m_currentRunId = runId;
    Q_EMIT runningChanged();
    Q_EMIT currentLogChanged();

    if (!automation.enabled) {
        QTimer::singleShot(0, this, [this, runId] {
            finish(runId, QStringLiteral("Refused"), QStringLiteral("Automatização desactivada."));
        });
        return runId;
    }
    const TriggerKind kind = triggerKindOf(automation.trigger);
    if (needsConsent(kind) && !consentGiven) {
        QTimer::singleShot(0, this, [this, runId, kind] {
            finish(runId, QStringLiteral("Refused"),
                   QStringLiteral("Gatilho requer consentimento explícito: %1")
                       .arg(static_cast<int>(kind)));
        });
        return runId;
    }

    QTimer::singleShot(0, this, [this, runId] { executeNext(runId); });
    return runId;
}

void AutomationEngine::cancel(const QString& runId) {
    if (!m_pending.contains(runId)) {
        return;
    }
    finish(runId, QStringLiteral("Cancelled"), QStringLiteral("Cancelado pelo utilizador."));
}

QList<AutomationRun> AutomationEngine::history() const {
    return m_runs;
}

bool AutomationEngine::running() const {
    return !m_pending.isEmpty();
}

QStringList AutomationEngine::currentLog() const {
    if (m_pending.contains(m_currentRunId)) {
        return m_pending.value(m_currentRunId).run.log;
    }
    for (const AutomationRun& run : m_runs) {
        if (run.id == m_currentRunId) {
            return run.log;
        }
    }
    return {};
}

QVariantList AutomationEngine::runHistory() const {
    QVariantList result;
    for (const AutomationRun& run : m_runs) {
        result.append(
            QVariantMap{{QStringLiteral("id"), run.id},
                        {QStringLiteral("startedAt"), run.startedAt.toString(Qt::ISODateWithMs)},
                        {QStringLiteral("finishedAt"), run.finishedAt.toString(Qt::ISODateWithMs)},
                        {QStringLiteral("status"), run.status},
                        {QStringLiteral("log"), run.log}});
    }
    return result;
}

void AutomationEngine::setConfirmationCallback(std::function<bool(const QString&)> callback) {
    m_confirmation = std::move(callback);
}

QString AutomationEngine::runDraft(const QString& workspaceId, const QString& name,
                                   const QString& trigger, const QStringList& encodedActions,
                                   bool consentGiven) {
    QStringList errors;
    const QList<AutomationAction> actions = decodeActions(encodedActions, &errors);
    Automation draft;
    draft.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    draft.workspaceId = workspaceId;
    draft.name = name;
    draft.trigger = trigger;
    draft.enabled = true;
    draft.actions = actions;

    if (!errors.isEmpty()) {
        const QString runId = draft.id;
        PendingRun pending;
        pending.automation = draft;
        pending.run.id = runId;
        pending.run.startedAt = QDateTime::currentDateTimeUtc();
        pending.run.status = QStringLiteral("Running");
        m_pending.insert(runId, pending);
        m_currentRunId = runId;
        QTimer::singleShot(0, this, [this, runId, errors] {
            finish(runId, QStringLiteral("Refused"), errors.join(QStringLiteral("; ")));
        });
        return runId;
    }
    return run(draft, {}, consentGiven);
}

QString AutomationEngine::runSaved(const QString& workspaceId, const QString& automationId,
                                   bool consentGiven) {
    if (m_repository == nullptr) {
        return {};
    }
    QString error;
    const QList<Automation> automations = m_repository->automations(workspaceId, &error);
    if (!error.isEmpty()) {
        qCWarning(automationEngine) << "Erro ao ler automatizações:" << error;
        return {};
    }
    for (const Automation& automation : automations) {
        if (automation.id == automationId) {
            return run(automation, {}, consentGiven);
        }
    }
    return {};
}

QString AutomationEngine::saveError() const {
    return m_saveError;
}

void AutomationEngine::setSaveError(const QString& message) {
    if (m_saveError == message) {
        return;
    }
    m_saveError = message;
    Q_EMIT saveErrorChanged();
}

QString AutomationEngine::saveAutomation(const QString& workspaceId, const QString& id,
                                         const QString& name, const QString& trigger,
                                         const QStringList& encodedActions) {
    if (m_repository == nullptr || workspaceId.trimmed().isEmpty()) {
        setSaveError(QStringLiteral("Contexto ou serviço de dados indisponível."));
        return {};
    }
    if (name.trimmed().isEmpty()) {
        setSaveError(QStringLiteral("A automatização precisa de um nome."));
        return {};
    }
    if (triggerKindOf(trigger) == TriggerKind::Manual &&
        trigger.trimmed() != QStringLiteral("manual")) {
        setSaveError(QStringLiteral("Gatilho desconhecido."));
        return {};
    }

    QStringList errors;
    QList<AutomationAction> actions = decodeActions(encodedActions, &errors);
    if (actions.isEmpty()) {
        errors.append(QStringLiteral("A automatização precisa de pelo menos uma acção."));
    }
    static const QStringList types{QStringLiteral("delay"), QStringLiteral("launch"),
                                   QStringLiteral("openUrl"), QStringLiteral("setDesktop")};
    for (const AutomationAction& action : actions) {
        if (!types.contains(action.type)) {
            errors.append(QStringLiteral("Tipo de acção desconhecido: %1").arg(action.type));
        } else if (action.type == QStringLiteral("delay")) {
            if (action.delayMs < 0 || action.delayMs > kMaxAutomationDelayMs) {
                errors.append(QStringLiteral("Atraso fora do intervalo permitido."));
            }
            if (!action.target.isEmpty()) {
                errors.append(QStringLiteral("Acção de atraso não pode ter destino."));
            }
        } else if (!safeTarget(action.target)) {
            errors.append(QStringLiteral("Destino de acção inválido."));
        }
    }
    if (!errors.isEmpty()) {
        setSaveError(errors.join(QStringLiteral("; ")));
        return {};
    }

    const auto actionsDiffer = [](const QList<AutomationAction>& lhs,
                                  const QList<AutomationAction>& rhs) {
        if (lhs.size() != rhs.size()) {
            return true;
        }
        for (qsizetype index = 0; index < lhs.size(); ++index) {
            const AutomationAction& before = lhs.at(index);
            const AutomationAction& after = rhs.at(index);
            if (before.type != after.type || before.target != after.target ||
                before.delayMs != after.delayMs || before.conditions != after.conditions ||
                before.requiredPermissions != after.requiredPermissions ||
                before.confirmBeforeRun != after.confirmBeforeRun) {
                return true;
            }
        }
        return false;
    };

    Automation automation;
    if (id.isEmpty()) {
        automation.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    } else {
        const QList<Automation> stored = m_repository->automations(workspaceId);
        const auto found = std::find_if(stored.cbegin(), stored.cend(),
                                        [&id](const Automation& item) { return item.id == id; });
        if (found == stored.cend()) {
            setSaveError(QStringLiteral("A automatização indicada já não existe."));
            return {};
        }
        automation = *found;
        // O editor envia só tipo/destino/atraso; manter os ids evita revogar consentimento à toa.
        for (qsizetype index = 0; index < qMin(actions.size(), automation.actions.size());
             ++index) {
            actions[index].id = automation.actions.at(index).id;
        }
    }
    const QString newTrigger = trigger.trimmed().toLower();
    const bool configChanged =
        automation.trigger != newTrigger || actionsDiffer(automation.actions, actions);
    automation.workspaceId = workspaceId;
    automation.name = name.trimmed();
    automation.trigger = newTrigger;
    automation.actions = actions;
    // Uma edição existente não apaga variáveis, condições, permissões nem consentimento.
    if (!id.isEmpty() && configChanged) {
        ++automation.consentRevision;
        automation.consentRevisionAtGrant = -1;
    }

    QString error;
    if (!m_repository->saveAutomation(automation, &error)) {
        setSaveError(error.isEmpty() ? QStringLiteral("Não foi possível guardar a automatização.")
                                     : error);
        return {};
    }
    setSaveError({});
    return automation.id;
}

QStringList AutomationEngine::previewDraft(const QStringList& encodedActions,
                                           const QString& trigger, bool consentGiven) const {
    QStringList lines;
    if (needsConsent(triggerKindOf(trigger)) && !consentGiven) {
        lines.append(QStringLiteral("Recusado: este gatilho exige consentimento explícito."));
    }
    QStringList errors;
    const QList<AutomationAction> actions = decodeActions(encodedActions, &errors);
    for (const QString& error : errors) {
        lines.append(error);
    }
    for (const AutomationAction& action : actions) {
        if (action.type == QStringLiteral("delay")) {
            lines.append(QStringLiteral("Atraso: %1 ms").arg(action.delayMs));
        } else if (action.type == QStringLiteral("launch") ||
                   action.type == QStringLiteral("openUrl") ||
                   action.type == QStringLiteral("setDesktop")) {
            lines.append(QStringLiteral("%1: %2").arg(action.type, action.target));
        } else {
            lines.append(QStringLiteral("Acção desconhecida: %1").arg(action.type));
        }
    }
    return lines;
}

QVariantList AutomationEngine::savedAutomations(const QString& workspaceId) const {
    QVariantList result;
    if (m_repository == nullptr) {
        return result;
    }
    QString error;
    const QList<Automation> automations = m_repository->automations(workspaceId, &error);
    if (!error.isEmpty()) {
        qCWarning(automationEngine) << "Erro ao ler automatizações:" << error;
        return result;
    }
    for (const Automation& automation : automations) {
        result.append(QVariantMap{{QStringLiteral("id"), automation.id},
                                  {QStringLiteral("name"), automation.name},
                                  {QStringLiteral("trigger"), automation.trigger},
                                  {QStringLiteral("enabled"), automation.enabled}});
    }
    return result;
}

void AutomationEngine::cancelRun(const QString& runId) {
    cancel(runId);
}

void AutomationEngine::executeNext(const QString& runId) {
    if (!m_pending.contains(runId)) {
        return;
    }
    PendingRun pending = m_pending.value(runId);
    if (pending.index >= pending.automation.actions.size()) {
        finish(runId, pending.failed ? QStringLiteral("Failed") : QStringLiteral("Completed"));
        return;
    }
    const AutomationAction action = pending.automation.actions.at(pending.index);
    pending.index += 1;
    m_pending.insert(runId, pending);

    if (action.type == QStringLiteral("delay")) {
        if (action.delayMs < 0 || action.delayMs > kMaxAutomationDelayMs) {
            recordStep(runId, QStringLiteral("Falha: atraso fora do intervalo permitido."), true);
            continueAfter(runId, 0);
            return;
        }
        recordStep(runId, QStringLiteral("delay: %1 ms").arg(action.delayMs), false);
        continueAfter(runId, action.delayMs);
        return;
    }
    if (action.type == QStringLiteral("launch")) {
        if (!safeTarget(action.target)) {
            recordStep(runId, QStringLiteral("Falha: destino de lançamento inválido."), true);
        } else if (m_launcher == nullptr) {
            recordStep(runId, QStringLiteral("Falha: sem backend de lançamento."), true);
        } else {
            LaunchEntry entry;
            entry.workspaceId = pending.automation.workspaceId;
            entry.desktopId = action.target;
            entry.type = QStringLiteral("application");
            m_launcher->launch(
                entry, [this, runId, target = action.target](const LaunchResult& result) {
                    const bool failed = result.status != LaunchStatus::Launched;
                    recordStep(runId,
                               QStringLiteral("%1: %2 — %3")
                                   .arg(failed ? QStringLiteral("Falha") : QStringLiteral("launch"),
                                        target, result.message),
                               failed);
                    continueAfter(runId, 0);
                });
            return;
        }
        continueAfter(runId, 0);
        return;
    }
    if (action.type == QStringLiteral("openUrl")) {
        const QUrl url(action.target, QUrl::TolerantMode);
        const QString scheme = url.scheme();
        const bool supported =
            scheme == QStringLiteral("http") || scheme == QStringLiteral("https") ||
            scheme == QStringLiteral("mailto") || scheme == QStringLiteral("file");
        const bool validFile =
            scheme != QStringLiteral("file") ||
            (safeTarget(url.toLocalFile()) && QFileInfo::exists(url.toLocalFile()));
        if (!url.isValid() || !supported || !validFile) {
            recordStep(runId, QStringLiteral("Falha: URL não suportada ou inválida."), true);
        } else {
            const bool opened = QDesktopServices::openUrl(url);
            recordStep(runId,
                       opened ? QStringLiteral("openUrl: %1").arg(action.target)
                              : QStringLiteral("Falha: não foi possível abrir o URL."),
                       !opened);
        }
        continueAfter(runId, 0);
        return;
    }
    if (action.type == QStringLiteral("setDesktop")) {
        const QString description =
            QStringLiteral("Alterar a área de trabalho para %1?").arg(action.target);
        if (!m_confirmation || !m_confirmation(description)) {
            recordStep(runId, QStringLiteral("Falha: setDesktop sem confirmação."), true);
        } else {
            recordStep(runId,
                       QStringLiteral("Falha: troca de área de trabalho indisponível (pedido: %1).")
                           .arg(action.target),
                       true);
        }
        continueAfter(runId, 0);
        return;
    }
    recordStep(runId, QStringLiteral("Falha: acção desconhecida '%1'.").arg(action.type), true);
    continueAfter(runId, 0);
}

void AutomationEngine::continueAfter(const QString& runId, int delayMs) {
    QTimer::singleShot(delayMs, this, [this, runId] { executeNext(runId); });
}

void AutomationEngine::recordStep(const QString& runId, const QString& line, bool failed) {
    if (!m_pending.contains(runId)) {
        return;
    }
    PendingRun pending = m_pending.value(runId);
    pending.run.log.append(line);
    if (failed) {
        pending.failed = true;
    }
    m_pending.insert(runId, pending);
    if (runId == m_currentRunId) {
        Q_EMIT currentLogChanged();
    }
}

void AutomationEngine::finish(const QString& runId, const QString& status, const QString& logLine) {
    if (!m_pending.contains(runId)) {
        return;
    }
    const PendingRun pending = m_pending.take(runId);
    AutomationRun run = pending.run;
    run.status = status;
    run.finishedAt = QDateTime::currentDateTimeUtc();
    if (!logLine.isEmpty()) {
        run.log.append(logLine);
    }
    m_runs.prepend(run);
    while (m_runs.size() > AutomationRepository::kMaxRuns) {
        m_runs.removeLast();
    }
    if (m_history != nullptr) {
        QString error;
        if (!m_history->saveRun(run, &error)) {
            qCWarning(automationEngine) << "Erro ao guardar histórico:" << error;
        }
    }
    Q_EMIT historyChanged();
    Q_EMIT runFinished(run);
    Q_EMIT runningChanged();
    if (runId == m_currentRunId) {
        Q_EMIT currentLogChanged();
    }
    if (pending.callback) {
        pending.callback(run);
    }
}

TriggerKind AutomationEngine::triggerKindOf(const QString& trigger) {
    const QString value = trigger.trimmed().toLower();
    if (value == QStringLiteral("sessionstart") || value == QStringLiteral("session-start") ||
        value == QStringLiteral("session_start")) {
        return TriggerKind::SessionStart;
    }
    if (value == QStringLiteral("fileappeared") || value == QStringLiteral("file-appeared") ||
        value == QStringLiteral("file_appeared")) {
        return TriggerKind::FileAppeared;
    }
    if (value == QStringLiteral("timer")) {
        return TriggerKind::Timer;
    }
    return TriggerKind::Manual;
}

bool AutomationEngine::needsConsent(TriggerKind kind) {
    return kind == TriggerKind::FileAppeared || kind == TriggerKind::Timer;
}

bool AutomationEngine::safeTarget(const QString& target) {
    return !target.trimmed().isEmpty() && !target.contains(QStringLiteral("..")) &&
           !hasShellCharacters(target);
}

QList<AutomationAction> AutomationEngine::decodeActions(const QStringList& encodedActions,
                                                        QStringList* errors) {
    QList<AutomationAction> actions;
    for (const QString& encoded : encodedActions) {
        const QStringList parts = encoded.split(u'|');
        if (parts.size() < 2 || parts.at(0).trimmed().isEmpty()) {
            if (errors != nullptr) {
                errors->append(QStringLiteral("Acção inválida: %1").arg(encoded));
            }
            continue;
        }
        AutomationAction action;
        action.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        action.type = parts.at(0).trimmed();
        action.target = parts.at(1);
        if (parts.size() > 2) {
            bool ok = false;
            action.delayMs = parts.at(2).toInt(&ok);
            if (!ok) {
                if (errors != nullptr) {
                    errors->append(QStringLiteral("Atraso inválido: %1").arg(parts.at(2)));
                }
                action.delayMs = 0;
            }
        }
        actions.append(action);
    }
    return actions;
}
