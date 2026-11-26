#include "infrastructure/workspace_repository.h"

#include <QTemporaryDir>
#include <QtTest>

class WorkspaceRepositoryTest final : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void createsAndListsWorkspace();
    void createsWorkspaceWithoutDescription();
    void rejectsBlankName();
    void removesWorkspace();
    void updatesWorkspaceFields();
    void rejectsBlankNameOnUpdate();
    void duplicatesWorkspace();
    void hidesArchivedWorkspacesByDefault();
    void togglesFavorite();
    void reordersWorkspaces();
    void searchesNameDescriptionAndTagsCaseInsensitive();
};

void WorkspaceRepositoryTest::createsAndListsWorkspace()
{
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));

    const auto created = repository.create(
        QStringLiteral("Desenvolvimento"),
        QStringLiteral("Código, terminal e documentação"),
        &error
    );
    QVERIFY2(created.has_value(), qPrintable(error));

    const QList<Workspace> workspaces = repository.listAll(&error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(workspaces.size(), 1);
    QCOMPARE(workspaces.constFirst().id, created->id);
    QCOMPARE(workspaces.constFirst().name, QStringLiteral("Desenvolvimento"));
    QCOMPARE(workspaces.constFirst().description, QStringLiteral("Código, terminal e documentação"));
}

void WorkspaceRepositoryTest::createsWorkspaceWithoutDescription()
{
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));

    const auto created = repository.create(QStringLiteral("Sem descrição"), QString(), &error);
    QVERIFY2(created.has_value(), qPrintable(error));

    const QList<Workspace> workspaces = repository.listAll(&error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(workspaces.size(), 1);
    QCOMPARE(workspaces.constFirst().description, QStringLiteral(""));
}

void WorkspaceRepositoryTest::rejectsBlankName()
{
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));

    const auto created = repository.create(QStringLiteral("   "), QString(), &error);
    QVERIFY(!created.has_value());
    QVERIFY(!error.isEmpty());
}

void WorkspaceRepositoryTest::removesWorkspace()
{
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));

    const auto created = repository.create(QStringLiteral("Estudo"), QString(), &error);
    QVERIFY2(created.has_value(), qPrintable(error));
    QVERIFY2(repository.remove(created->id, &error), qPrintable(error));

    const QList<Workspace> workspaces = repository.listAll(&error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(workspaces.isEmpty());
}

void WorkspaceRepositoryTest::updatesWorkspaceFields() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));

    const auto created =
        repository.create(QStringLiteral("Antes"), QStringLiteral("Velho"), &error);
    QVERIFY2(created.has_value(), qPrintable(error));

    Workspace changed = *created;
    changed.name = QStringLiteral("  Depois  ");
    changed.description = QStringLiteral("Novo");
    changed.iconName = QStringLiteral("applications-development");
    changed.accentColor = QStringLiteral("#2980b9");
    changed.tags = {QStringLiteral("código"), QStringLiteral("foco")};
    changed.favorite = true;
    changed.sortOrder = 3;
    QVERIFY2(repository.update(changed, &error), qPrintable(error));

    const QList<Workspace> workspaces = repository.listAll(&error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(workspaces.size(), 1);
    const Workspace& stored = workspaces.constFirst();
    QCOMPARE(stored.id, created->id);
    QCOMPARE(stored.name, QStringLiteral("Depois"));
    QCOMPARE(stored.description, QStringLiteral("Novo"));
    QCOMPARE(stored.iconName, QStringLiteral("applications-development"));
    QCOMPARE(stored.accentColor, QStringLiteral("#2980b9"));
    QCOMPARE(stored.tags, changed.tags);
    QVERIFY(stored.favorite);
    QCOMPARE(stored.sortOrder, 3);
    QVERIFY(stored.updatedAt >= created->updatedAt);
}

void WorkspaceRepositoryTest::rejectsBlankNameOnUpdate() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));

    const auto created = repository.create(QStringLiteral("Nome"), QString(), &error);
    QVERIFY2(created.has_value(), qPrintable(error));

    Workspace changed = *created;
    changed.name = QStringLiteral(" ");
    QVERIFY(!repository.update(changed, &error));
    QVERIFY(!error.isEmpty());
    QCOMPARE(repository.listAll(&error).constFirst().name, QStringLiteral("Nome"));
}

void WorkspaceRepositoryTest::duplicatesWorkspace() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));

    const auto created =
        repository.create(QStringLiteral("Original"), QStringLiteral("Descrição"), &error);
    QVERIFY2(created.has_value(), qPrintable(error));

    Workspace source = *created;
    source.iconName = QStringLiteral("folder");
    source.accentColor = QStringLiteral("#123456");
    source.tags = {QStringLiteral("um"), QStringLiteral("dois")};
    source.favorite = true;
    source.sortOrder = 4;
    QVERIFY2(repository.update(source, &error), qPrintable(error));

    const auto copy = repository.duplicate(created->id, &error);
    QVERIFY2(copy.has_value(), qPrintable(error));
    QVERIFY(!copy->id.isEmpty());
    QVERIFY(copy->id != source.id);
    QCOMPARE(copy->name, source.name);
    QCOMPARE(copy->description, source.description);
    QCOMPARE(copy->iconName, source.iconName);
    QCOMPARE(copy->accentColor, source.accentColor);
    QCOMPARE(copy->tags, source.tags);
    QCOMPARE(copy->favorite, source.favorite);
    QCOMPARE(copy->sortOrder, source.sortOrder);

    const QList<Workspace> workspaces = repository.listAll(&error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(workspaces.size(), 2);
}

