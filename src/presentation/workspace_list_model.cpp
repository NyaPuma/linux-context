#include "workspace_list_model.h"

#include <utility>

WorkspaceListModel::WorkspaceListModel(WorkspaceRepository* repository, QObject* parent)
    : QAbstractListModel(parent)
    , m_repository(repository)
{
    refresh();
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
    case IconNameRole:
        return workspace.iconName;
    case AccentColorRole:
        return workspace.accentColor;
    case TagsRole:
        return workspace.tags;
    case FavoriteRole:
        return workspace.favorite;
    case ArchivedRole:
        return workspace.archived;
    case SortOrderRole:
        return workspace.sortOrder;
    default:
        return {};
    }
}

QHash<int, QByteArray> WorkspaceListModel::roleNames() const
{
    return {{WorkspaceIdRole, "workspaceId"},
            {NameRole, "name"},
            {DescriptionRole, "description"},
            {CreatedAtRole, "createdAt"},
            {IconNameRole, "iconName"},
            {AccentColorRole, "accentColor"},
            {TagsRole, "tags"},
            {FavoriteRole, "favorite"},
            {ArchivedRole, "archived"},
            {SortOrderRole, "sortOrder"}};
}

int WorkspaceListModel::count() const
{
    return static_cast<int>(m_workspaces.size());
}

QString WorkspaceListModel::errorMessage() const
{
    return m_errorMessage;
}

bool WorkspaceListModel::showArchived() const {
    return m_showArchived;
}

void WorkspaceListModel::setShowArchived(bool showArchived) {
    if (m_showArchived == showArchived) {
        return;
    }
    m_showArchived = showArchived;
    Q_EMIT showArchivedChanged();
    refresh();
}

bool WorkspaceListModel::createWorkspace(const QString& name, const QString& description)
{
    QString error;
    if (!m_repository->create(name, description, &error).has_value()) {
        setErrorMessage(error);
        return false;
    }

    refresh();
    setErrorMessage({});
    return true;
}

bool WorkspaceListModel::updateWorkspace(const QString& id, const QString& name,
                                         const QString& description, const QStringList& tags) {
    const qsizetype row = rowOf(id);
    if (row < 0) {
        setErrorMessage(QStringLiteral("O contexto indicado não foi encontrado."));
        return false;
    }

    Workspace changed = m_workspaces.at(row);
    changed.name = name;
    changed.description = description;
    changed.tags.clear();
    for (const QString& tag : tags) {
        const QString cleanTag = tag.trimmed();
        if (!cleanTag.isEmpty()) {
            changed.tags.append(cleanTag);
        }
    }

    QString error;
    if (!m_repository->update(changed, &error)) {
        setErrorMessage(error);
        return false;
    }

    refresh();
    setErrorMessage({});
    return true;
}

bool WorkspaceListModel::duplicateWorkspace(const QString& id) {
    QString error;
    if (!m_repository->duplicate(id, &error).has_value()) {
        setErrorMessage(error);
        return false;
    }

    refresh();
    setErrorMessage({});
    return true;
}

bool WorkspaceListModel::removeWorkspace(const QString& id) {
    if (rowOf(id) < 0) {
        setErrorMessage(QStringLiteral("O contexto indicado não foi encontrado."));
        return false;
    }

    QString error;
    if (!m_repository->remove(id, &error)) {
        setErrorMessage(error);
        return false;
    }

    refresh();
    setErrorMessage({});
    return true;
}

bool WorkspaceListModel::archiveWorkspace(const QString& id, bool archived) {
    // Unarchiving targets a row that is hidden from the model by design.
    QString error;
    if (!m_repository->setArchived(id, archived, &error)) {
        setErrorMessage(error);
        return false;
    }

    refresh();
    setErrorMessage({});
    return true;
}

bool WorkspaceListModel::toggleFavorite(const QString& id) {
    const qsizetype row = rowOf(id);
    if (row < 0) {
        setErrorMessage(QStringLiteral("O contexto indicado não foi encontrado."));
        return false;
    }

    QString error;
    if (!m_repository->setFavorite(id, !m_workspaces.at(row).favorite, &error)) {
        setErrorMessage(error);
        return false;
    }

    refresh();
    setErrorMessage({});
    return true;
}

bool WorkspaceListModel::moveWorkspace(const QString& id, int direction) {
    const qsizetype row = rowOf(id);
    const qsizetype target = row + direction;
    if (row < 0 || (direction != -1 && direction != 1) || target < 0 ||
        target >= m_workspaces.size()) {
        setErrorMessage(QStringLiteral("O contexto não pode ser movido nessa direcção."));
        return false;
    }

    QStringList ids;
    for (const Workspace& workspace : m_workspaces) {
        ids.append(workspace.id);
    }
    std::swap(ids[row], ids[target]);

    QString error;
    if (!m_repository->reorder(ids, &error)) {
        setErrorMessage(error);
        return false;
    }

    refresh();
    setErrorMessage({});
    return true;
}

void WorkspaceListModel::setSearchFilter(const QString& text) {
    m_searchFilter = text.trimmed();
    refresh();
}

void WorkspaceListModel::clearError()
{
    setErrorMessage({});
}

qsizetype WorkspaceListModel::rowOf(const QString& id) const {
    for (qsizetype row = 0; row < m_workspaces.size(); ++row) {
        if (m_workspaces.at(row).id == id) {
            return row;
        }
    }
    return -1;
}

void WorkspaceListModel::refresh() {
    QString error;
    const QList<Workspace> workspaces =
        m_searchFilter.isEmpty() ? m_repository->listAll(m_showArchived, &error)
                                 : m_repository->search(m_searchFilter, m_showArchived, &error);

    beginResetModel();
    m_workspaces = workspaces;
    endResetModel();
    Q_EMIT countChanged();
    setErrorMessage(error);
}

void WorkspaceListModel::setErrorMessage(const QString& message)
{
    if (m_errorMessage == message) {
        return;
    }
    m_errorMessage = message;
    Q_EMIT errorMessageChanged();
}
