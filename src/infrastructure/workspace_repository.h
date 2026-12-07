#pragma once

#include "database.h"
#include "domain/automation.h"
#include "domain/launch_entry.h"
#include "domain/layout_profile.h"
#include "domain/user_match_rule.h"
#include "domain/window_layout.h"
#include "domain/workspace.h"

#include <QList>
#include <QString>
#include <optional>

class WorkspaceRepository final {
  public:
    explicit WorkspaceRepository(const QString& databasePath);
    explicit WorkspaceRepository(Database* database);
    ~WorkspaceRepository();

    WorkspaceRepository(const WorkspaceRepository&) = delete;
    WorkspaceRepository& operator=(const WorkspaceRepository&) = delete;

    bool initialize(QString* error = nullptr);
    [[nodiscard]] QList<Workspace> listAll(QString* error = nullptr) const;
    [[nodiscard]] QList<Workspace> listAll(bool includeArchived, QString* error = nullptr) const;
    [[nodiscard]] QList<Workspace> search(const QString& text, bool includeArchived = false,
                                          QString* error = nullptr) const;
    [[nodiscard]] std::optional<Workspace> create(const QString& name, const QString& description,
                                                  QString* error = nullptr);
    bool update(const Workspace& workspace, QString* error = nullptr);
    [[nodiscard]] std::optional<Workspace> duplicate(const QString& id, QString* error = nullptr);
    bool setArchived(const QString& id, bool archived, QString* error = nullptr);
    bool setFavorite(const QString& id, bool favorite, QString* error = nullptr);
    bool reorder(const QStringList& ids, QString* error = nullptr);
    bool remove(const QString& id, QString* error = nullptr);
    bool importWorkspaceData(const Workspace& workspace, const QList<LaunchEntry>& launchEntries,
                             const std::optional<WindowLayout>& windowLayout,
                             const QList<Automation>& automations, QString* error = nullptr);
    bool importWorkspaceData(const Workspace& workspace, const QList<LaunchEntry>& launchEntries,
                             const std::optional<WindowLayout>& windowLayout,
                             const QList<Automation>& automations,
                             const QList<LayoutProfile>& profiles,
                             const QList<UserMatchRule>& userRules, QString* error = nullptr);
    [[nodiscard]] QList<LaunchEntry> launchEntries(const QString& workspaceId,
                                                   QString* error = nullptr) const;
    bool addLaunchEntry(const QString& workspaceId, const LaunchEntry& entry,
                        QString* error = nullptr);
    bool updateLaunchEntry(const LaunchEntry& entry, QString* error = nullptr);
    bool removeLaunchEntry(const QString& id, QString* error = nullptr);
    [[nodiscard]] std::optional<WindowLayout> windowLayout(const QString& workspaceId,
                                                           QString* error = nullptr) const;
    bool saveWindowLayout(const QString& workspaceId, const WindowLayout& layout,
                          QString* error = nullptr);
    bool saveCapturedLayoutAndProfile(const QString& workspaceId, const WindowLayout& layout,
                                      const LayoutProfile& profile, QString* error = nullptr);
    [[nodiscard]] QList<Automation> automations(const QString& workspaceId,
                                                QString* error = nullptr) const;
    bool saveAutomation(const Automation& automation, QString* error = nullptr);
    [[nodiscard]] QList<AutomationVariable> variables(const QString& automationId,
                                                      QString* error = nullptr) const;
    // Returns the saved id (generated when the variable does not carry one).
    [[nodiscard]] QString saveVariable(const QString& automationId,
                                       const AutomationVariable& variable,
                                       QString* error = nullptr);
    bool removeVariable(const QString& automationId, const QString& id, QString* error = nullptr);
    [[nodiscard]] QList<AutomationCondition> conditions(const QString& automationId,
                                                        QString* error = nullptr) const;
    [[nodiscard]] QString saveCondition(const QString& automationId,
                                        const AutomationCondition& condition,
                                        QString* error = nullptr);
    bool removeCondition(const QString& automationId, const QString& id, QString* error = nullptr);
    [[nodiscard]] QList<LayoutProfile> profiles(const QString& workspaceId,
                                                QString* error = nullptr) const;
    bool saveProfile(const LayoutProfile& profile, QString* error = nullptr);
    bool removeProfile(const QString& workspaceId, const QString& id, QString* error = nullptr);
    [[nodiscard]] QList<UserMatchRule> userRules(const QString& workspaceId,
                                                 QString* error = nullptr) const;
    bool saveUserRule(const UserMatchRule& rule, QString* error = nullptr);
    bool removeUserRule(const QString& workspaceId, const QString& id, QString* error = nullptr);
    bool saveLayoutDraft(const QString& workspaceId, const QList<LayoutProfile>& profiles,
                         const QList<UserMatchRule>& rules, QString* error = nullptr);

  private:
    [[nodiscard]] QList<Workspace> readWorkspaces(bool includeArchived, QString* error) const;
    bool insertWorkspace(const Workspace& workspace, QString* error) const;
    bool insertLaunchEntry(const LaunchEntry& entry, const QString& workspaceId,
                           QString* error) const;
    bool insertWindowLayout(const WindowLayout& layout, const QString& workspaceId,
                            QString* error) const;
    bool insertAutomation(const Automation& automation, const QString& workspaceId,
                          QString* error) const;
    bool insertVariable(const QString& automationId, const AutomationVariable& variable,
                        QString* error) const;
    bool insertCondition(const QString& automationId, const AutomationCondition& condition,
                         QString* error) const;
    bool insertProfile(const LayoutProfile& profile, const QString& workspaceId,
                       QString* error) const;
    bool insertUserRule(const UserMatchRule& rule, const QString& workspaceId,
                        QString* error) const;
    bool setFlag(const QString& id, const QString& column, bool value, QString* error);
    static void setError(QString* target, const QString& message);

    Database* m_database = nullptr;
    bool m_ownedDatabase = false;
    bool m_initialized = false;
};