void WorkspaceRepositoryTest::hidesArchivedWorkspacesByDefault() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));

    const auto created = repository.create(QStringLiteral("Arquivável"), QString(), &error);
    QVERIFY2(created.has_value(), qPrintable(error));
    QVERIFY2(repository.setArchived(created->id, true, &error), qPrintable(error));

    QVERIFY(repository.listAll(&error).isEmpty());
    const QList<Workspace> included = repository.listAll(true, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(included.size(), 1);
    QVERIFY(included.constFirst().archived);

    const QList<Workspace> found = repository.search(QStringLiteral("Arquiv"), false, &error);
    QVERIFY(found.isEmpty());
    QCOMPARE(repository.search(QStringLiteral("Arquiv"), true, &error).size(), 1);

    QVERIFY2(repository.setArchived(created->id, false, &error), qPrintable(error));
    QCOMPARE(repository.listAll(&error).size(), 1);
}

void WorkspaceRepositoryTest::togglesFavorite() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));

    const auto created = repository.create(QStringLiteral("Favorito"), QString(), &error);
    QVERIFY2(created.has_value(), qPrintable(error));
    QVERIFY2(repository.setFavorite(created->id, true, &error), qPrintable(error));
    QVERIFY(repository.listAll(&error).constFirst().favorite);
    QVERIFY2(repository.setFavorite(created->id, false, &error), qPrintable(error));
    QVERIFY(!repository.listAll(&error).constFirst().favorite);
}

void WorkspaceRepositoryTest::reordersWorkspaces() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));

    const auto first = repository.create(QStringLiteral("Primeiro"), QString(), &error);
    const auto second = repository.create(QStringLiteral("Segundo"), QString(), &error);
    const auto third = repository.create(QStringLiteral("Terceiro"), QString(), &error);
    QVERIFY2(first.has_value() && second.has_value() && third.has_value(), qPrintable(error));
    for (int index = 0; index < 3; ++index) {
        Workspace seeded = index == 0 ? *first : (index == 1 ? *second : *third);
        seeded.sortOrder = index * 10;
        QVERIFY2(repository.update(seeded, &error), qPrintable(error));
    }

    QStringList ids{third->id, first->id, second->id};
    QVERIFY2(repository.reorder(ids, &error), qPrintable(error));

    QStringList names;
    for (const Workspace& workspace : repository.listAll(&error)) {
        names.append(workspace.name);
    }
    QCOMPARE(names, QStringList({QStringLiteral("Terceiro"), QStringLiteral("Primeiro"),
                                 QStringLiteral("Segundo")}));

    ids.prepend(QStringLiteral("inexistente"));
    QVERIFY(!repository.reorder(ids, &error));
    QVERIFY(!error.isEmpty());
    names.clear();
    for (const Workspace& workspace : repository.listAll(&error)) {
        names.append(workspace.name);
    }
    QCOMPARE(names.constFirst(), QStringLiteral("Terceiro"));
}

void WorkspaceRepositoryTest::searchesNameDescriptionAndTagsCaseInsensitive() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));

    const auto alpha =
        repository.create(QStringLiteral("Alfa"), QStringLiteral("Relatório"), &error);
    QVERIFY2(alpha.has_value(), qPrintable(error));
    Workspace changed = *alpha;
    changed.tags = {QStringLiteral("Ética"), QStringLiteral("jacaranda")};
    QVERIFY2(repository.update(changed, &error), qPrintable(error));

    const auto beta = repository.create(QStringLiteral("Beta"), QStringLiteral("Outro"), &error);
    QVERIFY2(beta.has_value(), qPrintable(error));
    changed = *beta;
    changed.tags = {QStringLiteral("planeamento")};
    QVERIFY2(repository.update(changed, &error), qPrintable(error));

    QCOMPARE(repository.search(QStringLiteral("ALFA"), false, &error).size(), 1);
    QCOMPARE(repository.search(QStringLiteral("relat"), false, &error).size(), 1);
    QCOMPARE(repository.search(QStringLiteral("ética"), false, &error).size(), 1);
    QCOMPARE(repository.search(QStringLiteral("JACARAND"), false, &error).size(), 1);
    QCOMPARE(repository.search(QStringLiteral("planeamento"), false, &error).size(), 1);
    QVERIFY(repository.search(QStringLiteral("inexistente"), false, &error).isEmpty());
    QCOMPARE(repository.search(QString(), false, &error).size(), 2);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

QTEST_GUILESS_MAIN(WorkspaceRepositoryTest)

#include "tst_workspace_repository.moc"
