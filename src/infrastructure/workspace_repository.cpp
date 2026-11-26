#include "workspace_repository.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

namespace {

constexpr auto workspaceColumns =
    "id, name, description, created_at, icon_name, accent_color, tags, "
    "favorite, archived, sort_order, updated_at";

QString selectStatement(bool includeArchived) {
    return QStringLiteral("SELECT %1 FROM workspaces%2 ORDER BY sort_order, created_at")
        .arg(QString::fromLatin1(workspaceColumns),
             includeArchived ? QString() : QStringLiteral(" WHERE archived = 0"));
}

QString nonNull(const QString& value) {
    return value.isNull() ? QStringLiteral("") : value;
}

QString tagsToJson(const QStringList& tags)
{
    QJsonArray array = QJsonArray::fromStringList(tags);
    QJsonDocument document(array);
    return QString::fromUtf8(document.toJson(QJsonDocument::JsonFormat::Compact));
}

QStringList tagsFromJson(const QString& json)
{
    const QJsonDocument document = QJsonDocument::fromJson(json.toUtf8());
    const QJsonArray array = document.array();
    QStringList tags;
    for (qsizetype index = 0; index < array.size(); ++index) {
        tags.append(array.at(index).toString());
    }
    return tags;
}

Workspace workspaceFromQuery(const QSqlQuery& query) {
    Workspace workspace;
    workspace.id = query.value(0).toString();
    workspace.name = query.value(1).toString();
    workspace.description = query.value(2).toString();
    workspace.createdAt = QDateTime::fromString(query.value(3).toString(), Qt::ISODateWithMs);
    workspace.iconName = query.value(4).toString();
    workspace.accentColor = query.value(5).toString();
    workspace.tags = tagsFromJson(query.value(6).toString());
    workspace.favorite = query.value(7).toInt() != 0;
    workspace.archived = query.value(8).toInt() != 0;
    workspace.sortOrder = query.value(9).toInt();
    workspace.updatedAt = QDateTime::fromString(query.value(10).toString(), Qt::ISODateWithMs);
    return workspace;
}

} // namespace

WorkspaceRepository::WorkspaceRepository(QString databasePath)
    : m_database(new Database(databasePath))
    , m_ownedDatabase(true)
{
}

WorkspaceRepository::WorkspaceRepository(Database* database)
    : m_database(database)
    , m_ownedDatabase(false)
{
}

WorkspaceRepository::~WorkspaceRepository()
{
    if (m_ownedDatabase) {
        delete m_database;
    }
}

bool WorkspaceRepository::initialize(QString* error)
{
    if (m_initialized) {
        return true;
    }

    const bool success = m_database->initialize(error);
    if (success) {
        m_initialized = true;
    }
    return success;
}

QList<Workspace> WorkspaceRepository::listAll(QString* error) const {
    return readWorkspaces(false, error);
}

QList<Workspace> WorkspaceRepository::listAll(bool includeArchived, QString* error) const {
    return readWorkspaces(includeArchived, error);
}

QList<Workspace> WorkspaceRepository::readWorkspaces(bool includeArchived, QString* error) const {
    QList<Workspace> workspaces;
    if (!m_initialized) {
        setError(error, QStringLiteral("A base de dados ainda não foi inicializada."));
        return workspaces;
    }

    QSqlQuery query(m_database->database());
    query.prepare(selectStatement(includeArchived));
    if (!query.exec()) {
        setError(error, query.lastError().text());
        return workspaces;
    }

    while (query.next()) {
        workspaces.append(workspaceFromQuery(query));
    }

    return workspaces;
}

QList<Workspace> WorkspaceRepository::search(const QString& text, bool includeArchived,
                                             QString* error) const {
    const QString needle = text.trimmed();
    if (needle.isEmpty()) {
        return listAll(includeArchived, error);
    }

    QList<Workspace> matches;
    // Qt's case-insensitive comparison also folds accented characters, unlike SQLite LIKE.
    for (const Workspace& workspace : readWorkspaces(includeArchived, error)) {
        if (workspace.name.contains(needle, Qt::CaseInsensitive) ||
            workspace.description.contains(needle, Qt::CaseInsensitive) ||
            workspace.tags.join(QStringLiteral(" ")).contains(needle, Qt::CaseInsensitive)) {
            matches.append(workspace);
        }
    }
    return matches;
}

