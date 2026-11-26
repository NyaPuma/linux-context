#include "database.h"

#include <QDir>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

#include <algorithm>
#include <utility>

namespace {

QString utcTimestamp()
{
    return QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
}

} // namespace

Database::Database(const QString& databasePath)
    : m_path(databasePath)
    , m_connectionName(
          QStringLiteral("linux-context-%1").arg(QUuid::createUuid().toString(QUuid::WithoutBraces))
      )
{
}

Database::~Database()
{
    if (m_database.isOpen()) {
        m_database.close();
    }
    if (!m_connectionName.isEmpty()) {
        m_database = QSqlDatabase();
        QSqlDatabase::removeDatabase(m_connectionName);
    }
}

bool Database::open(QString* error)
{
    const QFileInfo databaseInfo(m_path);
    if (!QDir().mkpath(databaseInfo.absolutePath())) {
        if (error != nullptr) {
            *error = QStringLiteral("Não foi possível criar a pasta da base de dados.");
        }
        return false;
    }

    m_database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    m_database.setDatabaseName(m_path);

    if (!m_database.open()) {
        if (error != nullptr) {
            *error = m_database.lastError().text();
        }
        return false;
    }

    QSqlQuery query(m_database);
    if (!query.exec(QStringLiteral("PRAGMA foreign_keys = ON"))) {
        if (error != nullptr) {
            *error = query.lastError().text();
        }
        return false;
    }

    if (!query.exec(QStringLiteral("PRAGMA journal_mode = WAL"))) {
        if (error != nullptr) {
            *error = query.lastError().text();
        }
        return false;
    }

    return true;
}

bool Database::initialize(QString* error)
{
    if (m_initialized) {
        return true;
    }
    if (!open(error)) {
        return false;
    }
    if (!applyMigrations(error)) {
        return false;
    }
    m_initialized = true;
    return true;
}

bool Database::applyMigrations(QString* error)
{
    if (!m_database.isOpen()) {
        if (error != nullptr) {
            *error = QStringLiteral("A base de dados não está aberta.");
        }
        return false;
    }

    QSqlDatabase database = m_database;
    if (!database.transaction()) {
        if (error != nullptr) {
            *error = database.lastError().text();
        }
        return false;
    }

    QSqlQuery query(database);
    if (!query.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS schema_migrations ("
                                   "version INTEGER PRIMARY KEY,"
                                   "applied_at TEXT)"))) {
        const QString failureMessage = query.lastError().text();
        database.rollback();
        if (error != nullptr) {
            *error = failureMessage;
        }
        return false;
    }

    QList<int> appliedVersions;
    if (query.exec(QStringLiteral("SELECT version FROM schema_migrations ORDER BY version"))) {
        while (query.next()) {
            appliedVersions.append(query.value(0).toInt());
        }
    }

    bool success = true;
    for (int version : {1, 2, 3}) {
        if (std::find(appliedVersions.cbegin(), appliedVersions.cend(), version)
            != appliedVersions.cend()) {
            continue;
        }
        if (!runMigration(version, error)) {
            success = false;
            break;
        }
    }

    if (!success) {
        database.rollback();
        return false;
    }
    if (!database.commit()) {
        database.rollback();
        if (error != nullptr) {
            *error = database.lastError().text();
        }
        return false;
    }

    return true;
}

