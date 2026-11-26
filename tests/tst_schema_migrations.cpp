#include "infrastructure/database.h"
#include "infrastructure/workspace_repository.h"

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
};

void SchemaMigrationsTest::migratesHandMadeV1DatabaseToV2WithoutDataLoss() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString databasePath = temporaryDirectory.filePath(QStringLiteral("legacy.sqlite3"));
    createHandMadeV1Database(databasePath);

    Database database(databasePath);
    QString error;
    QVERIFY2(database.initialize(&error), qPrintable(error));

    QCOMPARE(appliedVersions(database.database()), (QList<int>{1, 2, 3}));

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

    QCOMPARE(appliedVersions(database.database()), (QList<int>{1, 2, 3}));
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

    QCOMPARE(appliedVersions(database.database()), (QList<int>{1, 2, 3}));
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

QTEST_GUILESS_MAIN(SchemaMigrationsTest)

#include "tst_schema_migrations.moc"
