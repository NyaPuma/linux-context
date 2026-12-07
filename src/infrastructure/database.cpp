#include "database.h"

#include "infrastructure/file_permissions.h"

#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlError>
#include <QSqlQuery>
#include <QStringList>
#include <QUuid>
#include <algorithm>
#include <optional>
#include <utility>

namespace {

QString utcTimestamp() {
    return QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
}

std::optional<QString> addLegacySelectors(const QString& json, QString* error) {
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(json.toUtf8(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isArray()) {
        if (error != nullptr) {
            *error = QStringLiteral("Migration 4: invalid JSON in a saved layout.");
        }
        return std::nullopt;
    }

    QJsonArray windows = document.array();
    for (qsizetype index = 0; index < windows.size(); ++index) {
        if (!windows.at(index).isObject()) {
            if (error != nullptr) {
                *error = QStringLiteral("Migration 4: invalid saved window.");
            }
            return std::nullopt;
        }
        QJsonObject window = windows.at(index).toObject();
        if (!window.contains(QStringLiteral("selector"))) {
            QJsonObject selector;
            selector.insert(QStringLiteral("legacyWindowId"),
                            window.value(QStringLiteral("windowId")).toString());
            window.insert(QStringLiteral("selector"), selector);
            windows.replace(index, window);
        }
    }
    return QString::fromUtf8(QJsonDocument(windows).toJson(QJsonDocument::Compact));
}

template <typename Run, typename Record> bool migrateV1(const Run& run, const Record& record) {
    return run(QStringLiteral("CREATE TABLE IF NOT EXISTS workspaces ("
                              "id TEXT PRIMARY KEY NOT NULL,"
                              "name TEXT NOT NULL,"
                              "description TEXT NOT NULL DEFAULT '',"
                              "created_at TEXT NOT NULL)")) &&
           record();
}

template <typename Run, typename Record> bool migrateV2(const Run& run, const Record& record) {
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

template <typename Run, typename Record> bool migrateV3(const Run& run, const Record& record) {
    return run(QStringLiteral("CREATE TABLE IF NOT EXISTS automation_history ("
                              "id TEXT PRIMARY KEY NOT NULL,"
                              "started_at TEXT NOT NULL,"
                              "finished_at TEXT NOT NULL,"
                              "status TEXT NOT NULL,"
                              "log TEXT NOT NULL DEFAULT '[]')")) &&
           record();
}

template <typename Run, typename Fail, typename Record>
bool migrateV4(QSqlDatabase& db, const Run& run, const Fail& /*fail*/, const Record& record,
               QString* error) {
    if (!run(QStringLiteral("ALTER TABLE window_layouts ADD COLUMN identity_version "
                            "INTEGER NOT NULL DEFAULT 0"))) {
        return false;
    }

    QSqlQuery select(db);
    if (!select.exec(QStringLiteral("SELECT id, windows FROM window_layouts"))) {
        if (error != nullptr) {
            *error = select.lastError().text();
        }
        return false;
    }
    struct LegacyRow {
        QString id;
        QString windows;
    };
    QList<LegacyRow> rows;
    while (select.next()) {
        rows.append({select.value(0).toString(), select.value(1).toString()});
    }
    select.finish();

    QSqlQuery update(db);
    update.prepare(QStringLiteral("UPDATE window_layouts "
                                  "SET windows = :windows, identity_version = 1 "
                                  "WHERE id = :id"));
    // A single corrupted layout aborts the entire migration 4 and the transaction
    // revert everything: prefer failing over discarding partially rewritten rows.
    // Recovering line by line would require a new decision about partially recovered data.
    for (const LegacyRow& row : rows) {
        const std::optional<QString> rewritten = addLegacySelectors(row.windows, error);
        if (!rewritten.has_value()) {
            return false;
        }
        update.bindValue(QStringLiteral(":windows"), *rewritten);
        update.bindValue(QStringLiteral(":id"), row.id);
        if (!update.exec()) {
            if (error != nullptr) {
                const QString message = update.lastError().text();
                *error = message.isEmpty()
                             ? QStringLiteral("Migration 4 failed while rewriting layouts.")
                             : message;
            }
            return false;
        }
    }
    return record();
}

template <typename Run, typename Record> bool migrateV5(const Run& run, const Record& record) {
    // Profiles and rules belong to the workspace, not to the volatile window_layouts row.
    return run(QStringLiteral("CREATE TABLE IF NOT EXISTS layout_profiles ("
                              "id TEXT PRIMARY KEY NOT NULL,"
                              "workspace_id TEXT NOT NULL,"
                              "name TEXT NOT NULL DEFAULT '',"
                              "output_key TEXT NOT NULL DEFAULT '',"
                              "output_serial TEXT NOT NULL DEFAULT '',"
                              "width INTEGER NOT NULL DEFAULT 0,"
                              "height INTEGER NOT NULL DEFAULT 0,"
                              "scale_percent INTEGER NOT NULL DEFAULT 100,"
                              "is_default INTEGER NOT NULL DEFAULT 0,"
                              "rules TEXT NOT NULL DEFAULT '[]',"
                              "FOREIGN KEY (workspace_id) REFERENCES workspaces (id) ON DELETE "
                              "CASCADE)")) &&
           run(QStringLiteral("CREATE TABLE IF NOT EXISTS match_rules ("
                              "id TEXT PRIMARY KEY NOT NULL,"
                              "workspace_id TEXT NOT NULL,"
                              "desktop_file_name TEXT NOT NULL DEFAULT '',"
                              "resource_class TEXT NOT NULL DEFAULT '',"
                              "window_role TEXT NOT NULL DEFAULT '',"
                              "normalized_title TEXT NOT NULL DEFAULT '',"
                              "output_name TEXT NOT NULL DEFAULT '',"
                              "enabled INTEGER NOT NULL DEFAULT 1,"
                              "FOREIGN KEY (workspace_id) REFERENCES workspaces (id) ON DELETE "
                              "CASCADE)")) &&
           record();
}

template <typename Run, typename Fail, typename Record>
bool migrateV6(QSqlDatabase& db, const Run& run, const Fail& fail, const Record& record) {
    // Existing rows remain legacy (permissions_version = 0) through DEFAULTs.
    QSqlQuery existing(db);
    if (!existing.exec(QStringLiteral(
            "SELECT 1 FROM sqlite_master WHERE type = 'table' AND name = 'automations'"))) {
        return fail();
    }
    const bool automationsExist = existing.next();
    existing.finish();
    if (automationsExist) {
        if (!run(QStringLiteral("ALTER TABLE automations ADD COLUMN trigger_path TEXT NOT NULL "
                                "DEFAULT ''")) ||
            !run(QStringLiteral("ALTER TABLE automations ADD COLUMN trigger_interval_ms INTEGER "
                                "NOT NULL DEFAULT 0")) ||
            !run(QStringLiteral("ALTER TABLE automations ADD COLUMN consent_given INTEGER NOT "
                                "NULL DEFAULT 0")) ||
            !run(QStringLiteral("ALTER TABLE automations ADD COLUMN consent_revision INTEGER "
                                "NOT NULL DEFAULT 0")) ||
            !run(QStringLiteral("ALTER TABLE automations ADD COLUMN consent_revision_at_grant "
                                "INTEGER NOT NULL DEFAULT -1")) ||
            !run(QStringLiteral("ALTER TABLE automations ADD COLUMN granted_permissions TEXT "
                                "NOT NULL DEFAULT '[]'")) ||
            !run(QStringLiteral("ALTER TABLE automations ADD COLUMN permissions_version INTEGER "
                                "NOT NULL DEFAULT 0"))) {
            return false;
        }
    } else if (!run(QStringLiteral("CREATE TABLE automations ("
                                   "id TEXT PRIMARY KEY NOT NULL,"
                                   "workspace_id TEXT NOT NULL,"
                                   "name TEXT NOT NULL DEFAULT '',"
                                   "trigger TEXT NOT NULL DEFAULT '',"
                                   "enabled INTEGER NOT NULL DEFAULT 1,"
                                   "actions TEXT NOT NULL DEFAULT '[]',"
                                   "trigger_path TEXT NOT NULL DEFAULT '',"
                                   "trigger_interval_ms INTEGER NOT NULL DEFAULT 0,"
                                   "consent_given INTEGER NOT NULL DEFAULT 0,"
                                   "consent_revision INTEGER NOT NULL DEFAULT 0,"
                                   "consent_revision_at_grant INTEGER NOT NULL DEFAULT -1,"
                                   "granted_permissions TEXT NOT NULL DEFAULT '[]',"
                                   "permissions_version INTEGER NOT NULL DEFAULT 0,"
                                   "FOREIGN KEY (workspace_id) REFERENCES workspaces (id) ON "
                                   "DELETE CASCADE)"))) {
        return false;
    }
    return run(QStringLiteral("CREATE TABLE IF NOT EXISTS automation_variables ("
                              "id TEXT PRIMARY KEY NOT NULL,"
                              "automation_id TEXT NOT NULL,"
                              "name TEXT NOT NULL,"
                              "kind TEXT NOT NULL,"
                              "value TEXT NOT NULL DEFAULT '',"
                              "UNIQUE (automation_id, name),"
                              "FOREIGN KEY (automation_id) REFERENCES automations (id) ON "
                              "DELETE CASCADE)")) &&
           run(QStringLiteral("CREATE TABLE IF NOT EXISTS automation_conditions ("
                              "id TEXT PRIMARY KEY NOT NULL,"
                              "automation_id TEXT NOT NULL,"
                              "variable_name TEXT NOT NULL,"
                              "op TEXT NOT NULL,"
                              "value TEXT NOT NULL DEFAULT '',"
                              "FOREIGN KEY (automation_id) REFERENCES automations (id) ON "
                              "DELETE CASCADE)")) &&
           record();
}

template <typename Run, typename Record> bool migrateV7(const Run& run, const Record& record) {
    // Databases declared at version 6 may not have the table: creating it empty preserves
    // migration.
    if (!run(QStringLiteral("CREATE TABLE IF NOT EXISTS automation_history ("
                            "id TEXT PRIMARY KEY NOT NULL,"
                            "started_at TEXT NOT NULL,"
                            "finished_at TEXT NOT NULL,"
                            "status TEXT NOT NULL,"
                            "log TEXT NOT NULL DEFAULT '[]')"))) {
        return false;
    }
    // Old rows remain without a source (DEFAULT '') and therefore not repeatable.
    return run(QStringLiteral("ALTER TABLE automation_history ADD COLUMN "
                              "source_workspace_id TEXT NOT NULL DEFAULT ''")) &&
           run(QStringLiteral("ALTER TABLE automation_history ADD COLUMN "
                              "source_automation_id TEXT NOT NULL DEFAULT ''")) &&
           record();
}

template <typename Run, typename Record>
bool migrateV8CreateEmptyProfiles(const Run& run, const Record& record) {
    if (!run(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS layout_profiles ("
            "id TEXT PRIMARY KEY NOT NULL, workspace_id TEXT NOT NULL, "
            "name TEXT NOT NULL DEFAULT '', output_key TEXT NOT NULL DEFAULT '', "
            "output_serial TEXT NOT NULL DEFAULT '', width INTEGER NOT NULL DEFAULT 0, "
            "height INTEGER NOT NULL DEFAULT 0, scale_percent INTEGER NOT NULL DEFAULT 100, "
            "is_default INTEGER NOT NULL DEFAULT 0, rules TEXT NOT NULL DEFAULT '[]', "
            "displays TEXT NOT NULL DEFAULT '[]', "
            "FOREIGN KEY (workspace_id) REFERENCES workspaces (id) ON DELETE CASCADE)"))) {
        return false;
    }
    return record();
}

template <typename Run, typename Fail>
bool migrateV8ConvertLegacyProfiles(QSqlDatabase& db, const Run& run, const Fail& fail,
                                    QString* error) {
    if (!run(QStringLiteral("ALTER TABLE layout_profiles ADD COLUMN displays TEXT NOT NULL "
                            "DEFAULT '[]'"))) {
        return false;
    }
    struct LegacyProfileRow {
        QString id;
        QString outputKey;
        QString outputSerial;
        int width = 0;
        int height = 0;
        int scalePercent = 100;
    };
    QList<LegacyProfileRow> rows;
    QSqlQuery select(db);
    if (!select.exec(QStringLiteral("SELECT id, output_key, output_serial, width, height, "
                                    "scale_percent FROM layout_profiles"))) {
        return fail();
    }
    while (select.next()) {
        rows.append({
            select.value(0).toString(),
            select.value(1).toString(),
            select.value(2).toString(),
            select.value(3).toInt(),
            select.value(4).toInt(),
            select.value(5).toInt(),
        });
    }
    select.finish();

    QSqlQuery update(db);
    update.prepare(QStringLiteral("UPDATE layout_profiles SET displays = :displays "
                                  "WHERE id = :id"));
    for (const LegacyProfileRow& row : rows) {
        QJsonArray arr;
        QJsonObject obj;
        obj.insert(QStringLiteral("name"), row.outputKey);
        obj.insert(QStringLiteral("serialNumber"), row.outputSerial);
        obj.insert(QStringLiteral("width"), row.width);
        obj.insert(QStringLiteral("height"), row.height);
        obj.insert(QStringLiteral("scalePercent"), row.scalePercent);
        obj.insert(QStringLiteral("logicalOriginX"), 0);
        obj.insert(QStringLiteral("logicalOriginY"), 0);
        obj.insert(QStringLiteral("hasLogicalOrigin"), false);
        arr.append(obj);
        const QString displaysJson =
            QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact));
        update.bindValue(QStringLiteral(":displays"), displaysJson);
        update.bindValue(QStringLiteral(":id"), row.id);
        if (!update.exec()) {
            if (error != nullptr) {
                const QString message = update.lastError().text();
                *error =
                    message.isEmpty()
                        ? QStringLiteral("Migration 8 failed while converting legacy profiles.")
                        : message;
            }
            return false;
        }
    }
    return true;
}

template <typename Run, typename Fail, typename Record>
bool migrateV8(QSqlDatabase& db, const Run& run, const Fail& fail, const Record& record,
               QString* error) {
    QSqlQuery existing(db);
    if (!existing.exec(QStringLiteral(
            "SELECT 1 FROM sqlite_master WHERE type = 'table' AND name = 'layout_profiles'"))) {
        return fail();
    }
    const bool profilesExist = existing.next();
    existing.finish();
    if (profilesExist) {
        if (!migrateV8ConvertLegacyProfiles(db, run, fail, error)) {
            return false;
        }
    } else {
        return migrateV8CreateEmptyProfiles(run, record);
    }
    return record();
}

} // namespace

