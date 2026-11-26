#include "workspace_list_model.h"

#include <algorithm>
#include <iterator>

WorkspaceListModel::WorkspaceListModel(WorkspaceRepository* repository, QObject* parent)
    : QAbstractListModel(parent)
    , m_repository(repository)
{
    QString error;
    m_workspaces = m_repository->listAll(&error);
    setErrorMessage(error);
}

int WorkspaceListModel::rowCount(const QModelIndex& parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return static_cast<int>(m_workspaces.size());
}

QVariant WorkspaceListModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_workspaces.size()) {
        return {};
    }

    const Workspace& workspace = m_workspaces.at(index.row());
    switch (role) {
    case WorkspaceIdRole:
        return workspace.id;
    case NameRole:
        return workspace.name;
    case DescriptionRole:
        return workspace.description;
    case CreatedAtRole:
        return workspace.createdAt;
    default:
        return {};
    }
}

QHash<int, QByteArray> WorkspaceListModel::roleNames() const
{
    return {
        {WorkspaceIdRole, "workspaceId"},
        {NameRole, "name"},
        {DescriptionRole, "description"},
        {CreatedAtRole, "createdAt"}
    };
}

int WorkspaceListModel::count() const
{
    return static_cast<int>(m_workspaces.size());
}

QString WorkspaceListModel::errorMessage() const
{
    return m_errorMessage;
}

bool WorkspaceListModel::createWorkspace(const QString& name, const QString& description)
{
    QString error;
    const auto workspace = m_repository->create(name, description, &error);
    if (!workspace.has_value()) {
        setErrorMessage(error);
        return false;
    }

    const int newRow = static_cast<int>(m_workspaces.size());
    beginInsertRows(QModelIndex(), newRow, newRow);
    m_workspaces.append(*workspace);
    endInsertRows();
    Q_EMIT countChanged();
    setErrorMessage({});
    return true;
}

bool WorkspaceListModel::removeWorkspace(const QString& id)
{
    const auto it = std::find_if(m_workspaces.cbegin(), m_workspaces.cend(), [&id](const Workspace& item) {
        return item.id == id;
    });

    if (it == m_workspaces.cend()) {
        setErrorMessage(QStringLiteral("O contexto indicado não foi encontrado."));
        return false;
    }

    QString error;
    if (!m_repository->remove(id, &error)) {
        setErrorMessage(error);
        return false;
    }

    const int row = static_cast<int>(std::distance(m_workspaces.cbegin(), it));
    beginRemoveRows(QModelIndex(), row, row);
    m_workspaces.removeAt(row);
    endRemoveRows();
    Q_EMIT countChanged();
    setErrorMessage({});
    return true;
}

void WorkspaceListModel::clearError()
{
    setErrorMessage({});
}

void WorkspaceListModel::setErrorMessage(const QString& message)
{
    if (m_errorMessage == message) {
        return;
    }
    m_errorMessage = message;
    Q_EMIT errorMessageChanged();
}
