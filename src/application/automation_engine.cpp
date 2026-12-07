#include "automation_engine.h"

#include "application/automation_path_guard.h"

#include <QDesktopServices>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QMetaType>
#include <QPointer>
#include <QRegularExpression>
#include <QTimer>
#include <QUrl>
#include <QUuid>
#include <QVariantMap>
#include <algorithm>
#include <cmath>
#include <optional>

namespace {

Q_LOGGING_CATEGORY(automationEngine, "linuxcontext.automation")

// Monotonic clock: immune to system clock changes.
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

// Applies to the final string, after any substitution.
bool safeResolvedText(const QString& text) {
    return safeInputText(text) && !text.contains(QStringLiteral("${"));
}

bool safeVariableText(const QString& value) {
    // Empty text is a legitimate value (IsSet/IsUnset need to distinguish it).
    return safeResolvedText(value);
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

bool rejectDraft(QString* error, const QString& message) {
    *error = message;
    return false;
}

// reason: output pointers have distinct semantic roles
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
// roles
bool readStringField(const QVariantMap& source, const QString& key, int maxLength, QString* target,
                     QString* error) {
    const QVariant value = source.value(key);
    if (!value.isValid()) {
        return true;
    }
    if (value.typeId() != QMetaType::QString || value.toString().size() > maxLength) {
        return rejectDraft(error, QStringLiteral("Campo '%1' invalid.").arg(key));
    }
    *target = value.toString();
    return true;
}

bool readIntFieldValue(const QVariant& value, int minimum, int maximum, int* target,
                       QString* error) {
    bool ok = false;
    const qint64 number = value.toLongLong(&ok);
    if (!ok || value.typeId() == QMetaType::Bool || value.typeId() == QMetaType::QString ||
        number < minimum || number > maximum) {
        return rejectDraft(error, QStringLiteral("Invalid numeric value."));
    }
    *target = static_cast<int>(number);
    return true;
}

bool readBoolFieldValue(const QVariant& value, bool* target, QString* error) {
    if (value.typeId() != QMetaType::Bool) {
        return rejectDraft(error, QStringLiteral("Invalid boolean value."));
    }
    *target = value.toBool();
    return true;
}

bool readStringListValue(const QVariant& value, QStringList* target, QString* error) {
    if (!value.isValid()) {
        return true;
    }
    if (value.typeId() == QMetaType::QStringList) {
        *target = value.toStringList();
        return true;
    }
    if (value.typeId() != QMetaType::QVariantList) {
        return rejectDraft(error, QStringLiteral("Invalid value list."));
    }
    for (const QVariant& item : value.toList()) {
        if (item.typeId() != QMetaType::QString) {
            return rejectDraft(error, QStringLiteral("Invalid value list."));
        }
        target->append(item.toString());
    }
    return true;
}

bool variablesDiffer(const QList<AutomationVariable>& lhs, const QList<AutomationVariable>& rhs) {
    if (lhs.size() != rhs.size()) {
        return true;
    }
    for (qsizetype index = 0; index < lhs.size(); ++index) {
        if (lhs.at(index).name != rhs.at(index).name || lhs.at(index).kind != rhs.at(index).kind ||
            lhs.at(index).value != rhs.at(index).value) {
            return true;
        }
    }
    return false;
}

bool conditionsDiffer(const QList<AutomationCondition>& lhs,
                      const QList<AutomationCondition>& rhs) {
    if (lhs.size() != rhs.size()) {
        return true;
    }
    for (qsizetype index = 0; index < lhs.size(); ++index) {
        if (lhs.at(index).id != rhs.at(index).id ||
            lhs.at(index).variableName != rhs.at(index).variableName ||
            lhs.at(index).op != rhs.at(index).op || lhs.at(index).value != rhs.at(index).value) {
            return true;
        }
    }
    return false;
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
        for (const AutomationRun& run : m_runs) {
            if (run.sourceAutomationId.isEmpty()) {
                continue; // Draft or legacy record: source unavailable.
            }
            Automation source;
            source.id = run.sourceAutomationId;
            source.workspaceId = run.sourceWorkspaceId;
            m_runSources.insert(run.id, qMakePair(source, false));
            m_keyByRunId.insert(run.id, run.sourceAutomationId);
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
    pending.sourceWorkspaceId =
        automation.workspaceId.isEmpty() ? QStringLiteral("") : automation.workspaceId;
    pending.sourceAutomationId = automation.id.isEmpty() ? QStringLiteral("") : automation.id;
    const QString runId = pending.run.id;
    QString effectiveKey = key;
    if (effectiveKey.isEmpty()) {
        effectiveKey =
            automation.id.isEmpty() ? QStringLiteral("draft:") + pending.run.id : automation.id;
    }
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

// reason: output pointers have distinct semantic roles
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
QString AutomationEngine::refuseRun(const Automation& automation, const QString& key,
                                    const QString& reason, Callback callback, bool consentGiven) {
    const QString runId = createPending(automation, key, std::move(callback), consentGiven, false);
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
            *reason = QStringLiteral("A run is already in progress for this automation.");
            return false;
        }
    }
    const qint64 last = m_lastStartByKey.value(key, -1);
    if (last >= 0 && now - last < m_cooldownMs) {
        *reason = QStringLiteral("Repeat refused: 5 s cooldown between runs.");
        return false;
    }
    return true;
}

QString AutomationEngine::run(const Automation& automation, const QString& guardKey,
                              Callback callback, bool consentGiven) {
    // Without an explicit key (manual run / runSaved), the automation id is the stable key.
    const QString key = !guardKey.isEmpty() ? guardKey : automation.id;
    QString reason;
    if (!canStart(key, &reason)) {
        return refuseRun(automation, key, reason, std::move(callback), consentGiven);
    }
    if (!automation.enabled) {
        return refuseRun(automation, key, QStringLiteral("Automation disabled."),
                         std::move(callback), consentGiven);
    }
    const TriggerKind kind = triggerKindOf(automation.trigger);
    if (needsConsent(kind) && !consentGiven) {
        return refuseRun(
            automation, key,
            QStringLiteral("Trigger requires explicit consent: %1").arg(static_cast<int>(kind)),
            std::move(callback), consentGiven);
    }
    // Only a run that actually started occupies the key's cooldown slot.
    const QString runId = createPending(automation, key, std::move(callback), consentGiven, true);
    QTimer::singleShot(0, this, [this, runId] { executeNext(runId); });
    return runId;
}

QString AutomationEngine::run(const Automation& automation, Callback callback, bool consentGiven) {
    return run(automation, {}, std::move(callback), consentGiven);
}

// reason: output pointers have distinct semantic roles
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
// roles
bool AutomationEngine::resolveRepeatSource(const QString& runId, QString* sourceWorkspaceId,
                                           QString* sourceAutomationId, QString* key) {
    const auto previous =
        std::find_if(m_runs.cbegin(), m_runs.cend(),
                     [&runId](const AutomationRun& run) { return run.id == runId; });
    if (previous == m_runs.cend() || previous->status != QStringLiteral("Completed")) {
        setSaveError(QStringLiteral("Only a completed run can be repeated."));
        qCWarning(automationEngine) << "Repeat refused: run does not exist or is not completed.";
        return false;
    }
    if (m_keyByRunId.value(runId).startsWith(QStringLiteral("draft:"))) {
        // A draft has no saved record to re-evaluate consent/permissions against.
        setSaveError(QStringLiteral("Cannot repeat a draft run. Save the automation first."));
        qCWarning(automationEngine) << "Repeat refused: draft run.";
        return false;
    }
    *sourceWorkspaceId = previous->sourceWorkspaceId;
    *sourceAutomationId = previous->sourceAutomationId;
    if (sourceAutomationId->isEmpty()) {
        setSaveError(QStringLiteral("This run does not record the automation source and cannot be "
                                    "repetida."));
        qCWarning(automationEngine) << "Repeat refused: record has no source.";
        return false;
    }
    // The original key preserves the cooldown/re-entry rules defined by the source call.
    *key = m_keyByRunId.value(runId, *sourceAutomationId);
    return true;
}

// reason: output pointers have distinct semantic roles
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
bool AutomationEngine::loadRepeatAutomation(const QString& runId, const QString& sourceWorkspaceId,
                                            const QString& sourceAutomationId,
                                            Automation* automation) {
    if (m_repository != nullptr) {
        QString error;
        const QList<Automation> stored = m_repository->automations(sourceWorkspaceId, &error);
        if (!error.isEmpty()) {
            setSaveError(QStringLiteral("Could not validate the automation to repeat."));
            qCWarning(automationEngine) << "Repeat refused: error reading automations:" << error;
            return false;
        }
        const auto found = std::find_if(stored.cbegin(), stored.cend(),
                                        [&sourceAutomationId](const Automation& item) {
                                            return item.id == sourceAutomationId;
                                        });
        if (found == stored.cend()) {
            setSaveError(QStringLiteral("The specified automation no longer exists."));
            qCWarning(automationEngine) << "Repeat refused: automation does not exist.";
            return false;
        }
        *automation = *found;
        return true;
    }
    // Without a repository there is no saved entity: the in-memory copy is the only possible
    // source.
    const auto source = m_runSources.constFind(runId);
    if (source == m_runSources.cend() || source->first.id != sourceAutomationId ||
        source->first.workspaceId != sourceWorkspaceId) {
        setSaveError(QStringLiteral("The specified automation no longer exists."));
        qCWarning(automationEngine) << "Repeat refused: automation does not exist.";
        return false;
    }
    *automation = source->first;
    return true;
}

QString AutomationEngine::repeat(const QString& runId) {
    setSaveError({});
    QString sourceWorkspaceId;
    QString sourceAutomationId;
    QString key;
    if (!resolveRepeatSource(runId, &sourceWorkspaceId, &sourceAutomationId, &key)) {
        return {};
    }

    QString reason;
    if (!canStart(key, &reason)) {
        setSaveError(reason);
        qCWarning(automationEngine) << reason;
        return {};
    }

    Automation automation;
    if (!loadRepeatAutomation(runId, sourceWorkspaceId, sourceAutomationId, &automation)) {
        return {};
    }

    if (!automation.enabled) {
        setSaveError(QStringLiteral("Automation disabled."));
        return refuseRun(automation, sourceAutomationId, QStringLiteral("Automation disabled."));
    }
    const TriggerKind kind = triggerKindOf(automation.trigger);
    // Current consent of the loaded entity, never the boolean from the original run.
    const bool consent =
        automation.consentGiven &&
        automation.consentRevisionAtGrant == static_cast<qint64>(automation.consentRevision);
    if (needsConsent(kind) && !consent) {
        const QString message = QStringLiteral("Trigger requires updated consent.");
        setSaveError(message);
        return refuseRun(automation, sourceAutomationId, message);
    }
    setSaveError({});
    return run(automation, key, {}, needsConsent(kind));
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
    finish(runId, QStringLiteral("Cancelled"), QStringLiteral("Cancelled by the user."));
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
        const bool isDraft = m_keyByRunId.value(run.id).startsWith(QStringLiteral("draft:"));
        result.append(QVariantMap{
            {QStringLiteral("id"), run.id},
            {QStringLiteral("startedAt"), run.startedAt.toString(Qt::ISODateWithMs)},
            {QStringLiteral("finishedAt"), run.finishedAt.toString(Qt::ISODateWithMs)},
            {QStringLiteral("status"), run.status},
            {QStringLiteral("log"), run.log},
            {QStringLiteral("isDraft"), isDraft},
            {QStringLiteral("repeatable"), !isDraft && !run.sourceAutomationId.isEmpty() &&
                                               run.status == QStringLiteral("Completed")},
        });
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
    const QString runId = !errors.isEmpty()
                              ? refuseRun(draft, key, errors.join(QStringLiteral("; ")))
                              : run(draft, key, {}, consentGiven);
    // A draft is never a repeatable source, even if it shares the id of a saved automation.
    if (auto pending = m_pending.find(runId); pending != m_pending.end()) {
        pending->sourceWorkspaceId = QStringLiteral("");
        pending->sourceAutomationId = QStringLiteral("");
    }
    return runId;
}

// reason: output pointers have distinct semantic roles
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
QString AutomationEngine::runSaved(const QString& workspaceId, const QString& automationId,
                                   bool /*consentGiven*/) {
    if (m_repository == nullptr) {
        return {};
    }
    QString error;
    const QList<Automation> automations = m_repository->automations(workspaceId, &error);
    if (!error.isEmpty()) {
        qCWarning(automationEngine) << "Error reading automations:" << error;
        return {};
    }
    for (const Automation& automation : automations) {
        if (automation.id != automationId) {
            continue;
        }
        const TriggerKind kind = triggerKindOf(automation.trigger);
        const bool consent =
            automation.consentGiven &&
            automation.consentRevisionAtGrant == static_cast<qint64>(automation.consentRevision);
        if (needsConsent(kind) && !consent) {
            const QString message = QStringLiteral("Trigger requires updated consent.");
            setSaveError(message);
            return refuseRun(automation, automationId, message);
        }
        return run(automation, {}, needsConsent(kind));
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

// reason: Q_INVOKABLE; parameters have distinct semantic roles
// NOLINTNEXTLINE(readability-convert-member-functions-to-static)
QString AutomationEngine::createId() const {
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

// reason: Q_INVOKABLE; parameters have distinct semantic roles
// NOLINTNEXTLINE(readability-convert-member-functions-to-static)
bool AutomationEngine::triggerRequiresConsent(const QString& trigger) const {
    return needsConsent(triggerKindOf(trigger));
}

bool AutomationEngine::validTriggerConfig(const Automation& automation, QString* error) {
    const TriggerKind kind = triggerKindOf(automation.trigger);
    if (!automation.triggerPath.trimmed().isEmpty()) {
        EngineState state;
        QString resolved;
        if (!resolveVariables(automation.triggerPath, automation.variables, state, &resolved,
                              error)) {
            return false;
        }
        if (!QDir::isAbsolutePath(resolved) || !AutomationPathGuard::insideAllowedRoots(resolved)) {
            return rejectDraft(error, QStringLiteral("Trigger path outside allowed roots."));
        }
    } else if (kind == TriggerKind::FileAppeared) {
        return rejectDraft(error, QStringLiteral("File trigger requires a path."));
    }
    if (automation.triggerIntervalMs > 0 &&
        (automation.triggerIntervalMs < kMinAutomationIntervalMs ||
         automation.triggerIntervalMs > kMaxAutomationIntervalMs)) {
        return rejectDraft(error, QStringLiteral("Invalid timer interval."));
    }
    return true;
}

bool AutomationEngine::validConditionReferences(const Automation& automation, QString* error) {
    QStringList ids;
    for (const AutomationCondition& condition : automation.conditions) {
        ids.append(condition.id);
    }
    for (const AutomationAction& action : automation.actions) {
        for (const QString& id : action.conditions) {
            if (!ids.contains(id)) {
                return rejectDraft(
                    error, QStringLiteral("Action references non-existent condition: %1.").arg(id));
            }
        }
    }
    return true;
}

bool AutomationEngine::readDraftVariables(const QVariantMap& draft, DraftConfig* parsed,
                                          QString* error) {
    parsed->hasVariables = draft.contains(QStringLiteral("variables"));
    if (!parsed->hasVariables) {
        return true;
    }
    const QVariant raw = draft.value(QStringLiteral("variables"));
    if (raw.typeId() != QMetaType::QVariantList) {
        return rejectDraft(error, QStringLiteral("Invalid variables."));
    }
    QStringList names;
    for (const QVariant& item : raw.toList()) {
        if (item.typeId() != QMetaType::QVariantMap) {
            return rejectDraft(error, QStringLiteral("Each variable must be an object."));
        }
        const QVariantMap object = item.toMap();
        QString name;
        QString kindName;
        QString value;
        if (!readStringField(object, QStringLiteral("name"), 64, &name, error) ||
            !readStringField(object, QStringLiteral("kind"), 16, &kindName, error) ||
            !readStringField(object, QStringLiteral("value"), 256, &value, error)) {
            return false;
        }
        const auto variableKind = automationVariableKindFromName(kindName);
        if (name.isEmpty() || names.contains(name) || !variableKind.has_value()) {
            return rejectDraft(error, QStringLiteral("Invalid variable: %1.").arg(name));
        }
        AutomationVariable variable;
        variable.name = name;
        variable.kind = *variableKind;
        variable.value = value;
        if (!validVariable(variable, error)) {
            return false;
        }
        names.append(name);
        parsed->variables.append(variable);
    }
    return true;
}

bool AutomationEngine::readDraftConditions(const QVariantMap& draft, DraftConfig* parsed,
                                           QString* error) {
    parsed->hasConditions = draft.contains(QStringLiteral("conditions"));
    if (!parsed->hasConditions) {
        return true;
    }
    const QVariant raw = draft.value(QStringLiteral("conditions"));
    if (raw.typeId() != QMetaType::QVariantList) {
        return rejectDraft(error, QStringLiteral("Invalid conditions."));
    }
    QStringList ids;
    QStringList names;
    for (const AutomationVariable& variable : parsed->variables) {
        names.append(variable.name);
    }
    for (const QVariant& item : raw.toList()) {
        if (item.typeId() != QMetaType::QVariantMap) {
            return rejectDraft(error, QStringLiteral("Each condition must be an object."));
        }
        const QVariantMap object = item.toMap();
        QString id;
        QString variableName;
        QString opName;
        QString value;
        if (!readStringField(object, QStringLiteral("id"), 64, &id, error) ||
            !readStringField(object, QStringLiteral("variableName"), 64, &variableName, error) ||
            !readStringField(object, QStringLiteral("op"), 16, &opName, error) ||
            !readStringField(object, QStringLiteral("value"), 256, &value, error)) {
            return false;
        }
        const auto op = automationConditionOpFromName(opName);
        bool reserved = false;
        (void)reservedValue(variableName, EngineState{}, &reserved);
        if (!op.has_value() || (!reserved && !names.contains(variableName)) ||
            (!id.isEmpty() && !safeInputText(id)) || (!id.isEmpty() && ids.contains(id)) ||
            !safeInputText(value)) {
            return rejectDraft(error, QStringLiteral("Invalid condition: %1.").arg(id));
        }
        AutomationCondition condition;
        condition.id = id;
        condition.variableName = variableName;
        condition.op = *op;
        condition.value = value;
        ids.append(id);
        parsed->conditions.append(condition);
    }
    return true;
}

bool AutomationEngine::readDraftPermissions(const QVariantMap& draft, DraftConfig* parsed,
                                            QString* error) {
    parsed->hasPermissions = draft.contains(QStringLiteral("grantedPermissions"));
    if (parsed->hasPermissions &&
        !readStringListValue(draft.value(QStringLiteral("grantedPermissions")),
                             &parsed->grantedPermissions, error)) {
        return false;
    }
    for (const QString& permission : parsed->grantedPermissions) {
        if (!automationPermissionFromName(permission).has_value()) {
            return rejectDraft(error, QStringLiteral("Unknown permission: %1.").arg(permission));
        }
    }
    return true;
}

bool AutomationEngine::readDraftActions(const QStringList& encodedActions, DraftConfig* parsed,
                                        QString* error) {
    QStringList errors;
    parsed->actions = decodeActions(encodedActions, &errors, &parsed->actionHasExtras);
    if (!errors.isEmpty()) {
        return rejectDraft(error, errors.join(QStringLiteral("; ")));
    }
    if (parsed->actions.isEmpty()) {
        return rejectDraft(error, QStringLiteral("The automation needs at least one action."));
    }
    static const QStringList types{
        QStringLiteral("delay"),
        QStringLiteral("launch"),
        QStringLiteral("openUrl"),
        QStringLiteral("setDesktop"),
    };
    for (const AutomationAction& candidate : parsed->actions) {
        if (!types.contains(candidate.type)) {
            return rejectDraft(error,
                               QStringLiteral("Unknown action type: %1").arg(candidate.type));
        }
        if (candidate.type == QStringLiteral("delay")) {
            if (candidate.delayMs < 0 || candidate.delayMs > kMaxAutomationDelayMs) {
                return rejectDraft(error, QStringLiteral("Delay is outside the allowed range."));
            }
            if (!candidate.target.isEmpty()) {
                return rejectDraft(error, QStringLiteral("Delay action cannot have a target."));
            }
        } else if (!safeTarget(candidate.target)) {
            return rejectDraft(error, QStringLiteral("Invalid action target."));
        }
    }
    return true;
}

bool AutomationEngine::readDraft(const QVariantMap& draft, const QStringList& encodedActions,
                                 DraftConfig* result, QString* error) {
    DraftConfig parsed;
    if (!readStringField(draft, QStringLiteral("name"), 128, &parsed.name, error) ||
        parsed.name.trimmed().isEmpty()) {
        if (error->isEmpty()) {
            *error = QStringLiteral("The automation needs a name.");
        }
        return false;
    }
    if (!readStringField(draft, QStringLiteral("trigger"), 32, &parsed.trigger, error)) {
        return false;
    }
    parsed.trigger = parsed.trigger.trimmed().toLower();
    const TriggerKind kind = triggerKindOf(parsed.trigger);
    if (kind == TriggerKind::Manual && parsed.trigger != QStringLiteral("manual")) {
        return rejectDraft(error, QStringLiteral("Unknown trigger."));
    }

    parsed.hasTriggerPath = draft.contains(QStringLiteral("triggerPath"));
    if (parsed.hasTriggerPath &&
        !readStringField(draft, QStringLiteral("triggerPath"), 256, &parsed.triggerPath, error)) {
        return false;
    }
    parsed.hasInterval = draft.contains(QStringLiteral("triggerIntervalMs"));
    if (parsed.hasInterval &&
        !readIntFieldValue(draft.value(QStringLiteral("triggerIntervalMs")), 0,
                           kMaxAutomationIntervalMs, &parsed.triggerIntervalMs, error)) {
        return false;
    }
    parsed.hasConsent = draft.contains(QStringLiteral("consentGiven"));
    if (parsed.hasConsent && !readBoolFieldValue(draft.value(QStringLiteral("consentGiven")),
                                                 &parsed.consentGiven, error)) {
        return false;
    }

    if (!readDraftVariables(draft, &parsed, error) || !readDraftConditions(draft, &parsed, error) ||
        !readDraftPermissions(draft, &parsed, error) ||
        !readDraftActions(encodedActions, &parsed, error)) {
        return false;
    }
    *result = std::move(parsed);
    return true;
}

bool AutomationEngine::validateAutomationDraft(const QVariantMap& draft,
                                               const QStringList& encodedActions) {
    DraftConfig parsed;
    QString error;
    if (!readDraft(draft, encodedActions, &parsed, &error)) {
        setSaveError(error);
        return false;
    }
    Automation candidate;
    candidate.trigger = parsed.trigger;
    candidate.triggerPath = parsed.triggerPath;
    candidate.triggerIntervalMs = parsed.triggerIntervalMs;
    candidate.variables = parsed.variables;
    candidate.conditions = parsed.conditions;
    candidate.actions = parsed.actions;
    if (!validTriggerConfig(candidate, &error) ||
        (parsed.hasConditions && !validConditionReferences(candidate, &error))) {
        setSaveError(error);
        return false;
    }
    setSaveError({});
    return true;
}

bool AutomationEngine::draftActionsDiffer(const QList<AutomationAction>& lhs,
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
}

void AutomationEngine::mergeDraftActions(const Automation& previous, bool isNew,
                                         DraftConfig* parsed) {
    for (qsizetype index = 0; index < parsed->actions.size(); ++index) {
        if ((index >= parsed->actionHasExtras.size() || !parsed->actionHasExtras.at(index)) &&
            index < previous.actions.size()) {
            // Legacy channel (type|target|delay): keep the already saved options.
            AutomationAction action = parsed->actions.at(index);
            action.conditions = previous.actions.at(index).conditions;
            action.requiredPermissions = previous.actions.at(index).requiredPermissions;
            action.confirmBeforeRun = previous.actions.at(index).confirmBeforeRun;
            parsed->actions.replace(index, action);
        }
        if (!isNew && index < previous.actions.size()) {
            AutomationAction action = parsed->actions.at(index);
            action.id = previous.actions.at(index).id;
            parsed->actions.replace(index, action);
        }
    }
}

// reason: complex validation/dispatch flow; extracted helpers would obscure behavior
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
// extracted helpers would obscure behavior
void AutomationEngine::applyDraftConfig(const DraftConfig& parsed, bool isNew,
                                        Automation* automation, const Automation& previous) {
    automation->name = parsed.name.trimmed();
    automation->trigger = parsed.trigger;
    automation->actions = parsed.actions;
    bool configChanged = !isNew && (previous.trigger != automation->trigger ||
                                    draftActionsDiffer(previous.actions, automation->actions));
    if (parsed.hasVariables) {
        automation->variables = parsed.variables;
        for (AutomationVariable& variable : automation->variables) {
            if (variable.id.isEmpty()) {
                variable.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
            }
        }
        configChanged = configChanged || variablesDiffer(previous.variables, automation->variables);
    }
    if (parsed.hasConditions) {
        automation->conditions = parsed.conditions;
        for (AutomationCondition& condition : automation->conditions) {
            if (condition.id.isEmpty()) {
                condition.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
            }
        }
        configChanged =
            configChanged || conditionsDiffer(previous.conditions, automation->conditions);
    }
    if (parsed.hasPermissions) {
        configChanged = configChanged || previous.grantedPermissions != parsed.grantedPermissions ||
                        previous.permissionsVersion != automation->permissionsVersion;
        automation->grantedPermissions = parsed.grantedPermissions;
        automation->permissionsVersion = 1;
    }
    if (parsed.hasTriggerPath) {
        configChanged = configChanged || previous.triggerPath != parsed.triggerPath;
        automation->triggerPath = parsed.triggerPath;
    }
    if (parsed.hasInterval) {
        configChanged = configChanged || previous.triggerIntervalMs != parsed.triggerIntervalMs;
        automation->triggerIntervalMs = parsed.triggerIntervalMs;
    }
    if (isNew) {
        configChanged = false; // comparisons with an empty record are not a change.
    }
    if (configChanged) {
        ++automation->consentRevision;
        // A configuration change always revokes: only a later save, with no changes,
        // can grant consent again for the new revision.
        automation->consentGiven = false;
        automation->consentRevisionAtGrant = -1;
    } else if (parsed.hasConsent) {
        automation->consentGiven = parsed.consentGiven;
        automation->consentRevisionAtGrant =
            parsed.consentGiven && needsConsent(triggerKindOf(automation->trigger))
                ? static_cast<qint64>(automation->consentRevision)
                : -1;
    }
}

// reason: output pointers have distinct semantic roles
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
QString AutomationEngine::saveAutomationDraft(const QString& workspaceId, const QString& id,
                                              const QVariantMap& draft,
                                              const QStringList& encodedActions) {
    if (m_repository == nullptr || workspaceId.trimmed().isEmpty()) {
        setSaveError(QStringLiteral("Context or data service unavailable."));
        return {};
    }
    DraftConfig parsed;
    QString error;
    if (!readDraft(draft, encodedActions, &parsed, &error)) {
        setSaveError(error);
        return {};
    }

    Automation automation;
    Automation previous;
    const bool isNew = id.isEmpty();
    if (isNew) {
        automation.id = createId();
        automation.permissionsVersion = 1;
    } else {
        const QList<Automation> stored = m_repository->automations(workspaceId);
        const auto found = std::find_if(stored.cbegin(), stored.cend(),
                                        [&id](const Automation& item) { return item.id == id; });
        if (found == stored.cend()) {
            setSaveError(QStringLiteral("The specified automation no longer exists."));
            return {};
        }
        automation = *found;
        previous = automation;
    }
    mergeDraftActions(previous, isNew, &parsed);

    automation.workspaceId = workspaceId; // The client never chooses the write context.
    if (isNew) {
        automation.permissionsVersion = 1;
    }
    applyDraftConfig(parsed, isNew, &automation, previous);

    if ((parsed.hasTriggerPath || parsed.hasInterval || parsed.hasConsent) &&
        !validTriggerConfig(automation, &error)) {
        setSaveError(error);
        return {};
    }
    if (parsed.hasConditions && !validConditionReferences(automation, &error)) {
        setSaveError(error);
        return {};
    }
    if (!m_repository->saveAutomation(automation, &error)) {
        setSaveError(error.isEmpty() ? QStringLiteral("Could not save the automation.") : error);
        return {};
    }
    setSaveError({});
    return automation.id;
}

QString AutomationEngine::saveAutomation(const QString& workspaceId, const QString& id,
                                         const QString& name, const QString& trigger,
                                         const QStringList& encodedActions) {
    return saveAutomationDraft(
        workspaceId, id,
        QVariantMap{{QStringLiteral("name"), name}, {QStringLiteral("trigger"), trigger}},
        encodedActions);
}

// reason: Q_INVOKABLE; parameters have distinct semantic roles
// NOLINTNEXTLINE(readability-convert-member-functions-to-static)
QStringList AutomationEngine::previewDraft(const QStringList& encodedActions,
                                           const QString& trigger, bool consentGiven) const {
    QStringList lines;
    if (needsConsent(triggerKindOf(trigger)) && !consentGiven) {
        lines.append(QStringLiteral("Refused: this trigger requires explicit consent."));
    }
    QStringList errors;
    const QList<AutomationAction> actions = decodeActions(encodedActions, &errors);
    for (const QString& error : errors) {
        lines.append(error);
    }
    for (const AutomationAction& action : actions) {
        if (action.type == QStringLiteral("delay")) {
            lines.append(QStringLiteral("Delay: %1 ms").arg(action.delayMs));
        } else if (action.type == QStringLiteral("launch") ||
                   action.type == QStringLiteral("openUrl") ||
                   action.type == QStringLiteral("setDesktop")) {
            lines.append(QStringLiteral("%1: %2").arg(action.type, action.target));
        } else {
            lines.append(QStringLiteral("Unknown action: %1").arg(action.type));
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
        qCWarning(automationEngine) << "Error reading automations:" << error;
        return result;
    }
    for (const Automation& automation : automations) {
        QVariantList actions;
        for (const AutomationAction& action : automation.actions) {
            actions.append(QVariantMap{
                {QStringLiteral("type"), action.type},
                {QStringLiteral("target"), action.target},
                {QStringLiteral("delayMs"), action.delayMs},
                {QStringLiteral("conditions"), action.conditions},
                {QStringLiteral("requiredPermissions"), action.requiredPermissions},
                {QStringLiteral("confirmBeforeRun"), action.confirmBeforeRun},
            });
        }
        QVariantList variables;
        for (const AutomationVariable& variable : automation.variables) {
            variables.append(QVariantMap{
                {QStringLiteral("id"), variable.id},
                {QStringLiteral("name"), variable.name},
                {QStringLiteral("kind"), automationVariableKindName(variable.kind)},
                {QStringLiteral("value"), variable.value},
            });
        }
        QVariantList conditions;
        for (const AutomationCondition& condition : automation.conditions) {
            conditions.append(QVariantMap{
                {QStringLiteral("id"), condition.id},
                {QStringLiteral("variableName"), condition.variableName},
                {QStringLiteral("op"), automationConditionOpName(condition.op)},
                {QStringLiteral("value"), condition.value},
            });
        }
        result.append(QVariantMap{
            {QStringLiteral("id"), automation.id},
            {QStringLiteral("name"), automation.name},
            {QStringLiteral("trigger"), automation.trigger},
            {QStringLiteral("enabled"), automation.enabled},
            {QStringLiteral("triggerPath"), automation.triggerPath},
            {QStringLiteral("triggerIntervalMs"), automation.triggerIntervalMs},
            {QStringLiteral("consentGiven"), automation.consentGiven},
            {QStringLiteral("consentRevision"), static_cast<qint64>(automation.consentRevision)},
            {QStringLiteral("consentRevisionAtGrant"), automation.consentRevisionAtGrant},
            {QStringLiteral("grantedPermissions"), automation.grantedPermissions},
            {QStringLiteral("variables"), variables},
            {QStringLiteral("conditions"), conditions},
            {QStringLiteral("actions"), actions},
        });
    }
    return result;
}

void AutomationEngine::cancelRun(const QString& runId) {
    cancel(runId);
}

void AutomationEngine::clearError() {
    setSaveError({});
}

// reason: output pointers have distinct semantic roles
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters,readability-convert-member-functions-to-static)
bool AutomationEngine::consentValid(const QString& workspaceId, const QString& automationId) const {
    if (m_repository == nullptr) {
        return false;
    }
    QString error;
    const QList<Automation> automations = m_repository->automations(workspaceId, &error);
    if (!error.isEmpty()) {
        return false;
    }
    const auto found =
        std::find_if(automations.cbegin(), automations.cend(),
                     [&automationId](const Automation& item) { return item.id == automationId; });
    return found != automations.cend() && found->consentGiven &&
           found->consentRevisionAtGrant == static_cast<qint64>(found->consentRevision);
}

bool AutomationEngine::validVariable(const AutomationVariable& variable, QString* error) {
    if (!validPlaceholderName(variable.name) || !safeVariableText(variable.value)) {
        *error = QStringLiteral("invalid variable: %1").arg(variable.name);
        return false;
    }
    switch (variable.kind) {
    case AutomationVariableKind::Text:
        return true;
    case AutomationVariableKind::Number: {
        bool ok = false;
        const double value = variable.value.toDouble(&ok);
        if (!ok || !std::isfinite(value)) {
            *error = QStringLiteral("invalid Number variable: %1").arg(variable.name);
            return false;
        }
        return true;
    }
    case AutomationVariableKind::Path:
        if (!AutomationPathGuard::insideAllowedRoots(variable.value)) {
            *error = QStringLiteral("Path variable outside allowed roots: %1").arg(variable.name);
            return false;
        }
        return true;
    }
    return false;
}

// reason: output pointers have distinct semantic roles
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
// roles)
// reason: output pointers have distinct semantic roles
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
// roles
bool AutomationEngine::resolveVariables(const QString& input,
                                        const QList<AutomationVariable>& variables,
                                        const EngineState& state, QString* output, QString* error) {
    if (!safeInputText(input)) {
        *error = QStringLiteral("invalid target");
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
            *error = QStringLiteral("malformed variable");
            return false;
        }
        const qsizetype end = input.indexOf(u'}', index + 2);
        if (end < 0) {
            *error = QStringLiteral("malformed variable");
            return false;
        }
        const QString name = input.mid(index + 2, end - index - 2);
        if (name.startsWith(QStringLiteral("lc."))) {
            bool found = false;
            const QString value = reservedValue(name, state, &found);
            if (!found) {
                *error = QStringLiteral("unknown reserved variable: %1").arg(name);
                return false;
            }
            result.append(value);
        } else {
            if (!validPlaceholderName(name)) {
                *error = QStringLiteral("malformed variable");
                return false;
            }
            const auto found =
                std::find_if(variables.cbegin(), variables.cend(),
                             [&name](const AutomationVariable& item) { return item.name == name; });
            if (found == variables.cend()) {
                *error = QStringLiteral("undefined variable: %1").arg(name);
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
        *error = QStringLiteral("invalid resolved value");
        return false;
    }
    *output = std::move(result);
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
            *error = QStringLiteral("undefined condition: %1").arg(id);
            return false;
        }
        const AutomationCondition& condition = *found;
        QString actual;
        if (condition.variableName.startsWith(QStringLiteral("lc."))) {
            bool reserved = false;
            actual = reservedValue(condition.variableName, state, &reserved);
            if (!reserved) {
                *error =
                    QStringLiteral("unknown reserved variable: %1").arg(condition.variableName);
                return false;
            }
        } else {
            const auto variable =
                std::find_if(automation.variables.cbegin(), automation.variables.cend(),
                             [&condition](const AutomationVariable& item) {
                                 return item.name == condition.variableName;
                             });
            if (variable == automation.variables.cend()) {
                *error = QStringLiteral("undefined variable: %1").arg(condition.variableName);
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
    // Version 0 preserves migrated automations; in version 1 an empty list does not require
    // no permission at all, and each required name must be in grantedPermissions.
    if (automation.permissionsVersion == 0) {
        return true;
    }
    return std::ranges::all_of(action.requiredPermissions, [&](const QString& permission) {
        if (!automationPermissionFromName(permission).has_value()) {
            *error = QStringLiteral("unknown permission: %1").arg(permission);
            return false;
        }
        if (!automation.grantedPermissions.contains(permission)) {
            *error = QStringLiteral("permission denied: %1").arg(permission);
            return false;
        }
        return true;
    });
}

// reason: complex validation/dispatch flow; extracted helpers would obscure behavior
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
// extracted helpers would obscure behavior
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
        recordStep(runId, QStringLiteral("Failed: %1").arg(error), true);
        continueAfter(runId, 0);
        return;
    }
    bool allowed = false;
    if (!evaluateConditions(action.conditions, pending.automation, pending.state, &allowed,
                            &error)) {
        recordStep(runId, QStringLiteral("Failed: %1").arg(error), true);
        continueAfter(runId, 0);
        return;
    }
    if (!allowed) {
        recordStep(runId, QStringLiteral("action skipped: condition"), false);
        continueAfter(runId, 0);
        return;
    }

    QString target = action.target;
    if (action.type != QStringLiteral("delay")) {
        if (!resolveVariables(action.target, pending.automation.variables, pending.state, &target,
                              &error)) {
            recordStep(runId, QStringLiteral("Failed: %1").arg(error), true);
            continueAfter(runId, 0);
            return;
        }
        if (!safeTarget(target)) {
            recordStep(runId, QStringLiteral("Failed: invalid target after substitution."), true);
            continueAfter(runId, 0);
            return;
        }
    }
    // setDesktop already always requires its own confirmation: do not ask twice.
    if (action.confirmBeforeRun && action.type != QStringLiteral("setDesktop")) {
        const QString description = QStringLiteral("Run %1: %2?").arg(action.type, target);
        if (!m_confirmation || !m_confirmation(description)) {
            recordStep(runId, QStringLiteral("Failed: action without confirmation."), true);
            continueAfter(runId, 0);
            return;
        }
    }

    if (action.type == QStringLiteral("delay")) {
        if (action.delayMs < 0 || action.delayMs > kMaxAutomationDelayMs) {
            recordStep(runId, QStringLiteral("Failed: delay is outside the allowed range."), true);
            continueAfter(runId, 0);
            return;
        }
        recordStep(runId, QStringLiteral("delay: %1 ms").arg(action.delayMs), false);
        continueAfter(runId, action.delayMs);
        return;
    }
    if (action.type == QStringLiteral("launch")) {
        if (m_launcher == nullptr) {
            recordStep(runId, QStringLiteral("Failed: no launch backend."), true);
        } else {
            LaunchEntry entry;
            entry.workspaceId = pending.automation.workspaceId;
            entry.desktopId = target;
            entry.type = QStringLiteral("application");
            QPointer<AutomationEngine> guard(this);
            m_launcher->launch(entry, [guard, runId, target](const LaunchResult& result) {
                if (!guard) {
                    return;
                }
                const bool failed = result.status != LaunchStatus::Launched;
                guard->recordStep(
                    runId,
                    QStringLiteral("%1: %2 — %3")
                        .arg(failed ? QStringLiteral("Failed") : QStringLiteral("launch"), target,
                             result.message),
                    failed);
                guard->continueAfter(runId, 0);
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
            recordStep(runId, QStringLiteral("Failed: unsupported or invalid URL."), true);
        } else {
            const bool opened = QDesktopServices::openUrl(url);
            recordStep(runId,
                       opened ? QStringLiteral("openUrl: %1").arg(target)
                              : QStringLiteral("Failed: could not open the URL."),
                       !opened);
        }
        continueAfter(runId, 0);
        return;
    }
    if (action.type == QStringLiteral("setDesktop")) {
        const QString description = QStringLiteral("Switch virtual desktop to %1?").arg(target);
        if (!m_confirmation || !m_confirmation(description)) {
            recordStep(runId, QStringLiteral("Failed: setDesktop without confirmation."), true);
        } else {
            recordStep(runId,
                       QStringLiteral("Failed: virtual desktop switch unavailable (requested: %1).")
                           .arg(target),
                       true);
        }
        continueAfter(runId, 0);
        return;
    }
    recordStep(runId, QStringLiteral("Failed: unknown action '%1'.").arg(action.type), true);
    continueAfter(runId, 0);
}

void AutomationEngine::continueAfter(const QString& runId, int delayMs) {
    QTimer::singleShot(delayMs, this, [this, runId] { executeNext(runId); });
}

// reason: output pointers have distinct semantic roles
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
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

// reason: output pointers have distinct semantic roles
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
void AutomationEngine::finish(const QString& runId, const QString& status, const QString& logLine) {
    if (!m_pending.contains(runId)) {
        return;
    }
    const PendingRun pending = m_pending.take(runId);
    AutomationRun run = pending.run;
    run.sourceWorkspaceId = pending.sourceWorkspaceId;
    run.sourceAutomationId = pending.sourceAutomationId;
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
            qCWarning(automationEngine) << "Error saving history:" << error;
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

namespace {

void appendDecodeError(QStringList* errors, const QString& message) {
    if (errors != nullptr) {
        errors->append(message);
    }
}

void parseDelayPart(const QStringList& parts, AutomationAction* action, QStringList* errors) {
    if (parts.size() <= 2) {
        return;
    }
    bool ok = false;
    action->delayMs = parts.at(2).toInt(&ok);
    if (!ok) {
        appendDecodeError(errors, QStringLiteral("Invalid delay: %1").arg(parts.at(2)));
        action->delayMs = 0;
    }
}

void parseConditionIds(const QString& raw, AutomationAction* action) {
    const QStringList ids = raw.split(u',', Qt::SkipEmptyParts);
    for (const QString& item : ids) {
        if (!item.trimmed().isEmpty()) {
            action->conditions.append(item.trimmed());
        }
    }
}

void parsePermissions(const QString& raw, AutomationAction* action, QStringList* errors) {
    const QStringList permissions = raw.split(u',', Qt::SkipEmptyParts);
    for (const QString& item : permissions) {
        const QString name = item.trimmed();
        if (!automationPermissionFromName(name).has_value()) {
            appendDecodeError(errors, QStringLiteral("Unknown permission: %1").arg(name));
        } else {
            action->requiredPermissions.append(name);
        }
    }
}

void parseConfirmFlag(const QString& raw, AutomationAction* action, QStringList* errors) {
    const QString flag = raw.trimmed();
    if (flag == QStringLiteral("1") ||
        flag.compare(QStringLiteral("true"), Qt::CaseInsensitive) == 0) {
        action->confirmBeforeRun = true;
        return;
    }
    if (flag != QStringLiteral("0") &&
        flag.compare(QStringLiteral("false"), Qt::CaseInsensitive) != 0) {
        appendDecodeError(errors, QStringLiteral("Invalid confirmation: %1").arg(flag));
    }
}

void parseExtrasPart(const QStringList& parts, const QString& encoded, AutomationAction* action,
                     QStringList* errors) {
    if (parts.size() <= 3) {
        return;
    }
    if (parts.size() != 6) {
        appendDecodeError(errors, QStringLiteral("Invalid action: %1").arg(encoded));
        return;
    }
    parseConditionIds(parts.at(3), action);
    parsePermissions(parts.at(4), action, errors);
    parseConfirmFlag(parts.at(5), action, errors);
}

} // namespace

QList<AutomationAction> AutomationEngine::decodeActions(const QStringList& encodedActions,
                                                        QStringList* errors,
                                                        QList<bool>* hasExtras) {
    QList<AutomationAction> actions;
    for (const QString& encoded : encodedActions) {
        const QStringList parts = encoded.split(u'|');
        if (parts.size() < 2 || parts.size() > 6 || parts.at(0).trimmed().isEmpty()) {
            appendDecodeError(errors, QStringLiteral("Invalid action: %1").arg(encoded));
            continue;
        }
        AutomationAction action;
        action.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        action.type = parts.at(0).trimmed();
        action.target = parts.at(1);
        parseDelayPart(parts, &action, errors);
        parseExtrasPart(parts, encoded, &action, errors);
        if (hasExtras != nullptr) {
            hasExtras->append(parts.size() == 6);
        }
        actions.append(action);
    }
    return actions;
}
