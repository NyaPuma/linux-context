#include "domain/automation.h"
#include "domain/layout_profile.h"
#include "domain/user_match_rule.h"
#include "domain/window_layout.h"
#include "infrastructure/database.h"
#include "infrastructure/workspace_repository.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QtTest>

namespace {

const QString kLegacyConnection = QStringLiteral("test-manual-v1");

bool isOwnerOnly(const QString& path) {
    const QFile::Permissions permissions = QFile::permissions(path);
    const QFile::Permissions forbidden = QFile::ReadGroup | QFile::WriteGroup | QFile::ExeGroup |
                                         QFile::ReadOther | QFile::WriteOther | QFile::ExeOther;
    return (permissions & (QFile::ReadOwner | QFile::WriteOwner)) ==
               (QFile::ReadOwner | QFile::WriteOwner) &&
           (permissions & forbidden) == 0;
}

bool isPrivateDirectory(const QString& path) {
    return isOwnerOnly(path) &&
           (QFile::permissions(path) & (QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner)) ==
               (QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
}

bool tableExists(QSqlDatabase database, const QString& table) {
    QSqlQuery query(database);
    query.prepare(
        QStringLiteral("SELECT 1 FROM sqlite_master WHERE type = 'table' AND name = :name"));
    query.bindValue(QStringLiteral(":name"), table);
    return query.exec() && query.next();
}

QList<int> appliedVersions(QSqlDatabase database) {
    QList<int> versions;
    QSqlQuery query(database);
    if (query.exec(QStringLiteral("SELECT version FROM schema_migrations ORDER BY version"))) {
        while (query.next()) {
            versions.append(query.value(0).toInt());
        }
    }
    return versions;
}

QStringList appliedAtStamps(QSqlDatabase database) {
    QStringList stamps;
    QSqlQuery query(database);
    if (query.exec(QStringLiteral("SELECT applied_at FROM schema_migrations ORDER BY version"))) {
        while (query.next()) {
            stamps.append(query.value(0).toString());
        }
    }
    return stamps;
}

void createHandMadeV1Database(const QString& databasePath) {
    {
        QSqlDatabase database =
            QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), kLegacyConnection);
        database.setDatabaseName(databasePath);
        if (!database.open()) {
            QFAIL(qPrintable(database.lastError().text()));
        }

        QSqlQuery query(database);
        if (!query.exec(QStringLiteral("CREATE TABLE workspaces ("
                                       "id TEXT PRIMARY KEY NOT NULL,"
                                       "name TEXT NOT NULL,"
                                       "description TEXT NOT NULL DEFAULT '',"
                                       "created_at TEXT NOT NULL)"))) {
            QFAIL(qPrintable(query.lastError().text()));
        }
        if (!query.exec(QStringLiteral(
                "INSERT INTO workspaces (id, name, description, created_at) VALUES "
                "('legacy-id', 'Legado', 'Descrição original', '2024-01-02T03:04:05.000Z'), "
                "('segundo-id', 'Segundo espaço', '', '2024-02-03T04:05:06.000Z'), "
                "('terceiro-id', 'Terceiro', 'Acentuação: São Paulo', "
                "'2024-03-04T05:06:07.000Z')"))) {
            QFAIL(qPrintable(query.lastError().text()));
        }
        database.close();
    }
    QSqlDatabase::removeDatabase(kLegacyConnection);
}

QJsonArray legacyWindows() {
    QJsonObject first;
    first.insert(QStringLiteral("windowId"), QStringLiteral("0xabc"));
    first.insert(QStringLiteral("x"), 10);
    first.insert(QStringLiteral("y"), 20);
    first.insert(QStringLiteral("width"), 800);
    first.insert(QStringLiteral("height"), 600);
    first.insert(QStringLiteral("desktop"), 1);
    first.insert(QStringLiteral("screen"), 2);

    QJsonObject second;
    second.insert(QStringLiteral("windowId"), QStringLiteral("0xdef"));
    second.insert(QStringLiteral("x"), 30);
    second.insert(QStringLiteral("y"), 40);
    second.insert(QStringLiteral("width"), 640);
    second.insert(QStringLiteral("height"), 480);
    second.insert(QStringLiteral("desktop"), -1);
    second.insert(QStringLiteral("screen"), 0);
    second.insert(QStringLiteral("extra"), QStringLiteral("preservado"));

    return QJsonArray{first, second};
}

// Cria uma base de dados já no esquema 3 ou 4, com um layout legado guardado.
void createV3LayoutDatabase(const QString& databasePath, bool blockRewrite = false, bool v4 = false,
                            bool blockMigration5 = false, bool corruptLayout = false) {
    const QString connection = QStringLiteral("test-v3-layout");
    {
        QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection);
        database.setDatabaseName(databasePath);
        if (!database.open()) {
            QFAIL(qPrintable(database.lastError().text()));
        }

        QSqlQuery query(database);
        const QStringList statements{
            QStringLiteral("CREATE TABLE workspaces ("
                           "id TEXT PRIMARY KEY NOT NULL, name TEXT NOT NULL, "
                           "description TEXT NOT NULL DEFAULT '', created_at TEXT NOT NULL, "
                           "icon_name TEXT NOT NULL DEFAULT '', accent_color TEXT NOT NULL DEFAULT "
                           "'', tags TEXT NOT NULL DEFAULT '[]', favorite INTEGER NOT NULL DEFAULT "
                           "0, archived INTEGER NOT NULL DEFAULT 0, sort_order INTEGER NOT NULL "
                           "DEFAULT 0, updated_at TEXT NOT NULL DEFAULT '')"),
            QStringLiteral("CREATE TABLE window_layouts ("
                           "id TEXT PRIMARY KEY NOT NULL, workspace_id TEXT NOT NULL, "
                           "name TEXT NOT NULL DEFAULT '', windows TEXT NOT NULL DEFAULT '[]', "
                           "FOREIGN KEY (workspace_id) REFERENCES workspaces (id) ON DELETE "
                           "CASCADE)"),
            QStringLiteral("CREATE TABLE schema_migrations ("
                           "version INTEGER PRIMARY KEY, applied_at TEXT)"),
        };
        for (const QString& statement : statements) {
            if (!query.exec(statement)) {
                QFAIL(qPrintable(query.lastError().text()));
            }
        }
        if (v4 && !query.exec(QStringLiteral("ALTER TABLE window_layouts ADD COLUMN "
                                             "identity_version INTEGER NOT NULL DEFAULT 0"))) {
            QFAIL(qPrintable(query.lastError().text()));
        }
        query.prepare(QStringLiteral("INSERT INTO schema_migrations (version, applied_at) "
                                     "VALUES (:version, '2024-01-01T00:00:00.000Z')"));
        for (int version : (v4 ? QList<int>{1, 2, 3, 4} : QList<int>{1, 2, 3})) {
            query.bindValue(QStringLiteral(":version"), version);
            if (!query.exec()) {
                QFAIL(qPrintable(query.lastError().text()));
            }
        }
        if (!query.exec(QStringLiteral("INSERT INTO workspaces (id, name, created_at) VALUES "
                                       "('legacy-id', 'Legado', '2024-01-02T03:04:05.000Z')"))) {
            QFAIL(qPrintable(query.lastError().text()));
        }
        query.prepare(QStringLiteral("INSERT INTO window_layouts (id, workspace_id, name, windows) "
                                     "VALUES ('legacy-layout', 'legacy-id', 'Antigo', :windows)"));
        query.bindValue(
            QStringLiteral(":windows"),
            corruptLayout
                ? QStringLiteral("{ disposição corrompida")
                : QString::fromUtf8(QJsonDocument(legacyWindows()).toJson(QJsonDocument::Compact)));
        if (!query.exec()) {
            QFAIL(qPrintable(query.lastError().text()));
        }
        if (v4 && !query.exec(QStringLiteral("UPDATE window_layouts SET identity_version = 1"))) {
            QFAIL(qPrintable(query.lastError().text()));
        }
        if (blockMigration5 &&
            !query.exec(QStringLiteral(
                "CREATE TRIGGER block_migration5 BEFORE INSERT ON schema_migrations "
                "WHEN NEW.version = 5 BEGIN SELECT RAISE(ABORT, 'migração 5 bloqueada'); END"))) {
            QFAIL(qPrintable(query.lastError().text()));
        }
        if (blockRewrite &&
            !query.exec(QStringLiteral(
                "CREATE TRIGGER block_identity_rewrite BEFORE UPDATE ON window_layouts "
                "BEGIN SELECT RAISE(ABORT, 'reescrita bloqueada'); END"))) {
            QFAIL(qPrintable(query.lastError().text()));
        }
        database.close();
    }
    QSqlDatabase::removeDatabase(connection);
}

