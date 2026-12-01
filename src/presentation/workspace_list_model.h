#pragma once

#include "domain/workspace.h"
#include "infrastructure/workspace_repository.h"

#include <QAbstractListModel>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

class WorkspaceListModel final : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY totalCountChanged)
    Q_PROPERTY(
        QVariantList favoriteWorkspaces READ favoriteWorkspaces NOTIFY favoriteWorkspacesChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)
    Q_PROPERTY(bool showArchived READ showArchived WRITE setShowArchived NOTIFY showArchivedChanged)

  public:
    enum Role {
        WorkspaceIdRole = Qt::UserRole + 1,
        NameRole,
        DescriptionRole,
        CreatedAtRole,
        IconNameRole,
        AccentColorRole,
        TagsRole,
        FavoriteRole,
        ArchivedRole,
        SortOrderRole
    };
    Q_ENUM(Role)

    explicit WorkspaceListModel(WorkspaceRepository* repository, QObject* parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index,
                                int role = Qt::DisplayRole) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] int count() const;
    [[nodiscard]] int totalCount() const;
    [[nodiscard]] QVariantList favoriteWorkspaces() const;
    [[nodiscard]] QString errorMessage() const;
    [[nodiscard]] QString statusMessage() const;
    [[nodiscard]] bool showArchived() const;
    void setShowArchived(bool showArchived);

    Q_INVOKABLE bool createWorkspace(const QString& name, const QString& description);
    Q_INVOKABLE bool updateWorkspace(const QString& id, const QString& name,
                                     const QString& description, const QStringList& tags,
                                     const QString& iconName, const QString& accentColor);
    Q_INVOKABLE bool duplicateWorkspace(const QString& id);
    Q_INVOKABLE bool removeWorkspace(const QString& id);
    Q_INVOKABLE bool archiveWorkspace(const QString& id, bool archived);
    Q_INVOKABLE bool toggleFavorite(const QString& id);
    Q_INVOKABLE bool moveWorkspace(const QString& id, int direction);
    Q_INVOKABLE QVariantList launchEntries(const QString& workspaceId);
    Q_INVOKABLE bool addLaunchEntry(const QString& workspaceId, const QString& desktopId,
                                    const QString& path, const QStringList& arguments,
                                    const QString& workingDirectory, const QString& type,
                                    int sortOrder);
    Q_INVOKABLE bool updateLaunchEntry(const QString& id, const QString& desktopId,
                                       const QString& path, const QStringList& arguments,
                                       const QString& workingDirectory, const QString& type,
                                       int sortOrder);
    Q_INVOKABLE bool removeLaunchEntry(const QString& id);
    Q_INVOKABLE QVariantList profiles(const QString& workspaceId);
    Q_INVOKABLE bool saveProfile(const QString& workspaceId, const QVariantMap& value);
    Q_INVOKABLE bool removeProfile(const QString& workspaceId, const QString& id);
    Q_INVOKABLE QVariantList userRules(const QString& workspaceId);
    Q_INVOKABLE bool saveUserRule(const QString& workspaceId, const QVariantMap& value);
    Q_INVOKABLE bool removeUserRule(const QString& workspaceId, const QString& id);
    Q_INVOKABLE bool validateLayoutDraft(const QVariantList& profiles,
                                         const QVariantList& userRules);
    Q_INVOKABLE bool saveLayoutDraft(const QString& workspaceId, const QVariantList& profiles,
                                     const QVariantList& userRules);
    Q_INVOKABLE void setSearchFilter(const QString& text);
    Q_INVOKABLE bool containsWorkspace(const QString& id) const;
    Q_INVOKABLE QVariantMap workspaceInfo(const QString& id) const;
    Q_INVOKABLE bool exportWorkspaceToFile(const QString& id, const QUrl& fileUrl);
    Q_INVOKABLE bool importWorkspaceFromFile(const QUrl& fileUrl);
    Q_INVOKABLE void clearError();

  Q_SIGNALS:
    void countChanged();
    void totalCountChanged();
    void favoriteWorkspacesChanged();
    void errorMessageChanged();
    void statusMessageChanged();
    void showArchivedChanged();

  private:
    [[nodiscard]] qsizetype rowOf(const QString& id) const;
    void refresh();
    void setErrorMessage(const QString& message);
    void setStatusMessage(const QString& message);

    WorkspaceRepository* m_repository = nullptr;
    QList<Workspace> m_workspaces;
    QHash<QString, Workspace> m_allWorkspaces;
    int m_totalCount = 0;
    QVariantList m_favoriteWorkspaces;
    QString m_searchFilter;
    bool m_showArchived = false;
    QString m_errorMessage;
    QString m_statusMessage;
};