std::optional<Workspace> WorkspaceRepository::create(
    const QString& name,
    const QString& description,
    QString* error
)
{
    if (!m_initialized) {
        setError(error, QStringLiteral("A base de dados ainda não foi inicializada."));
        return std::nullopt;
    }

    const QString cleanName = name.trimmed();
    if (cleanName.isEmpty()) {
        setError(error, QStringLiteral("O nome do contexto não pode estar vazio."));
        return std::nullopt;
    }

    Workspace workspace;
    workspace.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    workspace.name = cleanName;
    workspace.description =
        description.trimmed().isNull() ? QStringLiteral("") : description.trimmed();
    workspace.iconName = QStringLiteral("");
    workspace.accentColor = QStringLiteral("");
    workspace.tags = QStringList();
    workspace.favorite = false;
    workspace.archived = false;
    workspace.sortOrder = 0;
    workspace.createdAt = QDateTime::currentDateTimeUtc();
    workspace.updatedAt = workspace.createdAt;

    if (!insertWorkspace(workspace, error)) {
        return std::nullopt;
    }

    return workspace;
}

bool WorkspaceRepository::insertWorkspace(const Workspace& workspace, QString* error) const {
    QSqlQuery query(m_database->database());
    const QString insertStatement = QStringLiteral(
        "INSERT INTO workspaces (id, name, description, created_at, icon_name, accent_color, "
        "tags, favorite, archived, sort_order, updated_at) "
        "VALUES (:id, :name, :description, :created_at, :icon_name, :accent_color, :tags, "
        ":favorite, :archived, :sort_order, :updated_at)");
    query.prepare(insertStatement);
    query.bindValue(QStringLiteral(":id"), workspace.id);
    query.bindValue(QStringLiteral(":name"), workspace.name);
    query.bindValue(QStringLiteral(":description"), nonNull(workspace.description));
    query.bindValue(QStringLiteral(":created_at"), workspace.createdAt.toString(Qt::ISODateWithMs));
    query.bindValue(QStringLiteral(":icon_name"), nonNull(workspace.iconName));
    query.bindValue(QStringLiteral(":accent_color"), nonNull(workspace.accentColor));
    query.bindValue(QStringLiteral(":tags"), tagsToJson(workspace.tags));
    query.bindValue(QStringLiteral(":favorite"), workspace.favorite ? 1 : 0);
    query.bindValue(QStringLiteral(":archived"), workspace.archived ? 1 : 0);
    query.bindValue(QStringLiteral(":sort_order"), workspace.sortOrder);
    query.bindValue(QStringLiteral(":updated_at"), workspace.updatedAt.toString(Qt::ISODateWithMs));

    if (!query.exec()) {
        setError(error, query.lastError().text());
        return false;
    }
    return true;
}

bool WorkspaceRepository::update(const Workspace& workspace, QString* error) {
    if (!m_initialized) {
        setError(error, QStringLiteral("A base de dados ainda não foi inicializada."));
        return false;
    }

    const QString cleanName = workspace.name.trimmed();
    if (cleanName.isEmpty()) {
        setError(error, QStringLiteral("O nome do contexto não pode estar vazio."));
        return false;
    }

    QSqlQuery query(m_database->database());
    query.prepare(
        QStringLiteral("UPDATE workspaces SET name = :name, description = :description, "
                       "icon_name = :icon_name, accent_color = :accent_color, tags = :tags, "
                       "favorite = :favorite, archived = :archived, sort_order = :sort_order, "
                       "updated_at = :updated_at WHERE id = :id"));
    query.bindValue(QStringLiteral(":name"), cleanName);
    query.bindValue(QStringLiteral(":description"), nonNull(workspace.description.trimmed()));
    query.bindValue(QStringLiteral(":icon_name"), nonNull(workspace.iconName));
    query.bindValue(QStringLiteral(":accent_color"), nonNull(workspace.accentColor));
    query.bindValue(QStringLiteral(":tags"), tagsToJson(workspace.tags));
    query.bindValue(QStringLiteral(":favorite"), workspace.favorite ? 1 : 0);
    query.bindValue(QStringLiteral(":archived"), workspace.archived ? 1 : 0);
    query.bindValue(QStringLiteral(":sort_order"), workspace.sortOrder);
    query.bindValue(QStringLiteral(":updated_at"),
                    QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs));
    query.bindValue(QStringLiteral(":id"), workspace.id);

    if (!query.exec()) {
        setError(error, query.lastError().text());
        return false;
    }
    if (query.numRowsAffected() == 0) {
        setError(error, QStringLiteral("O contexto indicado já não existe."));
        return false;
    }
    return true;
}

