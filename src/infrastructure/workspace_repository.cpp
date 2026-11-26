#include "workspace_repository.h"

#include <QDir>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

#include <utility>

WorkspaceRepository::WorkspaceRepository(QString databasePath)
    : m_databasePath(std::move(databasePath))
    , m_connectionName(QStringLiteral("linux-context-%1").arg(QUuid::createUuid().toString(QUuid::WithoutBraces)))
{
}

WorkspaceRepository::~WorkspaceRepository()
{
    if (m_connectionRegistered) {
        m_database.close();
        m_database = QSqlDatabase();
        QSqlDatabase::removeDatabase(m_connectionName);
    }
}

bool WorkspaceRepository::initialize(QString* error)
{
    if (m_initialized) {
        return true;
    }

    const QFileInfo databaseInfo(m_databasePath);
    if (!QDir().mkpath(databaseInfo.absolutePath())) {
        setError(error, QStringLiteral("Não foi possível criar a pasta da base de dados."));
        return false;
    }

    m_database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    m_connectionRegistered = true;
    m_database.setDatabaseName(m_databasePath);

    if (!m_database.open()) {
        setError(error, m_database.lastError().text());
        return false;
    }

    QSqlQuery query(m_database);
    if (!query.exec(QStringLiteral("PRAGMA foreign_keys = ON"))) {
        setError(error, query.lastError().text());
        return false;
    }

    if (!query.exec(QStringLiteral("PRAGMA journal_mode = WAL"))) {
        setError(error, query.lastError().text());
        return false;
    }

    const QString createTable = QStringLiteral(R"SQL(
        CREATE TABLE IF NOT EXISTS workspaces (
            id TEXT PRIMARY KEY NOT NULL,
            name TEXT NOT NULL,
            description TEXT NOT NULL DEFAULT '',
            created_at TEXT NOT NULL
        )
    )SQL");

    if (!query.exec(createTable)) {
        setError(error, query.lastError().text());
        return false;
    }

    m_initialized = true;
    return true;
}

QList<Workspace> WorkspaceRepository::listAll(QString* error) const
{
    QList<Workspace> workspaces;
    if (!m_initialized) {
        setError(error, QStringLiteral("A base de dados ainda não foi inicializada."));
        return workspaces;
    }

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "SELECT id, name, description, created_at FROM workspaces ORDER BY created_at DESC"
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
    workspace.createdAt = QDateTime::currentDateTimeUtc();

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "INSERT INTO workspaces (id, name, description, created_at) "
        "VALUES (:id, :name, :description, :created_at)"
    ));
    query.bindValue(QStringLiteral(":id"), workspace.id);
    query.bindValue(QStringLiteral(":name"), workspace.name);
    query.bindValue(QStringLiteral(":description"), workspace.description);
    query.bindValue(QStringLiteral(":created_at"), workspace.createdAt.toString(Qt::ISODateWithMs));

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

    QSqlQuery query(m_database);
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
