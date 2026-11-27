#include "infrastructure/database.h"
#include "infrastructure/workspace_repository.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QtTest>

namespace {

const QString kLegacyConnection = QStringLiteral("test-manual-v1");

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
                "INSERT INTO workspaces (id, name, description, created_at) VALUES ("
                "'legacy-id', 'Legado', 'Descrição original', '2024-01-02T03:04:05.000Z')"))) {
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

// Cria uma base de dados já no esquema 3, com um layout legado guardado.
void createV3LayoutDatabase(const QString& databasePath, bool blockRewrite = false) {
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
        query.prepare(QStringLiteral("INSERT INTO schema_migrations (version, applied_at) "
                                     "VALUES (:version, '2024-01-01T00:00:00.000Z')"));
        for (int version : {1, 2, 3}) {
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
            QString::fromUtf8(QJsonDocument(legacyWindows()).toJson(QJsonDocument::Compact)));
        if (!query.exec()) {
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
};

void SchemaMigrationsTest::migratesHandMadeV1DatabaseToV2WithoutDataLoss() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString databasePath = temporaryDirectory.filePath(QStringLiteral("legacy.sqlite3"));
    createHandMadeV1Database(databasePath);

    Database database(databasePath);
    QString error;
    QVERIFY2(database.initialize(&error), qPrintable(error));

    QCOMPARE(appliedVersions(database.database()), (QList<int>{1, 2, 3, 4}));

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

    QCOMPARE(appliedVersions(database.database()), (QList<int>{1, 2, 3, 4}));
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

    QCOMPARE(appliedVersions(database.database()), (QList<int>{1, 2, 3, 4}));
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
    QCOMPARE(appliedVersions(database.database()), (QList<int>{1, 2, 3, 4}));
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

QTEST_GUILESS_MAIN(SchemaMigrationsTest)

#include "tst_schema_migrations.moc"