std::optional<Workspace> WorkspaceRepository::duplicate(const QString& id, QString* error) {
    if (!m_initialized) {
        setError(error, QStringLiteral("A base de dados ainda não foi inicializada."));
        return std::nullopt;
    }

    QSqlDatabase database = m_database->database();
    if (!database.transaction()) {
        setError(error, database.lastError().text());
        return std::nullopt;
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral("SELECT %1 FROM workspaces WHERE id = :id")
                      .arg(QString::fromLatin1(workspaceColumns)));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        const QString message = query.lastError().text();
        database.rollback();
        setError(error, message);
        return std::nullopt;
    }
    if (!query.next()) {
        database.rollback();
        setError(error, QStringLiteral("O contexto indicado já não existe."));
        return std::nullopt;
    }

    Workspace copy = workspaceFromQuery(query);
    query.finish();
    copy.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    copy.createdAt = QDateTime::currentDateTimeUtc();
    copy.updatedAt = copy.createdAt;

    QString insertError;
    if (!insertWorkspace(copy, &insertError)) {
        database.rollback();
        setError(error, insertError);
        return std::nullopt;
    }
    if (!database.commit()) {
        setError(error, database.lastError().text());
        return std::nullopt;
    }
    return copy;
}

bool WorkspaceRepository::setArchived(const QString& id, bool archived, QString* error) {
    return setFlag(id, QStringLiteral("archived"), archived, error);
}

bool WorkspaceRepository::setFavorite(const QString& id, bool favorite, QString* error) {
    return setFlag(id, QStringLiteral("favorite"), favorite, error);
}

bool WorkspaceRepository::setFlag(const QString& id, const QString& column, bool value,
                                  QString* error) {
    if (!m_initialized) {
        setError(error, QStringLiteral("A base de dados ainda não foi inicializada."));
        return false;
    }

    QSqlQuery query(m_database->database());
    query.prepare(QStringLiteral("UPDATE workspaces SET %1 = :value, updated_at = :updated_at "
                                 "WHERE id = :id")
                      .arg(column));
    query.bindValue(QStringLiteral(":value"), value ? 1 : 0);
    query.bindValue(QStringLiteral(":updated_at"),
                    QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs));
    query.bindValue(QStringLiteral(":id"), id);

    if (!query.exec()) {
        setError(error, query.lastError().text());
        return false;
    }
    if (query.numRowsAffected() == 0) {
        setError(error, QStringLiteral("O contexto indicado já não existe."));
        return false;
    }
    return true;
}

bool WorkspaceRepository::reorder(const QStringList& ids, QString* error) {
    if (!m_initialized) {
        setError(error, QStringLiteral("A base de dados ainda não foi inicializada."));
        return false;
    }

    QSqlDatabase database = m_database->database();
    if (!database.transaction()) {
        setError(error, database.lastError().text());
        return false;
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral("UPDATE workspaces SET sort_order = :sort_order WHERE id = :id"));
    for (qsizetype index = 0; index < ids.size(); ++index) {
        query.bindValue(QStringLiteral(":sort_order"), static_cast<int>(index));
        query.bindValue(QStringLiteral(":id"), ids.at(index));
        if (!query.exec()) {
            const QString message = query.lastError().text();
            database.rollback();
            setError(error, message);
            return false;
        }
        if (query.numRowsAffected() == 0) {
            database.rollback();
            setError(error, QStringLiteral("O contexto indicado já não existe."));
            return false;
        }
    }

    if (!database.commit()) {
        setError(error, database.lastError().text());
        return false;
    }
    return true;
}

bool WorkspaceRepository::remove(const QString& id, QString* error)
{
    if (!m_initialized) {
        setError(error, QStringLiteral("A base de dados ainda não foi inicializada."));
        return false;
    }

    QSqlDatabase database = m_database->database();
    QSqlQuery query(database);
    query.prepare(QStringLiteral("DELETE FROM workspaces WHERE id = :id"));
    query.bindValue(QStringLiteral(":id"), id);

    if (!query.exec()) {
        setError(error, query.lastError().text());
        return false;
    }

    if (query.numRowsAffected() == 0) {
        setError(error, QStringLiteral("O contexto indicado já não existe."));
        return false;
    }

    return true;
}

void WorkspaceRepository::setError(QString* target, const QString& message) const
{
    if (target != nullptr) {
        *target = message;
    }
}