QJsonArray storedLegacyWindows(QSqlDatabase database) {
    QSqlQuery query(database);
    if (!query.exec(QStringLiteral("SELECT windows FROM window_layouts "
                                   "WHERE id = 'legacy-layout'")) ||
        !query.next()) {
        return {};
    }
    return QJsonDocument::fromJson(query.value(0).toString().toUtf8()).array();
}

QString storedLegacyWindowsText(QSqlDatabase database) {
    QSqlQuery query(database);
    if (!query.exec(QStringLiteral("SELECT windows FROM window_layouts "
                                   "WHERE id = 'legacy-layout'")) ||
        !query.next()) {
        return {};
    }
    return query.value(0).toString();
}

bool columnExists(QSqlDatabase database, const QString& table, const QString& column) {
    QSqlQuery query(database);
    if (!query.exec(QStringLiteral("PRAGMA table_info(") + table + QStringLiteral(")"))) {
        return false;
    }
    while (query.next()) {
        if (query.value(1).toString() == column) {
            return true;
        }
    }
    return false;
}

QMap<QString, QString> columnTypes(QSqlDatabase database, const QString& table) {
    QMap<QString, QString> types;
    QSqlQuery query(database);
    if (!query.exec(QStringLiteral("PRAGMA table_info(") + table + QStringLiteral(")"))) {
        return types;
    }
    while (query.next()) {
        types.insert(query.value(1).toString(), query.value(2).toString());
    }
    return types;
}

int rowCount(QSqlDatabase database, const QString& table) {
    QSqlQuery query(database);
    if (!query.exec(QStringLiteral("SELECT COUNT(*) FROM ") + table) || !query.next()) {
        return -1;
    }
    return query.value(0).toInt();
}

void createBlockedMigrationDatabase(const QString& databasePath) {
    const QString connection = QStringLiteral("test-blocked-migration");
    {
        QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection);
        database.setDatabaseName(databasePath);
        if (!database.open()) {
            QFAIL(qPrintable(database.lastError().text()));
        }
        QSqlQuery query(database);
        if (!query.exec(QStringLiteral("CREATE TABLE schema_migrations ("
                                       "version INTEGER PRIMARY KEY, applied_at TEXT)")) ||
            !query.exec(
                QStringLiteral("CREATE TRIGGER block_migration BEFORE INSERT ON schema_migrations "
                               "BEGIN SELECT RAISE(ABORT, 'migração bloqueada'); END"))) {
            QFAIL(qPrintable(query.lastError().text()));
        }
        database.close();
    }
    QSqlDatabase::removeDatabase(connection);
}

// Base de dados já no esquema 5, com uma automatização guardada antes das variáveis existirem.
void createV5AutomationDatabase(const QString& databasePath, bool blockMigration6 = false) {
    const QString connection = QStringLiteral("test-v5-automation");
    {
        QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection);
        database.setDatabaseName(databasePath);
        if (!database.open()) {
            QFAIL(qPrintable(database.lastError().text()));
        }
        QSqlQuery query(database);
        const QStringList statements{
            QStringLiteral("CREATE TABLE workspaces ("
                           "id TEXT PRIMARY KEY NOT NULL, name TEXT NOT NULL, "
                           "description TEXT NOT NULL DEFAULT '', created_at TEXT NOT NULL, "
                           "icon_name TEXT NOT NULL DEFAULT '', accent_color TEXT NOT NULL DEFAULT "
                           "'', tags TEXT NOT NULL DEFAULT '[]', favorite INTEGER NOT NULL DEFAULT "
                           "0, archived INTEGER NOT NULL DEFAULT 0, sort_order INTEGER NOT NULL "
                           "DEFAULT 0, updated_at TEXT NOT NULL DEFAULT '')"),
            QStringLiteral("CREATE TABLE automations ("
                           "id TEXT PRIMARY KEY NOT NULL, workspace_id TEXT NOT NULL, "
                           "name TEXT NOT NULL DEFAULT '', trigger TEXT NOT NULL DEFAULT '', "
                           "enabled INTEGER NOT NULL DEFAULT 1, "
                           "actions TEXT NOT NULL DEFAULT '[]', "
                           "FOREIGN KEY (workspace_id) REFERENCES workspaces (id) ON DELETE "
                           "CASCADE)"),
            QStringLiteral("CREATE TABLE schema_migrations ("
                           "version INTEGER PRIMARY KEY, applied_at TEXT)"),
        };
        for (const QString& statement : statements) {
            if (!query.exec(statement)) {
                QFAIL(qPrintable(query.lastError().text()));
            }
        }
        query.prepare(QStringLiteral("INSERT INTO schema_migrations (version, applied_at) "
                                     "VALUES (:version, '2024-01-01T00:00:00.000Z')"));
        for (int version : {1, 2, 3, 4, 5}) {
            query.bindValue(QStringLiteral(":version"), version);
            if (!query.exec()) {
                QFAIL(qPrintable(query.lastError().text()));
            }
        }
        if (!query.exec(QStringLiteral("INSERT INTO workspaces (id, name, created_at) VALUES "
                                       "('legacy-id', 'Legado', '2024-01-02T03:04:05.000Z')")) ||
            !query.exec(QStringLiteral(
                "INSERT INTO automations (id, workspace_id, name, trigger, enabled, actions) "
                "VALUES ('legacy-auto', 'legacy-id', 'Antiga', 'manual', 1, '[{\"id\":\"a\",\"type"
                "\":\"delay\",\"target\":\"\",\"delayMs\":10}]')"))) {
            QFAIL(qPrintable(query.lastError().text()));
        }
        if (blockMigration6 &&
            !query.exec(QStringLiteral(
                "CREATE TRIGGER block_migration6 BEFORE INSERT ON schema_migrations "
                "WHEN NEW.version = 6 BEGIN SELECT RAISE(ABORT, 'migração 6 bloqueada'); END"))) {
            QFAIL(qPrintable(query.lastError().text()));
        }
        database.close();
    }
    QSqlDatabase::removeDatabase(connection);
}

// Base de dados já no esquema 6, com um registo de histórico sem colunas de origem.
void createV6HistoryDatabase(const QString& databasePath) {
    const QString connection = QStringLiteral("test-v6-history");
    {
        QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection);
        database.setDatabaseName(databasePath);
        if (!database.open()) {
            QFAIL(qPrintable(database.lastError().text()));
        }
        QSqlQuery query(database);
        const QStringList statements{
            QStringLiteral("CREATE TABLE automation_history ("
                           "id TEXT PRIMARY KEY NOT NULL,"
                           "started_at TEXT NOT NULL,"
                           "finished_at TEXT NOT NULL,"
                           "status TEXT NOT NULL,"
                           "log TEXT NOT NULL DEFAULT '[]')"),
            QStringLiteral("CREATE TABLE schema_migrations ("
                           "version INTEGER PRIMARY KEY, applied_at TEXT)"),
        };
        for (const QString& statement : statements) {
            if (!query.exec(statement)) {
                QFAIL(qPrintable(query.lastError().text()));
            }
        }
        query.prepare(QStringLiteral("INSERT INTO schema_migrations (version, applied_at) "
                                     "VALUES (:version, '2024-01-01T00:00:00.000Z')"));
        for (int version : {1, 2, 3, 4, 5, 6}) {
            query.bindValue(QStringLiteral(":version"), version);
            if (!query.exec()) {
                QFAIL(qPrintable(query.lastError().text()));
            }
        }
        if (!query.exec(QStringLiteral(
                "INSERT INTO automation_history (id, started_at, finished_at, status, log) VALUES "
                "('legado', '2024-01-01T00:00:00.000Z', '2024-01-01T00:00:01.000Z', 'Completed', "
                "'[\"linha antiga\"]')"))) {
            QFAIL(qPrintable(query.lastError().text()));
        }
        database.close();
    }
    QSqlDatabase::removeDatabase(connection);
}

