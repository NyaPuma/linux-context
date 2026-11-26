#include "workspace_repository.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

#include <utility>

namespace {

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

QList<Workspace> WorkspaceRepository::listAll(QString* error) const
{
    QList<Workspace> workspaces;
    if (!m_initialized) {
        setError(error, QStringLiteral("A base de dados ainda não foi inicializada."));
        return workspaces;
    }

    QSqlDatabase database = m_database->database();
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, name, description, created_at, icon_name, accent_color, tags, "
        "favorite, archived, sort_order, updated_at FROM workspaces "
        "ORDER BY created_at DESC"
    ));

    if (!query.exec()) {
        setError(error, query.lastError().text());
        return workspaces;
    }

    while (query.next()) {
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
        workspaces.append(std::move(workspace));
    }

    return workspaces;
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

    QSqlDatabase database = m_database->database();
    QSqlQuery query(database);
    const QString insertStatement = QStringLiteral(
        "INSERT INTO workspaces (id, name, description, created_at, icon_name, accent_color, "
        "tags, favorite, archived, sort_order, updated_at) "
        "VALUES (:id, :name, :description, :created_at, :icon_name, :accent_color, :tags, "
        ":favorite, :archived, :sort_order, :updated_at)");
    query.prepare(insertStatement);
    query.bindValue(QStringLiteral(":id"), workspace.id);
    query.bindValue(QStringLiteral(":name"), workspace.name);
    query.bindValue(QStringLiteral(":description"), workspace.description);
    query.bindValue(QStringLiteral(":created_at"), workspace.createdAt.toString(Qt::ISODateWithMs));
    query.bindValue(QStringLiteral(":icon_name"), workspace.iconName);
    query.bindValue(QStringLiteral(":accent_color"), workspace.accentColor);
    query.bindValue(QStringLiteral(":tags"), tagsToJson(workspace.tags));
    query.bindValue(QStringLiteral(":favorite"), workspace.favorite ? 1 : 0);
    query.bindValue(QStringLiteral(":archived"), workspace.archived ? 1 : 0);
    query.bindValue(QStringLiteral(":sort_order"), workspace.sortOrder);
    query.bindValue(QStringLiteral(":updated_at"), workspace.updatedAt.toString(Qt::ISODateWithMs));

    if (!query.exec()) {
        setError(error, query.lastError().text());
        return std::nullopt;
    }

    return workspace;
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
