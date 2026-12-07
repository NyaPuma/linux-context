#pragma once

#include "domain/automation.h"
#include "domain/ports/application_launcher.h"
#include "infrastructure/automation_repository.h"
#include "infrastructure/workspace_repository.h"

#include <QHash>
#include <QObject>
#include <QPair>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <functional>

// Read state exposed to conditions as lc.lastRunStatus / lc.lastActionIndex.
struct EngineState final {
    QString lastRunStatus;
    qsizetype lastActionIndex = -1;
};

class AutomationEngine final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    Q_PROPERTY(QVariantList runHistory READ runHistory NOTIFY historyChanged)
    Q_PROPERTY(QStringList currentLog READ currentLog NOTIFY currentLogChanged)
    Q_PROPERTY(QString saveError READ saveError NOTIFY saveErrorChanged)

  public:
    using Callback = std::function<void(const AutomationRun&)>;

    explicit AutomationEngine(WorkspaceRepository* repository, ApplicationLauncher* launcher,
                              AutomationRepository* history, QObject* parent = nullptr);

    [[nodiscard]] QString run(const Automation& automation, Callback callback = {},
                              bool consentGiven = false);
    // Entry point for automatic triggers: re-entry and cooldown by stable key.
    [[nodiscard]] QString run(const Automation& automation, const QString& guardKey,
                              Callback callback = {}, bool consentGiven = false);
    Q_INVOKABLE QString repeat(const QString& runId);
    [[nodiscard]] EngineState engineState() const;
    [[nodiscard]] static TriggerKind triggerKindOf(const QString& trigger);
    void setCooldownMs(int cooldownMs);
    void cancel(const QString& runId);
    [[nodiscard]] QList<AutomationRun> history() const;
    [[nodiscard]] bool running() const;
    [[nodiscard]] QStringList currentLog() const;
    [[nodiscard]] QVariantList runHistory() const;
    [[nodiscard]] QString saveError() const;
    void setConfirmationCallback(std::function<bool(const QString&)> callback);
    void setSaveError(const QString& message);

    Q_INVOKABLE QString createId() const;
    Q_INVOKABLE bool triggerRequiresConsent(const QString& trigger) const;
    Q_INVOKABLE bool validateAutomationDraft(const QVariantMap& draft,
                                             const QStringList& encodedActions);
    Q_INVOKABLE QString saveAutomationDraft(const QString& workspaceId, const QString& id,
                                            const QVariantMap& draft,
                                            const QStringList& encodedActions);
    QString runDraft(const QString& workspaceId, const QString& name, const QString& trigger,
                     const QStringList& encodedActions, bool consentGiven);
    Q_INVOKABLE QString runDraft(const QString& workspaceId, const QString& name,
                                 const QString& trigger, const QStringList& encodedActions,
                                 bool consentGiven, const QString& draftId);
    Q_INVOKABLE QString runSaved(const QString& workspaceId, const QString& automationId,
                                 bool consentGiven);
    Q_INVOKABLE QString saveAutomation(const QString& workspaceId, const QString& id,
                                       const QString& name, const QString& trigger,
                                       const QStringList& encodedActions);
    Q_INVOKABLE QStringList previewDraft(const QStringList& encodedActions, const QString& trigger,
                                         bool consentGiven) const;
    Q_INVOKABLE QVariantList savedAutomations(const QString& workspaceId) const;
    Q_INVOKABLE void cancelRun(const QString& runId);
    Q_INVOKABLE void clearError();
    Q_INVOKABLE bool consentValid(const QString& workspaceId, const QString& automationId) const;

  Q_SIGNALS:
    void runFinished(const AutomationRun& run);
    void historyChanged();
    void runningChanged();
    void currentLogChanged();
    void saveErrorChanged();

  private:
    struct PendingRun final {
        Automation automation;
        AutomationRun run;
        QString sourceWorkspaceId;
        QString sourceAutomationId;
        Callback callback;
        EngineState state;
        int index = 0;
        bool failed = false;
    };

    // Fields missing from the map mean "preserve" on edit; present fields are validated.
    struct DraftConfig final {
        QString name;
        QString trigger;
        QString triggerPath;
        int triggerIntervalMs = 0;
        bool consentGiven = false;
        QList<AutomationVariable> variables;
        QList<AutomationCondition> conditions;
        QStringList grantedPermissions;
        QList<AutomationAction> actions;
        QList<bool> actionHasExtras;
        bool hasTriggerPath = false;
        bool hasInterval = false;
        bool hasConsent = false;
        bool hasVariables = false;
        bool hasConditions = false;
        bool hasPermissions = false;
    };

    QString createPending(const Automation& automation, const QString& key, Callback callback,
                          bool consentGiven, bool countAsStart);
    QString refuseRun(const Automation& automation, const QString& key, const QString& reason,
                      Callback callback = {}, bool consentGiven = false);
    [[nodiscard]] bool canStart(const QString& key, QString* reason);
    [[nodiscard]] bool resolveRepeatSource(const QString& runId, QString* sourceWorkspaceId,
                                           QString* sourceAutomationId, QString* key);
    [[nodiscard]] bool loadRepeatAutomation(const QString& runId, const QString& sourceWorkspaceId,
                                            const QString& sourceAutomationId,
                                            Automation* automation);
    void executeNext(const QString& runId);
    void continueAfter(const QString& runId, int delayMs);
    void recordStep(const QString& runId, const QString& line, bool failed);
    void finish(const QString& runId, const QString& status, const QString& logLine = {});
    [[nodiscard]] static bool safeTarget(const QString& target);
    [[nodiscard]] static bool validVariable(const AutomationVariable& variable, QString* error);
    [[nodiscard]] static bool resolveVariables(const QString& input,
                                               const QList<AutomationVariable>& variables,
                                               const EngineState& state, QString* output,
                                               QString* error);
    [[nodiscard]] static bool evaluateConditions(const QList<QString>& ids,
                                                 const Automation& automation,
                                                 const EngineState& state, bool* allowed,
                                                 QString* error);
    [[nodiscard]] static bool permissionsAllowed(const Automation& automation,
                                                 const AutomationAction& action, QString* error);
    [[nodiscard]] static bool needsConsent(TriggerKind kind);
    static QList<AutomationAction> decodeActions(const QStringList& encodedActions,
                                                 QStringList* errors,
                                                 QList<bool>* hasExtras = nullptr);
    [[nodiscard]] static bool readDraft(const QVariantMap& draft, const QStringList& encodedActions,
                                        DraftConfig* result, QString* error);
    static bool readDraftVariables(const QVariantMap& draft, DraftConfig* parsed, QString* error);
    static bool readDraftConditions(const QVariantMap& draft, DraftConfig* parsed, QString* error);
    static bool readDraftPermissions(const QVariantMap& draft, DraftConfig* parsed, QString* error);
    static bool readDraftActions(const QStringList& encodedActions, DraftConfig* parsed,
                                 QString* error);
    static void mergeDraftActions(const Automation& previous, bool isNew, DraftConfig* parsed);
    static bool draftActionsDiffer(const QList<AutomationAction>& lhs,
                                   const QList<AutomationAction>& rhs);
    static void applyDraftConfig(const DraftConfig& parsed, bool isNew, Automation* automation,
                                 const Automation& previous);
    [[nodiscard]] static bool validTriggerConfig(const Automation& automation, QString* error);
    [[nodiscard]] static bool validConditionReferences(const Automation& automation,
                                                       QString* error);

    WorkspaceRepository* m_repository = nullptr;
    ApplicationLauncher* m_launcher = nullptr;
    AutomationRepository* m_history = nullptr;
    QHash<QString, PendingRun> m_pending;
    QList<AutomationRun> m_runs;
    QHash<QString, QPair<Automation, bool>> m_runSources;
    QHash<QString, QString> m_keyByRunId;
    QHash<QString, qint64> m_lastStartByKey;
    QString m_currentRunId;
    QString m_saveError;
    int m_cooldownMs = 5000;
    std::function<bool(const QString&)> m_confirmation;
};