// Base de dados já no esquema 7, com um perfil legado sem coluna displays.
void createV7LayoutProfileDatabase(const QString& databasePath, bool blockMigration8 = false) {
    const QString connection = QStringLiteral("test-v7-layout-profile");
    {
        QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection);
        database.setDatabaseName(databasePath);
        if (!database.open()) {
            QFAIL(qPrintable(database.lastError().text()));
        }
        QSqlQuery query(database);
        const QStringList statements{
            QStringLiteral("CREATE TABLE workspaces ("
                           "id TEXT PRIMARY KEY NOT NULL, name TEXT NOT NULL, "
                           "description TEXT NOT NULL DEFAULT '', created_at TEXT NOT NULL, "
                           "icon_name TEXT NOT NULL DEFAULT '', accent_color TEXT NOT NULL DEFAULT "
                           "'', tags TEXT NOT NULL DEFAULT '[]', favorite INTEGER NOT NULL DEFAULT "
                           "0, archived INTEGER NOT NULL DEFAULT 0, sort_order INTEGER NOT NULL "
                           "DEFAULT 0, updated_at TEXT NOT NULL DEFAULT '')"),
            QStringLiteral("CREATE TABLE layout_profiles ("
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
                           "CASCADE)"),
            QStringLiteral("CREATE TABLE schema_migrations ("
                           "version INTEGER PRIMARY KEY, applied_at TEXT)"),
        };
        for (const QString& statement : statements) {
            if (!query.exec(statement)) {
                QFAIL(qPrintable(query.lastError().text()));
            }
        }
        query.prepare(QStringLiteral("INSERT INTO schema_migrations (version, applied_at) "
                                     "VALUES (:version, '2024-01-01T00:00:00.000Z')"));
        for (int version : {1, 2, 3, 4, 5, 6, 7}) {
            query.bindValue(QStringLiteral(":version"), version);
            if (!query.exec()) {
                QFAIL(qPrintable(query.lastError().text()));
            }
        }
        if (!query.exec(QStringLiteral("INSERT INTO workspaces (id, name, created_at) VALUES "
                                       "('ws-legacy', 'Legado', '2024-01-02T03:04:05.000Z')")) ||
            !query.exec(QStringLiteral(
                "INSERT INTO layout_profiles (id, workspace_id, name, output_key, output_serial, "
                "width, height, scale_percent, is_default, rules) VALUES "
                "('profile-legacy', 'ws-legacy', 'Perfil', 'eDP-1', 'SER123', 1920, 1080, 125, "
                "1, '[]')"))) {
            QFAIL(qPrintable(query.lastError().text()));
        }
        if (blockMigration8 &&
            !query.exec(QStringLiteral(
                "CREATE TRIGGER block_migration8 BEFORE INSERT ON schema_migrations "
                "WHEN NEW.version = 8 BEGIN SELECT RAISE(ABORT, 'migração 8 bloqueada'); END"))) {
            QFAIL(qPrintable(query.lastError().text()));
        }
        database.close();
    }
    QSqlDatabase::removeDatabase(connection);
}

} // namespace

class SchemaMigrationsTest final : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void migratesHandMadeV1DatabaseToV2WithoutDataLoss();
    void migrationIsIdempotent();
    void freshDatabaseReceivesAllMigrations();
    void createsV2Tables();
    void v2TablesEnforceWorkspaceForeignKey();
    void addsWorkspaceColumnsWithDefaults();
    void opensNamedConnectionWithPragmasAndPath();
    void workspaceRepositoryUsesExtendedModelOnDatabase();
    void migrationFailureReportsRealCause();
    void migratesLegacyLayoutToV4WithoutDataLoss();
    void migration4RollsBackOnFailure();
    void migration5CreatesProfileAndRuleTablesWithCascade();
    void migration5PreservesV4Data();
    void migration5RollsBackOnFailure();
    void profilesSurviveWindowLayoutRecapture();
    void migration6CreatesAutomationTablesAndColumnsWithCascade();
    void migration6PreservesV5AutomationsAsLegacy();
    void migration6RollsBackOnFailure();
    void migration7AddsRunSourceColumnsWithDefaults();
    void migration7PreservesLegacyHistory();
    void migration8AddsDisplaysColumnAndConvertsLegacyProfiles();
    void migration8RollsBackOnFailure();
    void upgradesRepresentativeV1DatabaseThroughV8();
    void recoversFromCorruptLayoutRowWithRollback();
    void databaseFilesAreOwnerOnly();
    void symlinkedDataDirectoryIsRejected();
};

void SchemaMigrationsTest::migratesHandMadeV1DatabaseToV2WithoutDataLoss() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString databasePath = temporaryDirectory.filePath(QStringLiteral("legacy.sqlite3"));
    createHandMadeV1Database(databasePath);

    Database database(databasePath);
    QString error;
    QVERIFY2(database.initialize(&error), qPrintable(error));

    QCOMPARE(appliedVersions(database.database()), (QList<int>{1, 2, 3, 4, 5, 6, 7, 8}));

    QSqlQuery query(database.database());
    QVERIFY(query.exec(
        QStringLiteral("SELECT id, name, description, created_at, icon_name, accent_color, tags, "
                       "favorite, archived, "
                       "sort_order, updated_at FROM workspaces WHERE id = 'legacy-id'")));
    QVERIFY(query.next());
    QCOMPARE(query.value(0).toString(), QStringLiteral("legacy-id"));
    QCOMPARE(query.value(1).toString(), QStringLiteral("Legado"));
    QCOMPARE(query.value(2).toString(), QStringLiteral("Descrição original"));
    QCOMPARE(query.value(3).toString(), QStringLiteral("2024-01-02T03:04:05.000Z"));
    QCOMPARE(query.value(4).toString(), QStringLiteral(""));
    QCOMPARE(query.value(5).toString(), QStringLiteral(""));
    QCOMPARE(query.value(6).toString(), QStringLiteral("[]"));
    QCOMPARE(query.value(7).toInt(), 0);
    QCOMPARE(query.value(8).toInt(), 0);
    QCOMPARE(query.value(9).toInt(), 0);
    QVERIFY(!query.next());
}

void SchemaMigrationsTest::migrationIsIdempotent() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString databasePath = temporaryDirectory.filePath(QStringLiteral("idempotent.sqlite3"));

    Database database(databasePath);
    QString error;
    QVERIFY2(database.initialize(&error), qPrintable(error));

    QSqlQuery query(database.database());
    QVERIFY(query.exec(
        QStringLiteral("INSERT INTO workspaces (id, name, description, created_at) VALUES ("
                       "'kept', 'Mantido', '', '2024-05-06T07:08:09.000Z')")));

    const QStringList stampsBefore = appliedAtStamps(database.database());

    QVERIFY2(database.initialize(&error), qPrintable(error));
    QVERIFY2(database.applyMigrations(&error), qPrintable(error));

    QCOMPARE(appliedVersions(database.database()), (QList<int>{1, 2, 3, 4, 5, 6, 7, 8}));
    QCOMPARE(appliedAtStamps(database.database()), stampsBefore);

    QSqlQuery countQuery(database.database());
    QVERIFY(countQuery.exec(QStringLiteral("SELECT COUNT(*) FROM workspaces WHERE id = 'kept'")));
    QVERIFY(countQuery.next());
    QCOMPARE(countQuery.value(0).toInt(), 1);
}

void SchemaMigrationsTest::freshDatabaseReceivesAllMigrations() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    Database database(temporaryDirectory.filePath(QStringLiteral("fresh.sqlite3")));
    QString error;
    QVERIFY2(database.open(&error), qPrintable(error));
    QVERIFY2(database.applyMigrations(&error), qPrintable(error));

    QCOMPARE(appliedVersions(database.database()), (QList<int>{1, 2, 3, 4, 5, 6, 7, 8}));
    QVERIFY(tableExists(database.database(), QStringLiteral("workspaces")));
    QVERIFY(tableExists(database.database(), QStringLiteral("schema_migrations")));

    QSqlQuery query(database.database());
    QVERIFY(
        query.exec(QStringLiteral("SELECT applied_at FROM schema_migrations ORDER BY version")));
    while (query.next()) {
        QVERIFY(!query.value(0).toString().isEmpty());
        QCOMPARE(QDateTime::fromString(query.value(0).toString(), Qt::ISODateWithMs).timeSpec(),
                 Qt::UTC);
    }
}

void SchemaMigrationsTest::createsV2Tables() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    Database database(temporaryDirectory.filePath(QStringLiteral("v2.sqlite3")));
    QString error;
    QVERIFY2(database.initialize(&error), qPrintable(error));

    QVERIFY(tableExists(database.database(), QStringLiteral("launch_entries")));
    QVERIFY(tableExists(database.database(), QStringLiteral("window_layouts")));
    QVERIFY(tableExists(database.database(), QStringLiteral("automations")));
}

void SchemaMigrationsTest::v2TablesEnforceWorkspaceForeignKey() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    Database database(temporaryDirectory.filePath(QStringLiteral("foreign-keys.sqlite3")));
    QString error;
    QVERIFY2(database.initialize(&error), qPrintable(error));

    const QStringList fkTables = {
        QStringLiteral("launch_entries"),
        QStringLiteral("window_layouts"),
        QStringLiteral("automations"),
    };

    for (const QString& table : fkTables) {
        QSqlQuery query(database.database());
        const QString pragmaQuery =
            QStringLiteral("PRAGMA foreign_key_list(") + table + QStringLiteral(")");
        QVERIFY(query.exec(pragmaQuery));

        QStringList foreignTables;
        QStringList onDeletes;
        while (query.next()) {
            foreignTables.append(query.value(2).toString());
            onDeletes.append(query.value(6).toString());
        }

        QCOMPARE(foreignTables.size(), 1);
        QCOMPARE(foreignTables.constFirst(), QStringLiteral("workspaces"));
        QCOMPARE(onDeletes.constFirst(), QStringLiteral("CASCADE"));
    }
}