bool Database::runMigration(int version, QString* error) {
    QSqlQuery query(m_database);
    const auto fail = [&query, error, version]() {
        if (error != nullptr) {
            const QString message = query.lastError().text();
            *error = message.isEmpty()
                         ? QStringLiteral("Falha na migração %1 sem motivo reportado.").arg(version)
                         : message;
        }
        return false;
    };
    const auto run = [&query, fail](const QString& sql) { return query.exec(sql) ? true : fail(); };
    const auto record = [&query, fail, version]() {
        query.prepare(QStringLiteral("INSERT INTO schema_migrations (version, applied_at) "
                                     "VALUES (:version, :applied_at)"));
        query.bindValue(QStringLiteral(":version"), version);
        query.bindValue(QStringLiteral(":applied_at"), utcTimestamp());
        return query.exec() ? true : fail();
    };

    if (version == 1) {
        return run(QStringLiteral("CREATE TABLE IF NOT EXISTS workspaces ("
                                  "id TEXT PRIMARY KEY NOT NULL,"
                                  "name TEXT NOT NULL,"
                                  "description TEXT NOT NULL DEFAULT '',"
                                  "created_at TEXT NOT NULL)")) &&
               record();
    }

    if (version == 3) {
        return run(QStringLiteral("CREATE TABLE IF NOT EXISTS automation_history ("
                                  "id TEXT PRIMARY KEY NOT NULL,"
                                  "started_at TEXT NOT NULL,"
                                  "finished_at TEXT NOT NULL,"
                                  "status TEXT NOT NULL,"
                                  "log TEXT NOT NULL DEFAULT '[]')")) &&
               record();
    }

    return run(QStringLiteral(
               "ALTER TABLE workspaces ADD COLUMN icon_name TEXT NOT NULL DEFAULT ''")) &&
           run(QStringLiteral(
               "ALTER TABLE workspaces ADD COLUMN accent_color TEXT NOT NULL DEFAULT ''")) &&
           run(QStringLiteral(
               "ALTER TABLE workspaces ADD COLUMN tags TEXT NOT NULL DEFAULT '[]'")) &&
           run(QStringLiteral(
               "ALTER TABLE workspaces ADD COLUMN favorite INTEGER NOT NULL DEFAULT 0")) &&
           run(QStringLiteral(
               "ALTER TABLE workspaces ADD COLUMN archived INTEGER NOT NULL DEFAULT 0")) &&
           run(QStringLiteral(
               "ALTER TABLE workspaces ADD COLUMN sort_order INTEGER NOT NULL DEFAULT 0")) &&
           run(QStringLiteral(
               "ALTER TABLE workspaces ADD COLUMN updated_at TEXT NOT NULL DEFAULT ''")) &&
           run(QStringLiteral(
               "CREATE TABLE IF NOT EXISTS launch_entries ("
               "id TEXT PRIMARY KEY NOT NULL,"
               "workspace_id TEXT NOT NULL,"
               "desktop_id TEXT NOT NULL,"
               "path TEXT NOT NULL DEFAULT '',"
               "arguments TEXT NOT NULL DEFAULT '[]',"
               "working_directory TEXT NOT NULL DEFAULT '',"
               "type TEXT NOT NULL DEFAULT '',"
               "sort_order INTEGER NOT NULL DEFAULT 0,"
               "FOREIGN KEY (workspace_id) REFERENCES workspaces (id) ON DELETE CASCADE)")) &&
           run(QStringLiteral(
               "CREATE TABLE IF NOT EXISTS window_layouts ("
               "id TEXT PRIMARY KEY NOT NULL,"
               "workspace_id TEXT NOT NULL,"
               "name TEXT NOT NULL DEFAULT '',"
               "windows TEXT NOT NULL DEFAULT '[]',"
               "FOREIGN KEY (workspace_id) REFERENCES workspaces (id) ON DELETE CASCADE)")) &&
           run(QStringLiteral(
               "CREATE TABLE IF NOT EXISTS automations ("
               "id TEXT PRIMARY KEY NOT NULL,"
               "workspace_id TEXT NOT NULL,"
               "name TEXT NOT NULL DEFAULT '',"
               "trigger TEXT NOT NULL DEFAULT '',"
               "enabled INTEGER NOT NULL DEFAULT 1,"
               "actions TEXT NOT NULL DEFAULT '[]',"
               "FOREIGN KEY (workspace_id) REFERENCES workspaces (id) ON DELETE CASCADE)")) &&
           record();
}

QSqlDatabase Database::database() const
{
    return QSqlDatabase::database(m_connectionName);
}

QString Database::path() const
{
    return m_path;
}
