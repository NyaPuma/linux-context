#pragma once

#include "domain/workspace.h"

#include <QList>
#include <QSqlDatabase>
#include <QString>

#include <optional>

class WorkspaceRepository final {
public:
    explicit WorkspaceRepository(QString databasePath);
    ~WorkspaceRepository();

    WorkspaceRepository(const WorkspaceRepository&) = delete;
    WorkspaceRepository& operator=(const WorkspaceRepository&) = delete;

    bool initialize(QString* error = nullptr);
    [[nodiscard]] QList<Workspace> listAll(QString* error = nullptr) const;
    [[nodiscard]] std::optional<Workspace> create(
        const QString& name,
        const QString& description,
        QString* error = nullptr
    );
    bool remove(const QString& id, QString* error = nullptr);

private:
    void setError(QString* target, const QString& message) const;

    QString m_databasePath;
    QString m_connectionName;
    QSqlDatabase m_database;
    bool m_initialized = false;
    bool m_connectionRegistered = false;
};