void SchemaMigrationsTest::addsWorkspaceColumnsWithDefaults() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    Database database(temporaryDirectory.filePath(QStringLiteral("columns.sqlite3")));
    QString error;
    QVERIFY2(database.initialize(&error), qPrintable(error));

    QSqlQuery insert(database.database());
    QVERIFY(insert.exec(QStringLiteral("INSERT INTO workspaces (id, name, created_at) VALUES "
                                       "('minimal', 'Mínimo', '2024-01-01T00:00:00.000Z')")));

    QSqlQuery query(database.database());
    QVERIFY(query.exec(QStringLiteral("SELECT description, icon_name, accent_color, tags, "
                                      "favorite, archived, sort_order FROM workspaces "
                                      "WHERE id = 'minimal'")));
    QVERIFY(query.next());
    QCOMPARE(query.value(0).toString(), QStringLiteral(""));   // description
    QCOMPARE(query.value(1).toString(), QStringLiteral(""));   // icon_name
    QCOMPARE(query.value(2).toString(), QStringLiteral(""));   // accent_color
    QCOMPARE(query.value(3).toString(), QStringLiteral("[]")); // tags
    QCOMPARE(query.value(4).toInt(), 0);                       // favorite
    QCOMPARE(query.value(5).toInt(), 0);                       // archived
    QCOMPARE(query.value(6).toInt(), 0);                       // sort_order

    QSqlQuery pragma(database.database());
    QVERIFY(pragma.exec(QStringLiteral("PRAGMA table_info(workspaces)")));
    QStringList columns;
    while (pragma.next()) {
        columns.append(pragma.value(1).toString());
    }
    const QStringList expected = {
        QStringLiteral("id"),         QStringLiteral("name"),       QStringLiteral("description"),
        QStringLiteral("created_at"), QStringLiteral("icon_name"),  QStringLiteral("accent_color"),
        QStringLiteral("tags"),       QStringLiteral("favorite"),   QStringLiteral("archived"),
        QStringLiteral("sort_order"), QStringLiteral("updated_at"),
    };
    for (const QString& column : expected) {
        QVERIFY2(columns.contains(column), qPrintable(column));
    }
}

void SchemaMigrationsTest::opensNamedConnectionWithPragmasAndPath() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString databasePath = temporaryDirectory.filePath(QStringLiteral("pragmas.sqlite3"));

    Database database(databasePath);
    QString error;
    QVERIFY2(database.open(&error), qPrintable(error));

    QCOMPARE(database.path(), databasePath);
    QVERIFY(database.database().isOpen());
    QVERIFY(!database.database().connectionName().isEmpty());
    QVERIFY(database.database().connectionName() != QSqlDatabase::defaultConnectionName());

    QSqlQuery foreignKeys(database.database());
    QVERIFY(foreignKeys.exec(QStringLiteral("PRAGMA foreign_keys")));
    QVERIFY(foreignKeys.next());
    QCOMPARE(foreignKeys.value(0).toInt(), 1);

    QSqlQuery journalMode(database.database());
    QVERIFY(journalMode.exec(QStringLiteral("PRAGMA journal_mode")));
    QVERIFY(journalMode.next());
    QCOMPARE(journalMode.value(0).toString().toLower(), QStringLiteral("wal"));
}

void SchemaMigrationsTest::workspaceRepositoryUsesExtendedModelOnDatabase() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    Database database(temporaryDirectory.filePath(QStringLiteral("repository.sqlite3")));
    QString error;
    QVERIFY2(database.initialize(&error), qPrintable(error));

    WorkspaceRepository repository(&database);
    QVERIFY2(repository.initialize(&error), qPrintable(error));

    const auto created = repository.create(QStringLiteral("Contexto"), QString(), &error);
    QVERIFY2(created.has_value(), qPrintable(error));
    QCOMPARE(created->description, QStringLiteral(""));
    QCOMPARE(created->iconName, QStringLiteral(""));
    QCOMPARE(created->accentColor, QStringLiteral(""));
    QCOMPARE(created->tags, QStringList());
    QVERIFY(!created->favorite);
    QVERIFY(!created->archived);
    QCOMPARE(created->sortOrder, 0);
    QVERIFY(created->updatedAt.isValid());
    QCOMPARE(created->updatedAt.timeSpec(), Qt::UTC);

    const QList<Workspace> workspaces = repository.listAll(&error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(workspaces.size(), 1);
    QCOMPARE(workspaces.constFirst().iconName, QStringLiteral(""));
    QCOMPARE(workspaces.constFirst().accentColor, QStringLiteral(""));
    QCOMPARE(workspaces.constFirst().tags, QStringList());
    QVERIFY(!workspaces.constFirst().favorite);
    QVERIFY(!workspaces.constFirst().archived);
    QCOMPARE(workspaces.constFirst().sortOrder, 0);
    QVERIFY(workspaces.constFirst().updatedAt.isValid());
    QCOMPARE(workspaces.constFirst().updatedAt, created->updatedAt);
}

void SchemaMigrationsTest::migrationFailureReportsRealCause() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString databasePath = temporaryDirectory.filePath(QStringLiteral("bloqueada.sqlite3"));
    createBlockedMigrationDatabase(databasePath);

    Database database(databasePath);
    QString error;
    QVERIFY(!database.initialize(&error));
    QVERIFY2(!error.isEmpty(), "a migração falhada tem de indicar o motivo");
    QVERIFY2(error.contains(QStringLiteral("migração bloqueada")), qPrintable(error));
}

void SchemaMigrationsTest::migratesLegacyLayoutToV4WithoutDataLoss() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString databasePath =
        temporaryDirectory.filePath(QStringLiteral("legacy-layout.sqlite3"));
    const QString originalJson =
        QString::fromUtf8(QJsonDocument(legacyWindows()).toJson(QJsonDocument::Compact));
    createV3LayoutDatabase(databasePath);

    Database database(databasePath);
    QString error;
    QVERIFY2(database.initialize(&error), qPrintable(error));
    QCOMPARE(appliedVersions(database.database()), (QList<int>{1, 2, 3, 4, 5, 6, 7, 8}));
    QVERIFY(columnExists(database.database(), QStringLiteral("window_layouts"),
                         QStringLiteral("identity_version")));

    QSqlQuery columnQuery(database.database());
    QVERIFY(columnQuery.exec(QStringLiteral("PRAGMA table_info(window_layouts)")));
    bool found = false;
    while (columnQuery.next()) {
        if (columnQuery.value(1).toString() == QStringLiteral("identity_version")) {
            found = true;
            QCOMPARE(columnQuery.value(2).toString(), QStringLiteral("INTEGER"));
            QCOMPARE(columnQuery.value(3).toInt(), 1);
            QCOMPARE(columnQuery.value(4).toString(), QStringLiteral("0"));
        }
    }
    QVERIFY(found);

    QSqlQuery versionQuery(database.database());
    QVERIFY(versionQuery.exec(
        QStringLiteral("SELECT identity_version FROM window_layouts WHERE id = 'legacy-layout'")));
    QVERIFY(versionQuery.next());
    QCOMPARE(versionQuery.value(0).toInt(), 1);

    const QJsonArray windows = storedLegacyWindows(database.database());
    const QJsonArray original = QJsonDocument::fromJson(originalJson.toUtf8()).array();
    QCOMPARE(windows.size(), original.size());
    for (qsizetype index = 0; index < windows.size(); ++index) {
        const QJsonObject window = windows.at(index).toObject();
        const QJsonObject before = original.at(index).toObject();
        for (auto it = before.constBegin(); it != before.constEnd(); ++it) {
            QCOMPARE(window.value(it.key()), it.value());
        }
        const QJsonObject selector = window.value(QStringLiteral("selector")).toObject();
        QVERIFY(window.contains(QStringLiteral("selector")));
        QCOMPARE(selector.value(QStringLiteral("legacyWindowId")).toString(),
                 before.value(QStringLiteral("windowId")).toString());
    }
}

void SchemaMigrationsTest::migration4RollsBackOnFailure() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString databasePath =
        temporaryDirectory.filePath(QStringLiteral("blocked-identity.sqlite3"));
    const QString originalJson =
        QString::fromUtf8(QJsonDocument(legacyWindows()).toJson(QJsonDocument::Compact));
    createV3LayoutDatabase(databasePath, true);

    Database database(databasePath);
    QString error;
    QVERIFY(!database.initialize(&error));
    QVERIFY2(error.contains(QStringLiteral("reescrita bloqueada")), qPrintable(error));
    QCOMPARE(appliedVersions(database.database()), (QList<int>{1, 2, 3}));
    QVERIFY(!columnExists(database.database(), QStringLiteral("window_layouts"),
                          QStringLiteral("identity_version")));
    QCOMPARE(storedLegacyWindowsText(database.database()), originalJson);
}