Database::Database(const QString& databasePath)
    : m_path(databasePath),
      m_connectionName(QStringLiteral("linux-context-%1")
                           .arg(QUuid::createUuid().toString(QUuid::WithoutBraces))) {}

Database::~Database() {
    if (m_database.isOpen()) {
        m_database.close();
    }
    if (!m_connectionName.isEmpty()) {
        m_database = QSqlDatabase();
        QSqlDatabase::removeDatabase(m_connectionName);
    }
}

bool Database::open(QString* error) {
    const QFileInfo databaseInfo(m_path);
    if (!FilePermissions::ensurePrivateDirectory(databaseInfo.absolutePath(), error)) {
        return false;
    }

    // Create sidecars before SQLite so 0600 can be applied without changing the global umask.
    const QStringList sidecars{m_path + QStringLiteral("-wal"), m_path + QStringLiteral("-shm")};
    for (const QString& sidecar : sidecars) {
        QFile sidecarFile(sidecar);
        if (!sidecarFile.open(QIODevice::WriteOnly | QIODevice::Append)) {
            qWarning().noquote() << QStringLiteral("Could not create SQLite file: %1").arg(sidecar);
            continue;
        }
        sidecarFile.close();
        FilePermissions::restrictToOwner(sidecar);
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

    restrictFilePermissions();
    return true;
}

void Database::restrictFilePermissions() {
    FilePermissions::restrictToOwner(m_path);
    FilePermissions::restrictToOwner(m_path + QStringLiteral("-wal"));
    FilePermissions::restrictToOwner(m_path + QStringLiteral("-shm"));
}

bool Database::initialize(QString* error) {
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

bool Database::applyMigrations(QString* error) {
    if (!m_database.isOpen()) {
        if (error != nullptr) {
            *error = QStringLiteral("The database is not open.");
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
    for (int version : {1, 2, 3, 4, 5, 6, 7, 8}) {
        if (std::find(appliedVersions.cbegin(), appliedVersions.cend(), version) !=
            appliedVersions.cend()) {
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

    // Migrations create the -wal/-shm files; reapply 0600 afterwards.
    restrictFilePermissions();
    return true;
}

bool Database::runMigration(int version, QString* error) {
    QSqlQuery query(m_database);
    const auto fail = [&query, error, version] {
        if (error != nullptr) {
            const QString message = query.lastError().text();
            *error =
                message.isEmpty()
                    ? QStringLiteral("Migration %1 failed with no reported reason.").arg(version)
                    : message;
        }
        return false;
    };
    const auto run = [&query, fail](const QString& sql) { return query.exec(sql) ? true : fail(); };
    const auto record = [&query, fail, version] {
        query.prepare(QStringLiteral("INSERT INTO schema_migrations (version, applied_at) "
                                     "VALUES (:version, :applied_at)"));
        query.bindValue(QStringLiteral(":version"), version);
        query.bindValue(QStringLiteral(":applied_at"), utcTimestamp());
        return query.exec() ? true : fail();
    };

    switch (version) {
    case 1:
        return migrateV1(run, record);
    case 2:
        return migrateV2(run, record);
    case 3:
        return migrateV3(run, record);
    case 4:
        return migrateV4(m_database, run, fail, record, error);
    case 5:
        return migrateV5(run, record);
    case 6:
        return migrateV6(m_database, run, fail, record);
    case 7:
        return migrateV7(run, record);
    case 8:
        return migrateV8(m_database, run, fail, record, error);
    default:
        return fail();
    }
}

QSqlDatabase Database::database() const {
    return QSqlDatabase::database(m_connectionName);
}

QString Database::path() const {
    return m_path;
}
