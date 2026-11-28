#pragma once

#include "domain/automation.h"

#include <QHash>
#include <QList>
#include <QObject>
#include <QSet>
#include <QString>
#include <QVariantList>

class AutomationEngine;
class QFileSystemWatcher;
class QTimer;
class WorkspaceRepository;

// Regista os gatilhos automáticos gravados e mantém os respectivos observadores.
class AutomationTriggerDispatcher final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList registeredTriggers READ registeredTriggers NOTIFY registrationsChanged)

  public:
    explicit AutomationTriggerDispatcher(WorkspaceRepository* repository, AutomationEngine* engine,
                                         QObject* parent = nullptr);
    ~AutomationTriggerDispatcher() override;

    // false reconstrói apenas os observadores: o editor usa-o ao gravar para não relançar
    // SessionStart em todos os workspaces. A inicialização da app chama com true.
    Q_INVOKABLE void registerTriggers(bool fireSessionStart = true);
    [[nodiscard]] QVariantList registeredTriggers() const;
    void shutdown();

  Q_SIGNALS:
    void registrationsChanged();

  private:
    struct Registration final {
        QString id;
        QString workspaceId;
        QString name;
        QString trigger;
        QString status;
    };

    void registerAutomation(const QString& workspaceId, const Automation& automation,
                            bool fireSessionStart);
    void registerFileAppeared(const QString& workspaceId, const Automation& automation);
    void registerTimer(const QString& workspaceId, const Automation& automation);
    void onDirectoryChanged(const QString& automationId);
    void fire(const QString& automationId);
    void addRegistration(const QString& workspaceId, const Automation& automation,
                         const QString& status);
    [[nodiscard]] bool allowedNow(const QString& automationId, Automation* automation) const;

    WorkspaceRepository* m_repository = nullptr;
    AutomationEngine* m_engine = nullptr;
    QHash<QString, QFileSystemWatcher*> m_watchers;
    QHash<QString, QTimer*> m_timers;
    QHash<QString, QString> m_paths;
    QHash<QString, Automation> m_automations;
    QHash<QString, QSet<QString>> m_seenPaths;
    QList<Registration> m_registrations;
};