void SchemaMigrationsTest::migration5CreatesProfileAndRuleTablesWithCascade() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    Database database(temporaryDirectory.filePath(QStringLiteral("schema5.sqlite3")));
    QString error;
    QVERIFY2(database.initialize(&error), qPrintable(error));
    QCOMPARE(appliedVersions(database.database()), (QList<int>{1, 2, 3, 4, 5, 6, 7, 8}));
    QVERIFY(tableExists(database.database(), QStringLiteral("layout_profiles")));
    QVERIFY(tableExists(database.database(), QStringLiteral("match_rules")));

    const QMap<QString, QString> profileTypes =
        columnTypes(database.database(), QStringLiteral("layout_profiles"));
    QCOMPARE(profileTypes.value(QStringLiteral("workspace_id")), QStringLiteral("TEXT"));
    QCOMPARE(profileTypes.value(QStringLiteral("output_key")), QStringLiteral("TEXT"));
    QCOMPARE(profileTypes.value(QStringLiteral("output_serial")), QStringLiteral("TEXT"));
    QCOMPARE(profileTypes.value(QStringLiteral("width")), QStringLiteral("INTEGER"));
    QCOMPARE(profileTypes.value(QStringLiteral("height")), QStringLiteral("INTEGER"));
    QCOMPARE(profileTypes.value(QStringLiteral("scale_percent")), QStringLiteral("INTEGER"));
    QCOMPARE(profileTypes.value(QStringLiteral("is_default")), QStringLiteral("INTEGER"));
    QCOMPARE(profileTypes.value(QStringLiteral("rules")), QStringLiteral("TEXT"));

    const QMap<QString, QString> ruleTypes =
        columnTypes(database.database(), QStringLiteral("match_rules"));
    QCOMPARE(ruleTypes.value(QStringLiteral("workspace_id")), QStringLiteral("TEXT"));
    QCOMPARE(ruleTypes.value(QStringLiteral("resource_class")), QStringLiteral("TEXT"));
    QCOMPARE(ruleTypes.value(QStringLiteral("normalized_title")), QStringLiteral("TEXT"));
    QCOMPARE(ruleTypes.value(QStringLiteral("enabled")), QStringLiteral("INTEGER"));

    for (const QString& table :
         {QStringLiteral("layout_profiles"), QStringLiteral("match_rules")}) {
        QSqlQuery query(database.database());
        QVERIFY(
            query.exec(QStringLiteral("PRAGMA foreign_key_list(") + table + QStringLiteral(")")));
        QStringList foreignTables;
        QStringList onDeletes;
        while (query.next()) {
            foreignTables.append(query.value(2).toString());
            onDeletes.append(query.value(6).toString());
        }
        QCOMPARE(foreignTables, QStringList{QStringLiteral("workspaces")});
        QCOMPARE(onDeletes, QStringList{QStringLiteral("CASCADE")});
    }

    QSqlQuery insert(database.database());
    QVERIFY(insert.exec(QStringLiteral("INSERT INTO workspaces (id, name, created_at) VALUES "
                                       "('ws1', 'Um', '2026-01-01T00:00:00.000Z')")));
    QVERIFY(insert.exec(QStringLiteral(
        "INSERT INTO layout_profiles (id, workspace_id, name, output_key, output_serial, width, "
        "height, scale_percent, is_default, rules) VALUES "
        "('p1', 'ws1', 'Perfil', 'eDP-1', 'SER-1', 1920, 1080, 125, 1, '[]')")));
    QVERIFY(insert.exec(QStringLiteral(
        "INSERT INTO match_rules (id, workspace_id, desktop_file_name, resource_class, "
        "window_role, normalized_title, output_name, enabled) VALUES "
        "('r1', 'ws1', 'org.kde.kate', 'kate', 'mainWindow', 'untitled kate', 'eDP-1', 1)")));

    QVERIFY(insert.exec(QStringLiteral("DELETE FROM workspaces WHERE id = 'ws1'")));
    QCOMPARE(rowCount(database.database(), QStringLiteral("layout_profiles")), 0);
    QCOMPARE(rowCount(database.database(), QStringLiteral("match_rules")), 0);
}

void SchemaMigrationsTest::migration5PreservesV4Data() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString databasePath =
        temporaryDirectory.filePath(QStringLiteral("v4-preserved.sqlite3"));
    const QString originalJson =
        QString::fromUtf8(QJsonDocument(legacyWindows()).toJson(QJsonDocument::Compact));
    createV3LayoutDatabase(databasePath, false, true);

    Database database(databasePath);
    QString error;
    QVERIFY2(database.initialize(&error), qPrintable(error));
    QCOMPARE(appliedVersions(database.database()), (QList<int>{1, 2, 3, 4, 5, 6, 7, 8}));
    QVERIFY(columnExists(database.database(), QStringLiteral("window_layouts"),
                         QStringLiteral("identity_version")));
    QCOMPARE(storedLegacyWindowsText(database.database()), originalJson);

    QSqlQuery query(database.database());
    QVERIFY(query.exec(
        QStringLiteral("SELECT identity_version FROM window_layouts WHERE id = 'legacy-layout'")));
    QVERIFY(query.next());
    QCOMPARE(query.value(0).toInt(), 1);

    const QJsonArray windows = storedLegacyWindows(database.database());
    QCOMPARE(windows.size(), 2);
}

void SchemaMigrationsTest::migration5RollsBackOnFailure() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString databasePath = temporaryDirectory.filePath(QStringLiteral("v5-blocked.sqlite3"));
    const QString originalJson =
        QString::fromUtf8(QJsonDocument(legacyWindows()).toJson(QJsonDocument::Compact));
    createV3LayoutDatabase(databasePath, false, true, true);

    Database database(databasePath);
    QString error;
    QVERIFY(!database.initialize(&error));
    QVERIFY2(error.contains(QStringLiteral("migração 5 bloqueada")), qPrintable(error));
    QCOMPARE(appliedVersions(database.database()), (QList<int>{1, 2, 3, 4}));
    QVERIFY(!tableExists(database.database(), QStringLiteral("layout_profiles")));
    QVERIFY(!tableExists(database.database(), QStringLiteral("match_rules")));
    QCOMPARE(storedLegacyWindowsText(database.database()), originalJson);
}

void SchemaMigrationsTest::profilesSurviveWindowLayoutRecapture() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    Database database(temporaryDirectory.filePath(QStringLiteral("recapture.sqlite3")));
    QString error;
    QVERIFY2(database.initialize(&error), qPrintable(error));
    WorkspaceRepository repository(&database);
    QVERIFY2(repository.initialize(&error), qPrintable(error));

    const auto first = repository.create(QStringLiteral("Primeiro"), QString(), &error);
    QVERIFY2(first.has_value(), qPrintable(error));
    const auto second = repository.create(QStringLiteral("Segundo"), QString(), &error);
    QVERIFY2(second.has_value(), qPrintable(error));

    WindowRule rule;
    rule.windowId = QStringLiteral("janela-1");
    rule.x = 10;
    rule.y = 20;
    rule.width = 800;
    rule.height = 600;

    LayoutProfile profileA;
    profileA.id = QStringLiteral("perfil-a");
    profileA.workspaceId = first->id;
    profileA.name = QStringLiteral("Portátil");
    profileA.outputKey = QStringLiteral("eDP-1");
    profileA.outputSerial = QStringLiteral("SER-A");
    profileA.width = 1920;
    profileA.height = 1080;
    profileA.scalePercent = 125;
    profileA.isDefault = true;
    profileA.rules = {rule};

    LayoutProfile profileB = profileA;
    profileB.id = QStringLiteral("perfil-b");
    profileB.workspaceId = second->id;
    profileB.name = QStringLiteral("Monitor");
    profileB.outputKey = QStringLiteral("HDMI-1");
    profileB.outputSerial = QStringLiteral("SER-B");
    profileB.isDefault = false;

    QVERIFY2(repository.saveProfile(profileA, &error), qPrintable(error));
    QVERIFY2(repository.saveProfile(profileB, &error), qPrintable(error));

    UserMatchRule userRuleA;
    userRuleA.id = QStringLiteral("regra-a");
    userRuleA.workspaceId = first->id;
    userRuleA.desktopFileName = QStringLiteral("org.kde.kate");
    userRuleA.resourceClass = QStringLiteral("kate");
    userRuleA.windowRole = QStringLiteral("mainWindow");
    userRuleA.normalizedTitle = QStringLiteral("untitled kate");
    userRuleA.outputName = QStringLiteral("eDP-1");
    userRuleA.enabled = true;

    UserMatchRule userRuleB = userRuleA;
    userRuleB.id = QStringLiteral("regra-b");
    userRuleB.workspaceId = second->id;
    userRuleB.resourceClass = QStringLiteral("konqueror");
    userRuleB.enabled = false;

    QVERIFY2(repository.saveUserRule(userRuleA, &error), qPrintable(error));
    QVERIFY2(repository.saveUserRule(userRuleB, &error), qPrintable(error));

    WindowLayout layout;
    layout.id = QStringLiteral("layout-bruto");
    layout.name = QStringLiteral("Captura");
    layout.windows = {rule};
    QVERIFY2(repository.saveWindowLayout(first->id, layout, &error), qPrintable(error));

    const QList<LayoutProfile> keptA = repository.profiles(first->id, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(keptA.size(), 1);
    QCOMPARE(keptA.first().id, profileA.id);
    QCOMPARE(keptA.first().scalePercent, 125);
    QCOMPARE(keptA.first().rules.size(), 1);
    QCOMPARE(keptA.first().rules.first().width, 800);
    QCOMPARE(repository.profiles(second->id, &error).size(), 1);
    QCOMPARE(repository.userRules(first->id, &error).size(), 1);
    QCOMPARE(repository.userRules(second->id, &error).size(), 1);

    profileA.scalePercent = 150;
    QVERIFY2(repository.saveProfile(profileA, &error), qPrintable(error));
    QCOMPARE(repository.profiles(first->id, &error).size(), 1);
    QCOMPARE(repository.profiles(first->id, &error).first().scalePercent, 150);

    QVERIFY2(repository.removeProfile(first->id, profileA.id, &error), qPrintable(error));
    QVERIFY(repository.profiles(first->id, &error).isEmpty());
    QCOMPARE(repository.profiles(second->id, &error).size(), 1);

    QVERIFY2(repository.removeUserRule(first->id, userRuleA.id, &error), qPrintable(error));
    QVERIFY(repository.userRules(first->id, &error).isEmpty());
    QCOMPARE(repository.userRules(second->id, &error).size(), 1);
}

