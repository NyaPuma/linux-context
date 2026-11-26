#pragma once

#include "domain/workspace.h"
#include "infrastructure/workspace_repository.h"

#include <QAbstractListModel>
#include <QHash>
#include <QList>
#include <QString>

class WorkspaceListModel final : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)

public:
    enum Role {
        WorkspaceIdRole = Qt::UserRole + 1,
        NameRole,
        DescriptionRole,
        CreatedAtRole
    };
    Q_ENUM(Role)

    explicit WorkspaceListModel(WorkspaceRepository* repository, QObject* parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] int count() const;
    [[nodiscard]] QString errorMessage() const;

    Q_INVOKABLE bool createWorkspace(const QString& name, const QString& description);
    Q_INVOKABLE bool removeWorkspace(const QString& id);
    Q_INVOKABLE void clearError();

Q_SIGNALS:
    void countChanged();
    void errorMessageChanged();

private:
    void setErrorMessage(const QString& message);

    WorkspaceRepository* m_repository = nullptr;
    QList<Workspace> m_workspaces;
    QString m_errorMessage;
};
