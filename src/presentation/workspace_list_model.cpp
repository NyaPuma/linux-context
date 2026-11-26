#include "workspace_list_model.h"

#include "application/workspace_serializer.h"

#include <QByteArray>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUuid>
#include <QVariantMap>
#include <utility>

namespace {

bool validEntryType(const QString& type) {
    static const QStringList types{QStringLiteral("application"), QStringLiteral("file"),
                                   QStringLiteral("url")};
    return types.contains(type.trimmed().toLower());
}

bool validDesktopId(const QString& id) {
    static const QRegularExpression pattern(
        QStringLiteral("^[A-Za-z0-9][A-Za-z0-9_.+@-]*\\.desktop$"));
    return !id.contains(QStringLiteral("..")) && pattern.match(id).hasMatch();
}

bool safeEntryText(const QString& value) {
    return !value.contains(u';') && !value.contains(u'|') && !value.contains(u'`') &&
           !value.contains(QStringLiteral("$(")) && !value.contains(u'\n');
}

bool validLaunchEntryData(const QString& desktopId, const QString& path,
                          const QStringList& arguments, const QString& workingDirectory,
                          const QString& type, int sortOrder, QString* error) {
    const auto reject = [error](const QString& message) {
        if (error != nullptr) {
            *error = message;
        }
        return false;
    };
    const QString cleanType = type.trimmed().toLower();
    if (!validEntryType(cleanType)) {
        return reject(QStringLiteral("Tipo de acção inválido (application, file ou url)."));
    }
    if (sortOrder < 0) {
        return reject(QStringLiteral("A ordem da acção não pode ser negativa."));
    }
    if (cleanType == QStringLiteral("application") && !validDesktopId(desktopId.trimmed())) {
        return reject(QStringLiteral("ID .desktop inválido."));
    }
    if (cleanType != QStringLiteral("application") &&
        (path.trimmed().isEmpty() || path.contains(QStringLiteral("..")) || !safeEntryText(path))) {
        return reject(QStringLiteral("Caminho ou URL inválido."));
    }
    if (cleanType == QStringLiteral("url")) {
        const QUrl url(path, QUrl::TolerantMode);
        static const QStringList schemes{QStringLiteral("http"), QStringLiteral("https"),
                                         QStringLiteral("mailto"), QStringLiteral("file")};
        if (!url.isValid() || !schemes.contains(url.scheme())) {
            return reject(QStringLiteral("O URL indicado não é suportado."));
        }
    }
    if (workingDirectory.contains(QStringLiteral("..")) || !safeEntryText(workingDirectory)) {
        return reject(QStringLiteral("Pasta de trabalho inválida."));
    }
    for (const QString& argument : arguments) {
        if (!safeEntryText(argument)) {
            return reject(QStringLiteral("Um argumento contém um carácter de shell."));
        }
    }
    return true;
}

} // namespace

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
                                         const QString& description, const QStringList& tags,
                                         const QString& iconName, const QString& accentColor) {
    const qsizetype row = rowOf(id);
    if (row < 0) {
        setErrorMessage(QStringLiteral("O contexto indicado não foi encontrado."));
        return false;
    }
    const QString cleanIcon = iconName.trimmed();
    const QString cleanColor = accentColor.trimmed();
    if (!WorkspaceSerializer::validIconName(cleanIcon) ||
        !WorkspaceSerializer::validAccentColor(cleanColor)) {
        setErrorMessage(QStringLiteral(
            "Ícone ou cor inválidos. Usa um nome de ícone simples e uma cor como #3daee9."));
        return false;
    }

    Workspace changed = m_workspaces.at(row);
    changed.name = name;
    changed.description = description;
    changed.iconName = cleanIcon;
    changed.accentColor = cleanColor;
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

QVariantList WorkspaceListModel::launchEntries(const QString& workspaceId) {
    QVariantList result;
    if (m_repository == nullptr) {
        return result;
    }
    QString error;
    for (const LaunchEntry& entry : m_repository->launchEntries(workspaceId, &error)) {
        result.append(QVariantMap{{QStringLiteral("id"), entry.id},
                                  {QStringLiteral("desktopId"), entry.desktopId},
                                  {QStringLiteral("path"), entry.path},
                                  {QStringLiteral("arguments"), entry.arguments},
                                  {QStringLiteral("workingDirectory"), entry.workingDirectory},
                                  {QStringLiteral("type"), entry.type},
                                  {QStringLiteral("sortOrder"), entry.sortOrder}});
    }
    if (!error.isEmpty()) {
        setErrorMessage(error);
    }
    return result;
}

bool WorkspaceListModel::addLaunchEntry(const QString& workspaceId, const QString& desktopId,
                                        const QString& path, const QStringList& arguments,
                                        const QString& workingDirectory, const QString& type,
                                        int sortOrder) {
    QString error;
    if (!validLaunchEntryData(desktopId, path, arguments, workingDirectory, type, sortOrder,
                              &error)) {
        setErrorMessage(error);
        return false;
    }
    LaunchEntry entry;
    entry.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    entry.workspaceId = workspaceId;
    entry.desktopId = desktopId.trimmed();
    entry.path = path.trimmed();
    entry.arguments = arguments;
    entry.workingDirectory = workingDirectory.trimmed();
    entry.type = type.trimmed().toLower();
    entry.sortOrder = sortOrder;
    if (!m_repository->addLaunchEntry(workspaceId, entry, &error)) {
        setErrorMessage(error);
        return false;
    }
    setErrorMessage({});
    return true;
}

bool WorkspaceListModel::updateLaunchEntry(const QString& id, const QString& desktopId,
                                           const QString& path, const QStringList& arguments,
                                           const QString& workingDirectory, const QString& type,
                                           int sortOrder) {
    QString error;
    if (!validLaunchEntryData(desktopId, path, arguments, workingDirectory, type, sortOrder,
                              &error)) {
        setErrorMessage(error);
        return false;
    }
    LaunchEntry entry;
    entry.id = id;
    entry.desktopId = desktopId.trimmed();
    entry.path = path.trimmed();
    entry.arguments = arguments;
    entry.workingDirectory = workingDirectory.trimmed();
    entry.type = type.trimmed().toLower();
    entry.sortOrder = sortOrder;
    if (!m_repository->updateLaunchEntry(entry, &error)) {
        setErrorMessage(error);
        return false;
    }
    setErrorMessage({});
    return true;
}

bool WorkspaceListModel::removeLaunchEntry(const QString& id) {
    QString error;
    if (!m_repository->removeLaunchEntry(id, &error)) {
        setErrorMessage(error);
        return false;
    }
    setErrorMessage({});
    return true;
}

void WorkspaceListModel::setSearchFilter(const QString& text) {
    m_searchFilter = text.trimmed();
    refresh();
}

QString WorkspaceListModel::statusMessage() const {
    return m_statusMessage;
}

bool WorkspaceListModel::exportWorkspaceToFile(const QString& id, const QUrl& fileUrl) {
    const qsizetype row = rowOf(id);
    if (row < 0) {
        setErrorMessage(QStringLiteral("O contexto indicado não foi encontrado."));
        return false;
    }
    const QString path = fileUrl.toLocalFile();
    if (path.isEmpty()) {
        setErrorMessage(QStringLiteral("O ficheiro de destino tem de ser local."));
        return false;
    }

    QString error;
    const QList<LaunchEntry> entries = m_repository->launchEntries(id, &error);
    const std::optional<WindowLayout> layout = m_repository->windowLayout(id, &error);
    const QList<Automation> automations = m_repository->automations(id, &error);
    if (!error.isEmpty()) {
        setErrorMessage(error);
        return false;
    }

    const QJsonObject object =
        WorkspaceSerializer::exportWorkspace(m_workspaces.at(row), entries, layout, automations);
    const QByteArray data = QJsonDocument(object).toJson(QJsonDocument::Indented);

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        setErrorMessage(file.errorString());
        return false;
    }
    if (file.write(data) != data.size() || !file.commit()) {
        setErrorMessage(file.errorString());
        return false;
    }

    setErrorMessage({});
    setStatusMessage(QStringLiteral("Contexto exportado com sucesso."));
    return true;
}