void SchemaMigrationsTest::migration6CreatesAutomationTablesAndColumnsWithCascade() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    Database database(temporaryDirectory.filePath(QStringLiteral("schema6.sqlite3")));
    QString error;
    QVERIFY2(database.initialize(&error), qPrintable(error));
    QCOMPARE(appliedVersions(database.database()), (QList<int>{1, 2, 3, 4, 5, 6, 7, 8}));
    QVERIFY(tableExists(database.database(), QStringLiteral("automation_variables")));
    QVERIFY(tableExists(database.database(), QStringLiteral("automation_conditions")));

    const QMap<QString, QString> automationTypes =
        columnTypes(database.database(), QStringLiteral("automations"));
    QCOMPARE(automationTypes.value(QStringLiteral("trigger_path")), QStringLiteral("TEXT"));
    QCOMPARE(automationTypes.value(QStringLiteral("trigger_interval_ms")),
             QStringLiteral("INTEGER"));
    QCOMPARE(automationTypes.value(QStringLiteral("consent_given")), QStringLiteral("INTEGER"));
    QCOMPARE(automationTypes.value(QStringLiteral("consent_revision")), QStringLiteral("INTEGER"));
    QCOMPARE(automationTypes.value(QStringLiteral("consent_revision_at_grant")),
             QStringLiteral("INTEGER"));
    QCOMPARE(automationTypes.value(QStringLiteral("granted_permissions")), QStringLiteral("TEXT"));
    QCOMPARE(automationTypes.value(QStringLiteral("permissions_version")),
             QStringLiteral("INTEGER"));

    for (const QString& table :
         {QStringLiteral("automation_variables"), QStringLiteral("automation_conditions")}) {
        QSqlQuery query(database.database());
        QVERIFY(
            query.exec(QStringLiteral("PRAGMA foreign_key_list(") + table + QStringLiteral(")")));
        QStringList foreignTables;
        QStringList onDeletes;
        while (query.next()) {
            foreignTables.append(query.value(2).toString());
            onDeletes.append(query.value(6).toString());
        }
        QCOMPARE(foreignTables, QStringList{QStringLiteral("automations")});
        QCOMPARE(onDeletes, QStringList{QStringLiteral("CASCADE")});
    }

    QSqlQuery conditionInfo(database.database());
    QVERIFY(conditionInfo.exec(QStringLiteral("PRAGMA table_info(automation_conditions)")));
    bool idIsPrimaryKey = false;
    while (conditionInfo.next()) {
        if (conditionInfo.value(1).toString() == QStringLiteral("id")) {
            idIsPrimaryKey = conditionInfo.value(5).toInt() > 0;
        }
    }
    QVERIFY(idIsPrimaryKey);

    QSqlQuery insert(database.database());
    QVERIFY(insert.exec(QStringLiteral("INSERT INTO workspaces (id, name, created_at) VALUES "
                                       "('ws1', 'Um', '2026-01-01T00:00:00.000Z')")));
    QVERIFY(insert.exec(QStringLiteral("INSERT INTO automations (id, workspace_id, name) VALUES "
                                       "('a1', 'ws1', 'Automação')")));
    QVERIFY(insert.exec(QStringLiteral(
        "INSERT INTO automation_variables (id, automation_id, name, kind, value) VALUES "
        "('v1', 'a1', 'alvo', 'Text', 'valor')")));
    QVERIFY(insert.exec(QStringLiteral(
        "INSERT INTO automation_conditions (id, automation_id, variable_name, op, value) VALUES "
        "('c1', 'a1', 'alvo', 'Equals', 'valor')")));

    QSqlQuery duplicate(database.database());
    QVERIFY(!duplicate.exec(QStringLiteral(
        "INSERT INTO automation_conditions (id, automation_id, variable_name, op, value) VALUES "
        "('c1', 'a1', 'alvo', 'Equals', 'outro')")));
    QVERIFY(!duplicate.exec(QStringLiteral(
        "INSERT INTO automation_variables (id, automation_id, name, kind, value) VALUES "
        "('v2', 'a1', 'alvo', 'Text', 'outro')")));

    QVERIFY(insert.exec(QStringLiteral("DELETE FROM automations WHERE id = 'a1'")));
    QCOMPARE(rowCount(database.database(), QStringLiteral("automation_variables")), 0);
    QCOMPARE(rowCount(database.database(), QStringLiteral("automation_conditions")), 0);
}

void SchemaMigrationsTest::migration6PreservesV5AutomationsAsLegacy() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString databasePath =
        temporaryDirectory.filePath(QStringLiteral("v5-automation-preserved.sqlite3"));
    createV5AutomationDatabase(databasePath);

    Database database(databasePath);
    QString error;
    QVERIFY2(database.initialize(&error), qPrintable(error));
    QCOMPARE(appliedVersions(database.database()), (QList<int>{1, 2, 3, 4, 5, 6, 7, 8}));

    QSqlQuery query(database.database());
    QVERIFY(query.exec(QStringLiteral(
        "SELECT name, trigger, enabled, actions, trigger_path, trigger_interval_ms, consent_given, "
        "consent_revision, consent_revision_at_grant, granted_permissions, permissions_version "
        "FROM automations WHERE id = 'legacy-auto'")));
    QVERIFY(query.next());
    QCOMPARE(query.value(0).toString(), QStringLiteral("Antiga"));
    QCOMPARE(query.value(1).toString(), QStringLiteral("manual"));
    QCOMPARE(query.value(2).toInt(), 1);
    QVERIFY(query.value(3).toString().contains(QStringLiteral("delay")));
    QCOMPARE(query.value(4).toString(), QStringLiteral(""));
    QCOMPARE(query.value(5).toInt(), 0);
    QCOMPARE(query.value(6).toInt(), 0);
    QCOMPARE(query.value(7).toInt(), 0);
    QCOMPARE(query.value(8).toInt(), -1);
    QCOMPARE(query.value(9).toString(), QStringLiteral("[]"));
    QCOMPARE(query.value(10).toInt(), 0); // Legado mantém o comportamento anterior.
}

void SchemaMigrationsTest::migration6RollsBackOnFailure() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString databasePath = temporaryDirectory.filePath(QStringLiteral("v6-blocked.sqlite3"));
    createV5AutomationDatabase(databasePath, true);

    Database database(databasePath);
    QString error;
    QVERIFY(!database.initialize(&error));
    QVERIFY2(error.contains(QStringLiteral("migração 6 bloqueada")), qPrintable(error));
    QCOMPARE(appliedVersions(database.database()), (QList<int>{1, 2, 3, 4, 5}));
    QVERIFY(!tableExists(database.database(), QStringLiteral("automation_variables")));
    QVERIFY(!tableExists(database.database(), QStringLiteral("automation_conditions")));
    QVERIFY(!columnExists(database.database(), QStringLiteral("automations"),
                          QStringLiteral("permissions_version")));
    QCOMPARE(rowCount(database.database(), QStringLiteral("automations")), 1);
}

