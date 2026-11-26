#pragma once

#include "database.h"
#include "domain/workspace.h"

#include <QList>
#include <QString>

#include <optional>

class WorkspaceRepository final {
public:
    explicit WorkspaceRepository(QString databasePath);
    explicit WorkspaceRepository(Database* database);
    ~WorkspaceRepository();

    WorkspaceRepository(const WorkspaceRepository&) = delete;
    WorkspaceRepository& operator=(const WorkspaceRepository&) = delete;

    bool initialize(QString* error = nullptr);
    [[nodiscard]] QList<Workspace> listAll(QString* error = nullptr) const;
    [[nodiscard]] QList<Workspace> listAll(bool includeArchived, QString* error = nullptr) const;
    [[nodiscard]] QList<Workspace> search(const QString& text, bool includeArchived = false,
                                          QString* error = nullptr) const;
    [[nodiscard]] std::optional<Workspace> create(
        const QString& name,
        const QString& description,
        QString* error = nullptr
    );
    bool update(const Workspace& workspace, QString* error = nullptr);
    [[nodiscard]] std::optional<Workspace> duplicate(const QString& id, QString* error = nullptr);
    bool setArchived(const QString& id, bool archived, QString* error = nullptr);
    bool setFavorite(const QString& id, bool favorite, QString* error = nullptr);
    bool reorder(const QStringList& ids, QString* error = nullptr);
    bool remove(const QString& id, QString* error = nullptr);

private:
  [[nodiscard]] QList<Workspace> readWorkspaces(bool includeArchived, QString* error) const;
  bool insertWorkspace(const Workspace& workspace, QString* error) const;
  bool setFlag(const QString& id, const QString& column, bool value, QString* error);
  void setError(QString* target, const QString& message) const;

  Database* m_database = nullptr;
  bool m_ownedDatabase = false;
  bool m_initialized = false;
};