bool WorkspaceListModel::importWorkspaceFromFile(const QUrl& fileUrl) {
    const QString path = fileUrl.toLocalFile();
    if (path.isEmpty()) {
        setErrorMessage(QStringLiteral("O ficheiro de importação tem de ser local."));
        return false;
    }

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        setErrorMessage(file.errorString());
        return false;
    }
    if (file.size() > 1'048'576) {
        setErrorMessage(QStringLiteral("O ficheiro é demasiado grande (máximo 1 MiB)."));
        return false;
    }
    const QByteArray data = file.readAll();

    QString error;
    const auto imported = WorkspaceSerializer::importWorkspace(data, m_repository, &error);
    if (!imported.has_value()) {
        setErrorMessage(error.isEmpty() ? QStringLiteral("Ficheiro de importação inválido.")
                                        : error);
        return false;
    }

    refresh();
    setErrorMessage({});
    setStatusMessage(QStringLiteral("Contexto '%1' importado com sucesso.").arg(imported->name));
    return true;
}

void WorkspaceListModel::clearError()
{
    setErrorMessage({});
    setStatusMessage({});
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

    const int previousCount = count();
    beginResetModel();
    m_workspaces = workspaces;
    endResetModel();
    if (count() != previousCount) {
        Q_EMIT countChanged();
    }
    setErrorMessage(error);
}

void WorkspaceListModel::setErrorMessage(const QString& message)
{
    if (m_errorMessage == message) {
        return;
    }
    m_errorMessage = message;
    Q_EMIT errorMessageChanged();
    if (!message.isEmpty() && !m_statusMessage.isEmpty()) {
        setStatusMessage({});
    }
}

void WorkspaceListModel::setStatusMessage(const QString& message) {
    if (m_statusMessage == message) {
        return;
    }
    m_statusMessage = message;
    Q_EMIT statusMessageChanged();
}