void SchemaMigrationsTest::migration7AddsRunSourceColumnsWithDefaults() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    Database database(temporaryDirectory.filePath(QStringLiteral("schema7.sqlite3")));
    QString error;
    QVERIFY2(database.initialize(&error), qPrintable(error));
    QCOMPARE(appliedVersions(database.database()), (QList<int>{1, 2, 3, 4, 5, 6, 7, 8}));

    const QMap<QString, QString> historyTypes =
        columnTypes(database.database(), QStringLiteral("automation_history"));
    QCOMPARE(historyTypes.value(QStringLiteral("source_workspace_id")), QStringLiteral("TEXT"));
    QCOMPARE(historyTypes.value(QStringLiteral("source_automation_id")), QStringLiteral("TEXT"));

    QSqlQuery info(database.database());
    QVERIFY(info.exec(QStringLiteral("PRAGMA table_info(automation_history)")));
    int inspected = 0;
    while (info.next()) {
        const QString column = info.value(1).toString();
        if (column != QStringLiteral("source_workspace_id") &&
            column != QStringLiteral("source_automation_id")) {
            continue;
        }
        ++inspected;
        QCOMPARE(info.value(2).toString(), QStringLiteral("TEXT"));
        QCOMPARE(info.value(3).toInt(), 1);
        QCOMPARE(info.value(4).toString(), QStringLiteral("''"));
    }
    QCOMPARE(inspected, 2);

    QSqlQuery insert(database.database());
    QVERIFY(insert.exec(QStringLiteral(
        "INSERT INTO automation_history (id, started_at, finished_at, status) VALUES "
        "('sem-origem', '2026-01-01T00:00:00.000Z', '2026-01-01T00:00:01.000Z', 'Completed')")));
    QSqlQuery query(database.database());
    QVERIFY(query.exec(QStringLiteral("SELECT source_workspace_id, source_automation_id "
                                      "FROM automation_history WHERE id = 'sem-origem'")));
    QVERIFY(query.next());
    QCOMPARE(query.value(0).toString(), QStringLiteral(""));
    QCOMPARE(query.value(1).toString(), QStringLiteral(""));
}

void SchemaMigrationsTest::migration7PreservesLegacyHistory() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString databasePath =
        temporaryDirectory.filePath(QStringLiteral("v6-history-preserved.sqlite3"));
    createV6HistoryDatabase(databasePath);

    Database database(databasePath);
    QString error;
    QVERIFY2(database.initialize(&error), qPrintable(error));
    QCOMPARE(appliedVersions(database.database()), (QList<int>{1, 2, 3, 4, 5, 6, 7, 8}));
    QVERIFY(columnExists(database.database(), QStringLiteral("automation_history"),
                         QStringLiteral("source_workspace_id")));
    QVERIFY(columnExists(database.database(), QStringLiteral("automation_history"),
                         QStringLiteral("source_automation_id")));

    QSqlQuery query(database.database());
    QVERIFY(query.exec(
        QStringLiteral("SELECT id, started_at, finished_at, status, log, source_workspace_id, "
                       "source_automation_id FROM automation_history WHERE id = 'legado'")));
    QVERIFY(query.next());
    QCOMPARE(query.value(0).toString(), QStringLiteral("legado"));
    QCOMPARE(query.value(1).toString(), QStringLiteral("2024-01-01T00:00:00.000Z"));
    QCOMPARE(query.value(2).toString(), QStringLiteral("2024-01-01T00:00:01.000Z"));
    QCOMPARE(query.value(3).toString(), QStringLiteral("Completed"));
    QCOMPARE(query.value(4).toString(), QStringLiteral("[\"linha antiga\"]"));
    QCOMPARE(query.value(5).toString(), QStringLiteral(""));
    QCOMPARE(query.value(6).toString(), QStringLiteral(""));
}

void SchemaMigrationsTest::migration8AddsDisplaysColumnAndConvertsLegacyProfiles() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString databasePath = temporaryDirectory.filePath(QStringLiteral("v7-to-v8.sqlite3"));
    createV7LayoutProfileDatabase(databasePath);

    Database database(databasePath);
    QString error;
    QVERIFY2(database.initialize(&error), qPrintable(error));
    QCOMPARE(appliedVersions(database.database()), (QList<int>{1, 2, 3, 4, 5, 6, 7, 8}));
    QVERIFY(columnExists(database.database(), QStringLiteral("layout_profiles"),
                         QStringLiteral("displays")));

    QSqlQuery query(database.database());
    QVERIFY(query.exec(
        QStringLiteral("SELECT output_key, output_serial, width, height, scale_percent, displays "
                       "FROM layout_profiles WHERE id = 'profile-legacy'")));
    QVERIFY(query.next());
    QCOMPARE(query.value(0).toString(), QStringLiteral("eDP-1"));
    QCOMPARE(query.value(1).toString(), QStringLiteral("SER123"));
    QCOMPARE(query.value(2).toInt(), 1920);
    QCOMPARE(query.value(3).toInt(), 1080);
    QCOMPARE(query.value(4).toInt(), 125);

    const QJsonDocument displaysDocument =
        QJsonDocument::fromJson(query.value(5).toString().toUtf8());
    QVERIFY(displaysDocument.isArray());
    const QJsonArray displays = displaysDocument.array();
    QCOMPARE(displays.size(), 1);
    const QJsonObject display = displays.first().toObject();
    QCOMPARE(display.value(QStringLiteral("name")).toString(), QStringLiteral("eDP-1"));
    QCOMPARE(display.value(QStringLiteral("serialNumber")).toString(), QStringLiteral("SER123"));
    QCOMPARE(display.value(QStringLiteral("width")).toInt(), 1920);
    QCOMPARE(display.value(QStringLiteral("height")).toInt(), 1080);
    QCOMPARE(display.value(QStringLiteral("scalePercent")).toInt(), 125);
    QCOMPARE(display.value(QStringLiteral("logicalOriginX")).toInt(), 0);
    QCOMPARE(display.value(QStringLiteral("logicalOriginY")).toInt(), 0);
    QCOMPARE(display.value(QStringLiteral("hasLogicalOrigin")).toBool(), false);
}

void SchemaMigrationsTest::migration8RollsBackOnFailure() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString databasePath =
        temporaryDirectory.filePath(QStringLiteral("blocked-migration8.sqlite3"));
    createV7LayoutProfileDatabase(databasePath, true);

    Database database(databasePath);
    QString error;
    QVERIFY(!database.initialize(&error));
    QVERIFY2(error.contains(QStringLiteral("migração 8 bloqueada")), qPrintable(error));
    QCOMPARE(appliedVersions(database.database()), (QList<int>{1, 2, 3, 4, 5, 6, 7}));
    QVERIFY(!columnExists(database.database(), QStringLiteral("layout_profiles"),
                          QStringLiteral("displays")));

    QSqlQuery query(database.database());
    QVERIFY(query.exec(QStringLiteral("SELECT output_key, output_serial, width, height, "
                                      "scale_percent FROM layout_profiles "
                                      "WHERE id = 'profile-legacy'")));
    QVERIFY(query.next());
    QCOMPARE(query.value(0).toString(), QStringLiteral("eDP-1"));
    QCOMPARE(query.value(1).toString(), QStringLiteral("SER123"));
    QCOMPARE(query.value(2).toInt(), 1920);
    QCOMPARE(query.value(3).toInt(), 1080);
    QCOMPARE(query.value(4).toInt(), 125);
}

