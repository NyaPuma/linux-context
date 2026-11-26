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
    [[nodiscard]] std::optional<Workspace> create(
        const QString& name,
        const QString& description,
        QString* error = nullptr
    );
    bool remove(const QString& id, QString* error = nullptr);

private:
    void setError(QString* target, const QString& message) const;

    Database* m_database = nullptr;
    bool m_ownedDatabase = false;
    bool m_initialized = false;
};
