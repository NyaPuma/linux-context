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

QTEST_GUILESS_MAIN(WorkspaceRepositoryTest)

#include "tst_workspace_repository.moc"