void SchemaMigrationsTest::upgradesRepresentativeV1DatabaseThroughV8() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    createHandMadeV1Database(temporaryDirectory.filePath(QStringLiteral("v1-to-v6.sqlite3")));

    Database database(temporaryDirectory.filePath(QStringLiteral("v1-to-v6.sqlite3")));
    QString error;
    QVERIFY2(database.initialize(&error), qPrintable(error));
    QCOMPARE(appliedVersions(database.database()), (QList<int>{1, 2, 3, 4, 5, 6, 7, 8}));

    struct ExpectedWorkspace {
        QString id;
        QString name;
        QString description;
        QString createdAt;
    };
    const QList<ExpectedWorkspace> expected{
        {QStringLiteral("legacy-id"), QStringLiteral("Legado"),
         QStringLiteral("Descrição original"), QStringLiteral("2024-01-02T03:04:05.000Z")},
        {QStringLiteral("segundo-id"), QStringLiteral("Segundo espaço"), QString(),
         QStringLiteral("2024-02-03T04:05:06.000Z")},
        {QStringLiteral("terceiro-id"), QStringLiteral("Terceiro"),
         QStringLiteral("Acentuação: São Paulo"), QStringLiteral("2024-03-04T05:06:07.000Z")},
    };
    QCOMPARE(rowCount(database.database(), QStringLiteral("workspaces")), expected.size());
    for (const ExpectedWorkspace& row : expected) {
        QSqlQuery query(database.database());
        query.prepare(QStringLiteral("SELECT id, name, description, created_at, icon_name, "
                                     "accent_color, tags, favorite, archived, sort_order, "
                                     "updated_at FROM workspaces WHERE id = :id"));
        query.bindValue(QStringLiteral(":id"), row.id);
        QVERIFY(query.exec());
        QVERIFY(query.next());
        QCOMPARE(query.value(0).toString(), row.id);
        QCOMPARE(query.value(1).toString(), row.name);
        QCOMPARE(query.value(2).toString(), row.description);
        QCOMPARE(query.value(3).toString(), row.createdAt);
        QCOMPARE(query.value(4).toString(), QStringLiteral(""));
        QCOMPARE(query.value(5).toString(), QStringLiteral(""));
        QCOMPARE(query.value(6).toString(), QStringLiteral("[]"));
        QCOMPARE(query.value(7).toInt(), 0);
        QCOMPARE(query.value(8).toInt(), 0);
        QCOMPARE(query.value(9).toInt(), 0);
        QCOMPARE(query.value(10).toString(), QStringLiteral(""));
    }

    for (const QString& table :
         {QStringLiteral("window_layouts"), QStringLiteral("layout_profiles"),
          QStringLiteral("match_rules"), QStringLiteral("automation_variables"),
          QStringLiteral("automation_conditions")}) {
        QVERIFY2(tableExists(database.database(), table), qPrintable(table));
    }

    QSqlQuery identityInfo(database.database());
    QVERIFY(identityInfo.exec(QStringLiteral("PRAGMA table_info(window_layouts)")));
    bool saneIdentityVersion = false;
    while (identityInfo.next()) {
        if (identityInfo.value(1).toString() != QStringLiteral("identity_version")) {
            continue;
        }
        saneIdentityVersion = identityInfo.value(2).toString() == QStringLiteral("INTEGER") &&
                              identityInfo.value(3).toInt() == 1 &&
                              identityInfo.value(4).toString() == QStringLiteral("0");
    }
    QVERIFY(saneIdentityVersion);

    QSqlQuery insert(database.database());
    QVERIFY(insert.exec(QStringLiteral("INSERT INTO window_layouts (id, workspace_id) VALUES "
                                       "('layout-v1', 'legacy-id')")));
    QVERIFY(insert.exec(QStringLiteral(
        "INSERT INTO layout_profiles (id, workspace_id) VALUES ('perfil-v1', 'legacy-id')")));
    QVERIFY(insert.exec(QStringLiteral(
        "INSERT INTO match_rules (id, workspace_id) VALUES ('regra-v1', 'legacy-id')")));
    QVERIFY(insert.exec(QStringLiteral("INSERT INTO automations (id, workspace_id, name) VALUES "
                                       "('auto-v1', 'legacy-id', 'Nova')")));

    QSqlQuery layout(database.database());
    QVERIFY(layout.exec(QStringLiteral(
        "SELECT windows, identity_version FROM window_layouts WHERE id = 'layout-v1'")));
    QVERIFY(layout.next());
    QCOMPARE(layout.value(0).toString(), QStringLiteral("[]"));
    QCOMPARE(layout.value(1).toInt(), 0);

    QSqlQuery profile(database.database());
    QVERIFY(profile.exec(QStringLiteral(
        "SELECT width, height, scale_percent, is_default, rules, displays FROM layout_profiles "
        "WHERE id = 'perfil-v1'")));
    QVERIFY(profile.next());
    QCOMPARE(profile.value(0).toInt(), 0);
    QCOMPARE(profile.value(1).toInt(), 0);
    QCOMPARE(profile.value(2).toInt(), 100);
    QCOMPARE(profile.value(3).toInt(), 0);
    QCOMPARE(profile.value(4).toString(), QStringLiteral("[]"));
    QCOMPARE(profile.value(5).toString(), QStringLiteral("[]"));

    QSqlQuery rule(database.database());
    QVERIFY(rule.exec(QStringLiteral("SELECT resource_class, normalized_title, enabled "
                                     "FROM match_rules WHERE id = 'regra-v1'")));
    QVERIFY(rule.next());
    QCOMPARE(rule.value(0).toString(), QStringLiteral(""));
    QCOMPARE(rule.value(1).toString(), QStringLiteral(""));
    QCOMPARE(rule.value(2).toInt(), 1);

    QSqlQuery automation(database.database());
    QVERIFY(automation.exec(
        QStringLiteral("SELECT trigger_path, trigger_interval_ms, consent_given, consent_revision, "
                       "consent_revision_at_grant, granted_permissions, permissions_version "
                       "FROM automations WHERE id = 'auto-v1'")));
    QVERIFY(automation.next());
    QCOMPARE(automation.value(0).toString(), QStringLiteral(""));
    QCOMPARE(automation.value(1).toInt(), 0);
    QCOMPARE(automation.value(2).toInt(), 0);
    QCOMPARE(automation.value(3).toInt(), 0);
    QCOMPARE(automation.value(4).toInt(), -1);
    QCOMPARE(automation.value(5).toString(), QStringLiteral("[]"));
    QCOMPARE(automation.value(6).toInt(), 0);
}

void SchemaMigrationsTest::recoversFromCorruptLayoutRowWithRollback() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString databasePath =
        temporaryDirectory.filePath(QStringLiteral("corrupt-layout.sqlite3"));
    const QString corruptJson = QStringLiteral("{ disposição corrompida");
    createV3LayoutDatabase(databasePath, false, false, false, true);

    Database database(databasePath);
    QString error;
    QVERIFY(!database.initialize(&error));
    QVERIFY2(error.contains(QStringLiteral("Migração 4: JSON inválido")), qPrintable(error));
    QCOMPARE(appliedVersions(database.database()), (QList<int>{1, 2, 3}));
    QVERIFY(!columnExists(database.database(), QStringLiteral("window_layouts"),
                          QStringLiteral("identity_version")));
    QCOMPARE(storedLegacyWindowsText(database.database()), corruptJson);

    QSqlQuery query(database.database());
    QVERIFY(query.exec(QStringLiteral("SELECT id, name, created_at FROM workspaces "
                                      "WHERE id = 'legacy-id'")));
    QVERIFY(query.next());
    QCOMPARE(query.value(0).toString(), QStringLiteral("legacy-id"));
    QCOMPARE(query.value(1).toString(), QStringLiteral("Legado"));
    QCOMPARE(query.value(2).toString(), QStringLiteral("2024-01-02T03:04:05.000Z"));
}

void SchemaMigrationsTest::databaseFilesAreOwnerOnly() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString databasePath = temporaryDirectory.filePath(QStringLiteral("permissions.sqlite3"));
    const QString dataDirectory = QFileInfo(databasePath).absolutePath();
    // Simular uma pasta deixada permissiva: a abertura tem de a apertar para 0700.
    QVERIFY(QFile::setPermissions(dataDirectory,
                                  QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner |
                                      QFile::ReadGroup | QFile::WriteGroup | QFile::ExeGroup |
                                      QFile::ReadOther | QFile::WriteOther | QFile::ExeOther));

    Database database(databasePath);
    QString error;
    QVERIFY2(database.initialize(&error), qPrintable(error));

    QVERIFY2(isPrivateDirectory(dataDirectory), qPrintable(dataDirectory));
    QVERIFY2(isOwnerOnly(databasePath), qPrintable(databasePath));
    for (const QString& suffix : {QStringLiteral("-wal"), QStringLiteral("-shm")}) {
        const QString sidecar = databasePath + suffix;
        if (QFileInfo::exists(sidecar)) {
            QVERIFY2(isOwnerOnly(sidecar), qPrintable(sidecar));
        }
    }
}

void SchemaMigrationsTest::symlinkedDataDirectoryIsRejected() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString realDirectory = temporaryDirectory.filePath(QStringLiteral("real"));
    QVERIFY(QDir().mkpath(realDirectory));
    const QString linkPath = temporaryDirectory.filePath(QStringLiteral("link"));
    QVERIFY(QFile::link(realDirectory, linkPath));

    Database database(QDir(linkPath).filePath(QStringLiteral("linked.sqlite3")));
    QString error;
    QVERIFY(!database.initialize(&error));
    QVERIFY2(!error.isEmpty(), "a pasta symlink tem de indicar o motivo");
    QVERIFY2(error.contains(QStringLiteral("pasta")) &&
                 error.contains(QStringLiteral("symlink"), Qt::CaseInsensitive),
             qPrintable(error));
}

QTEST_GUILESS_MAIN(SchemaMigrationsTest)

#include "tst_schema_migrations.moc"
