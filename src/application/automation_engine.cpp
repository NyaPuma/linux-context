#include "automation_engine.h"

#include <QDesktopServices>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>
#include <QUuid>
#include <QVariantMap>
#include <algorithm>
#include <cmath>
#include <optional>

namespace {

Q_LOGGING_CATEGORY(automationEngine, "linuxcontext.automation")

// Relógio monotónico: imune a ajustes de hora do sistema.
qint64 monotonicMillis() {
    QElapsedTimer timer;
    timer.start();
    return timer.msecsSinceReference();
}

bool hasShellCharacters(const QString& text) {
    return text.contains(u';') || text.contains(u'|') || text.contains(u'`') ||
           text.contains(QStringLiteral("$(")) || text.contains(u'\n');
}

bool validPlaceholderName(const QString& name) {
    static const QRegularExpression pattern(QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*$"));
    return pattern.match(name).hasMatch();
}

bool safeInputText(const QString& text) {
    return text.size() <= 256 && !text.contains(QStringLiteral("..")) && !hasShellCharacters(text);
}

// Aplica-se à string final, depois de qualquer substituição.
bool safeResolvedText(const QString& text) {
    return safeInputText(text) && !text.contains(QStringLiteral("${"));
}

bool safeVariableText(const QString& value) {
    // Texto vazio é um valor legítimo (IsSet/IsUnset precisam de o distinguir).
    return safeResolvedText(value);
}

bool pathInsideAllowedRoots(const QString& path) {
    if (!QDir::isAbsolutePath(path)) {
        return false;
    }
    const QString clean = QDir::cleanPath(path);
    QStringList roots{QDir::homePath()};
    const QString data = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (!data.isEmpty()) {
        roots.append(data);
    }
    for (const QString& root : roots) {
        const QString cleanRoot = QDir::cleanPath(root);
        if (clean == cleanRoot || clean.startsWith(cleanRoot + QStringLiteral("/"))) {
            return true;
        }
    }
    return false;
}

QString reservedValue(const QString& name, const EngineState& state, bool* found) {
    *found = true;
    if (name == QStringLiteral("lc.lastRunStatus")) {
        return state.lastRunStatus;
    }
    if (name == QStringLiteral("lc.lastActionIndex")) {
        return QString::number(state.lastActionIndex);
    }
    *found = false;
    return {};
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

QString AutomationEngine::createPending(const Automation& automation, const QString& key,
                                        Callback callback, bool consentGiven, bool countAsStart) {
    PendingRun pending;
    pending.automation = automation;
    pending.callback = std::move(callback);
    pending.state = engineState();
    pending.run.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    pending.run.startedAt = QDateTime::currentDateTimeUtc();
    pending.run.status = QStringLiteral("Running");
    const QString runId = pending.run.id;
    const QString effectiveKey = !key.isEmpty() ? key
                                 : automation.id.isEmpty()
                                     ? QStringLiteral("draft:") + pending.run.id
                                     : automation.id;
    m_pending.insert(runId, pending);
    m_runSources.insert(runId, qMakePair(automation, consentGiven));
    m_keyByRunId.insert(runId, effectiveKey);
    if (countAsStart) {
        m_lastStartByKey.insert(effectiveKey, monotonicMillis());
    }
    m_currentRunId = runId;
    Q_EMIT runningChanged();
    Q_EMIT currentLogChanged();
    return runId;
}

QString AutomationEngine::refuseRun(const Automation& automation, const QString& key,
                                    const QString& reason) {
    const QString runId = createPending(automation, key, {}, false, false);
    QTimer::singleShot(0, this,
                       [this, runId, reason] { finish(runId, QStringLiteral("Refused"), reason); });
    return runId;
}

bool AutomationEngine::canStart(const QString& key, QString* reason) {
    if (key.isEmpty()) {
        return true;
    }
    const qint64 now = monotonicMillis();
    for (auto it = m_lastStartByKey.begin(); it != m_lastStartByKey.end();) {
        if (now - it.value() >= m_cooldownMs) {
            it = m_lastStartByKey.erase(it);
        } else {
            ++it;
        }
    }
    for (const PendingRun& pending : m_pending) {
        if (m_keyByRunId.value(pending.run.id) == key) {
            *reason = QStringLiteral("Já existe uma execução em curso para esta automatização.");
            return false;
        }
    }
    const qint64 last = m_lastStartByKey.value(key, -1);
    if (last >= 0 && now - last < m_cooldownMs) {
        *reason = QStringLiteral("Repetição recusada: cooldown de 5 s entre execuções.");
        return false;
    }
    return true;
}

QString AutomationEngine::run(const Automation& automation, const QString& guardKey,
                              Callback callback, bool consentGiven) {
    // Sem chave explícita (run manual / runSaved), o id da automatização é a chave estável.
    const QString key = !guardKey.isEmpty() ? guardKey : automation.id;
    QString reason;
    if (!canStart(key, &reason)) {
        return refuseRun(automation, key, reason);
    }
    const QString runId = createPending(automation, key, std::move(callback), consentGiven, true);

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

QString AutomationEngine::run(const Automation& automation, Callback callback, bool consentGiven) {
    return run(automation, {}, std::move(callback), consentGiven);
}

QString AutomationEngine::repeat(const QString& runId) {
    const auto source = m_runSources.constFind(runId);
    const auto previous =
        std::find_if(m_runs.cbegin(), m_runs.cend(),
                     [&runId](const AutomationRun& run) { return run.id == runId; });
    if (source == m_runSources.cend() || previous == m_runs.cend() ||
        previous->status != QStringLiteral("Completed")) {
        qCWarning(automationEngine) << "Repetição recusada: execução inexistente ou não concluída.";
        return {};
    }

    Automation automation = source->first;
    const bool consentGiven = source->second;
    const QString key = m_keyByRunId.value(runId);
    QString reason;
    if (!canStart(key, &reason)) {
        qCWarning(automationEngine) << reason;
        return {};
    }

    // O estado actual (permissões e consentimento) é lido de novo, não copiado do run antigo.
    if (m_repository != nullptr && !automation.id.isEmpty()) {
        QString error;
        const QList<Automation> stored = m_repository->automations(automation.workspaceId, &error);
        if (!error.isEmpty()) {
            qCWarning(automationEngine)
                << "Repetição recusada: erro ao ler automatizações:" << error;
            return {};
        }
        const auto found =
            std::find_if(stored.cbegin(), stored.cend(), [&automation](const Automation& item) {
                return item.id == automation.id;
            });
        if (found == stored.cend()) {
            qCWarning(automationEngine) << "Repetição recusada: automatização inexistente.";
            return {};
        }
        automation = *found;
    }
    const TriggerKind kind = triggerKindOf(automation.trigger);
    if (needsConsent(kind) && consentGiven &&
        automation.consentRevisionAtGrant != static_cast<qint64>(automation.consentRevision)) {
        return refuseRun(automation, key,
                         QStringLiteral("Gatilho requer consentimento actualizado."));
    }
    return run(automation, key, {}, consentGiven);
}

EngineState AutomationEngine::engineState() const {
    return {m_runs.isEmpty() ? QString() : m_runs.first().status, -1};
}

void AutomationEngine::setCooldownMs(int cooldownMs) {
    m_cooldownMs = std::max(0, cooldownMs);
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
    return runDraft(workspaceId, name, trigger, encodedActions, consentGiven, {});
}

QString AutomationEngine::runDraft(const QString& workspaceId, const QString& name,
                                   const QString& trigger, const QStringList& encodedActions,
                                   bool consentGiven, const QString& draftId) {
    QStringList errors;
    const QList<AutomationAction> actions = decodeActions(encodedActions, &errors);
    Automation draft;
    draft.id = draftId.isEmpty() ? QUuid::createUuid().toString(QUuid::WithoutBraces) : draftId;
    draft.workspaceId = workspaceId;
    draft.name = name;
    draft.trigger = trigger;
    draft.enabled = true;
    draft.actions = actions;

    const QString key = draftId.isEmpty() ? QString() : QStringLiteral("draft:") + draftId;
    if (!errors.isEmpty()) {
        return refuseRun(draft, key, errors.join(QStringLiteral("; ")));
    }
    return run(draft, key, {}, consentGiven);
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
    QList<bool> hasExtras;
    QList<AutomationAction> actions = decodeActions(encodedActions, &errors, &hasExtras);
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
    }
    // O editor envia só tipo/destino/atraso: preserva os campos que não enviou e evita
    // revogar consentimento por uma edição que não altera permissões/condições.
    for (qsizetype index = 0; index < actions.size(); ++index) {
        if (index >= hasExtras.size() || hasExtras.at(index) ||
            index >= automation.actions.size()) {
            continue;
        }
        const AutomationAction& storedAction = automation.actions.at(index);
        actions[index].conditions = storedAction.conditions;
        actions[index].requiredPermissions = storedAction.requiredPermissions;
        actions[index].confirmBeforeRun = storedAction.confirmBeforeRun;
    }
    if (!id.isEmpty()) {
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

bool AutomationEngine::validVariable(const AutomationVariable& variable, QString* error) {
    if (!validPlaceholderName(variable.name) || !safeVariableText(variable.value)) {
        *error = QStringLiteral("variável inválida: %1").arg(variable.name);
        return false;
    }
    switch (variable.kind) {
    case AutomationVariableKind::Text:
        return true;
    case AutomationVariableKind::Number: {
        bool ok = false;
        const double value = variable.value.toDouble(&ok);
        if (!ok || !std::isfinite(value)) {
            *error = QStringLiteral("variável Number inválida: %1").arg(variable.name);
            return false;
        }
        return true;
    }
    case AutomationVariableKind::Path:
        if (!pathInsideAllowedRoots(variable.value)) {
            *error =
                QStringLiteral("variável Path fora das raízes permitidas: %1").arg(variable.name);
            return false;
        }
        return true;
    }
    return false;
}

bool AutomationEngine::resolveVariables(const QString& input,
                                        const QList<AutomationVariable>& variables,
                                        const EngineState& state, QString* output, QString* error) {
    if (!safeInputText(input)) {
        *error = QStringLiteral("destino inválido");
        return false;
    }
    QString result;
    qsizetype index = 0;
    while (index < input.size()) {
        if (input.at(index) != u'$') {
            result.append(input.at(index));
            ++index;
            continue;
        }
        if (index + 1 >= input.size() || input.at(index + 1) != u'{') {
            *error = QStringLiteral("variável malformada");
            return false;
        }
        const qsizetype end = input.indexOf(u'}', index + 2);
        if (end < 0) {
            *error = QStringLiteral("variável malformada");
            return false;
        }
        const QString name = input.mid(index + 2, end - index - 2);
        if (name.startsWith(QStringLiteral("lc."))) {
            bool found = false;
            const QString value = reservedValue(name, state, &found);
            if (!found) {
                *error = QStringLiteral("variável reservada desconhecida: %1").arg(name);
                return false;
            }
            result.append(value);
        } else {
            if (!validPlaceholderName(name)) {
                *error = QStringLiteral("variável malformada");
                return false;
            }
            const auto found =
                std::find_if(variables.cbegin(), variables.cend(),
                             [&name](const AutomationVariable& item) { return item.name == name; });
            if (found == variables.cend()) {
                *error = QStringLiteral("variável indefinida: %1").arg(name);
                return false;
            }
            if (!validVariable(*found, error)) {
                return false;
            }
            result.append(found->value);
        }
        index = end + 1;
    }
    if (!safeResolvedText(result)) {
        *error = QStringLiteral("valor resolvido inválido");
        return false;
    }
    *output = result;
    return true;
}

bool AutomationEngine::evaluateConditions(const QList<QString>& ids, const Automation& automation,
                                          const EngineState& state, bool* allowed, QString* error) {
    *allowed = true;
    for (const QString& id : ids) {
        const auto found =
            std::find_if(automation.conditions.cbegin(), automation.conditions.cend(),
                         [&id](const AutomationCondition& item) { return item.id == id; });
        if (found == automation.conditions.cend()) {
            *error = QStringLiteral("condição indefinida: %1").arg(id);
            return false;
        }
        const AutomationCondition& condition = *found;
        QString actual;
        if (condition.variableName.startsWith(QStringLiteral("lc."))) {
            bool reserved = false;
            actual = reservedValue(condition.variableName, state, &reserved);
            if (!reserved) {
                *error = QStringLiteral("variável reservada desconhecida: %1")
                             .arg(condition.variableName);
                return false;
            }
        } else {
            const auto variable =
                std::find_if(automation.variables.cbegin(), automation.variables.cend(),
                             [&condition](const AutomationVariable& item) {
                                 return item.name == condition.variableName;
                             });
            if (variable == automation.variables.cend()) {
                *error = QStringLiteral("variável indefinida: %1").arg(condition.variableName);
                return false;
            }
            if (!validVariable(*variable, error)) {
                return false;
            }
            actual = variable->value;
        }

        bool passes = false;
        switch (condition.op) {
        case AutomationConditionOp::IsSet:
            passes = !actual.isEmpty();
            break;
        case AutomationConditionOp::IsUnset:
            passes = actual.isEmpty();
            break;
        case AutomationConditionOp::Equals:
        case AutomationConditionOp::NotEquals: {
            QString expected;
            if (!resolveVariables(condition.value, automation.variables, state, &expected, error)) {
                return false;
            }
            const bool equal = actual == expected;
            passes = condition.op == AutomationConditionOp::Equals ? equal : !equal;
            break;
        }
        }
        if (!passes) {
            *allowed = false;
            return true;
        }
    }
    return true;
}

bool AutomationEngine::permissionsAllowed(const Automation& automation,
                                          const AutomationAction& action, QString* error) {
    // A versão 0 preserva automações migradas; na versão 1 uma lista vazia não exige
    // permissão alguma, e cada nome exigido tem de estar em grantedPermissions.
    if (automation.permissionsVersion == 0) {
        return true;
    }
    for (const QString& permission : action.requiredPermissions) {
        if (!automationPermissionFromName(permission).has_value()) {
            *error = QStringLiteral("permissão desconhecida: %1").arg(permission);
            return false;
        }
        if (!automation.grantedPermissions.contains(permission)) {
            *error = QStringLiteral("permissão recusada: %1").arg(permission);
            return false;
        }
    }
    return true;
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
    pending.state.lastActionIndex = pending.index;
    pending.index += 1;
    m_pending.insert(runId, pending);

    QString error;
    if (!permissionsAllowed(pending.automation, action, &error)) {
        recordStep(runId, QStringLiteral("Falha: %1").arg(error), true);
        continueAfter(runId, 0);
        return;
    }
    bool allowed = false;
    if (!evaluateConditions(action.conditions, pending.automation, pending.state, &allowed,
                            &error)) {
        recordStep(runId, QStringLiteral("Falha: %1").arg(error), true);
        continueAfter(runId, 0);
        return;
    }
    if (!allowed) {
        recordStep(runId, QStringLiteral("acção ignorada: condição"), false);
        continueAfter(runId, 0);
        return;
    }

    QString target = action.target;
    if (action.type != QStringLiteral("delay")) {
        if (!resolveVariables(action.target, pending.automation.variables, pending.state, &target,
                              &error)) {
            recordStep(runId, QStringLiteral("Falha: %1").arg(error), true);
            continueAfter(runId, 0);
            return;
        }
        if (!safeTarget(target)) {
            recordStep(runId, QStringLiteral("Falha: destino inválido após substituição."), true);
            continueAfter(runId, 0);
            return;
        }
    }
    if (action.confirmBeforeRun) {
        const QString description = QStringLiteral("Executar %1: %2?").arg(action.type, target);
        if (!m_confirmation || !m_confirmation(description)) {
            recordStep(runId, QStringLiteral("Falha: acção sem confirmação."), true);
            continueAfter(runId, 0);
            return;
        }
    }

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
        if (m_launcher == nullptr) {
            recordStep(runId, QStringLiteral("Falha: sem backend de lançamento."), true);
        } else {
            LaunchEntry entry;
            entry.workspaceId = pending.automation.workspaceId;
            entry.desktopId = target;
            entry.type = QStringLiteral("application");
            m_launcher->launch(entry, [this, runId, target](const LaunchResult& result) {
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
        const QUrl url(target, QUrl::TolerantMode);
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
                       opened ? QStringLiteral("openUrl: %1").arg(target)
                              : QStringLiteral("Falha: não foi possível abrir o URL."),
                       !opened);
        }
        continueAfter(runId, 0);
        return;
    }
    if (action.type == QStringLiteral("setDesktop")) {
        const QString description =
            QStringLiteral("Alterar a área de trabalho para %1?").arg(target);
        if (!m_confirmation || !m_confirmation(description)) {
            recordStep(runId, QStringLiteral("Falha: setDesktop sem confirmação."), true);
        } else {
            recordStep(runId,
                       QStringLiteral("Falha: troca de área de trabalho indisponível (pedido: %1).")
                           .arg(target),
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
        const QString droppedId = m_runs.last().id;
        m_runs.removeLast();
        m_runSources.remove(droppedId);
        m_keyByRunId.remove(droppedId);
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
           !hasShellCharacters(target) && !target.contains(u'|');
}

QList<AutomationAction> AutomationEngine::decodeActions(const QStringList& encodedActions,
                                                        QStringList* errors,
                                                        QList<bool>* hasExtras) {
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
        bool extras = parts.size() == 6;
        if (parts.size() > 3 && parts.size() < 6) {
            if (errors != nullptr) {
                errors->append(QStringLiteral("Acção inválida: %1").arg(encoded));
            }
        } else if (extras) {
            const QStringList ids = parts.at(3).split(u',', Qt::SkipEmptyParts);
            for (const QString& item : ids) {
                if (!item.trimmed().isEmpty()) {
                    action.conditions.append(item.trimmed());
                }
            }
            const QStringList permissions = parts.at(4).split(u',', Qt::SkipEmptyParts);
            for (const QString& item : permissions) {
                const QString name = item.trimmed();
                if (!automationPermissionFromName(name).has_value()) {
                    if (errors != nullptr) {
                        errors->append(QStringLiteral("Permissão desconhecida: %1").arg(name));
                    }
                } else {
                    action.requiredPermissions.append(name);
                }
            }
            const QString flag = parts.at(5).trimmed();
            if (flag == QStringLiteral("1") ||
                flag.compare(QStringLiteral("true"), Qt::CaseInsensitive) == 0) {
                action.confirmBeforeRun = true;
            } else if (flag != QStringLiteral("0") &&
                       flag.compare(QStringLiteral("false"), Qt::CaseInsensitive) != 0) {
                if (errors != nullptr) {
                    errors->append(QStringLiteral("Confirmação inválida: %1").arg(flag));
                }
            }
        }
        if (hasExtras != nullptr) {
            hasExtras->append(extras);
        }
        actions.append(action);
    }
    return actions;
}
