#include "presentation/workspace_list_model.h"

#include <QFile>
#include <QTemporaryDir>
#include <QUrl>
#include <QtTest>

class WorkspaceListModelTest final : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void exposesExtendedRolesAndEdits();
    void duplicatesArchivesAndFavorites();
    void movesAndSearches();
    void exportsAndImportsFiles();
};

namespace {

QStringList namesFrom(const WorkspaceListModel& model) {
    QStringList names;
    for (int row = 0; row < model.rowCount(); ++row) {
        names.append(model.data(model.index(row, 0), WorkspaceListModel::NameRole).toString());
    }
    return names;
}

} // namespace

void WorkspaceListModelTest::exposesExtendedRolesAndEdits() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const auto created =
        repository.create(QStringLiteral("Original"), QStringLiteral("Velho"), &error);
    QVERIFY2(created.has_value(), qPrintable(error));

    Workspace seeded = *created;
    seeded.iconName = QStringLiteral("folder");
    seeded.accentColor = QStringLiteral("#abcdef");
    seeded.tags = {QStringLiteral("um"), QStringLiteral("dois")};
    QVERIFY2(repository.update(seeded, &error), qPrintable(error));

    WorkspaceListModel model(&repository);
    QCOMPARE(model.count(), 1);
    const QModelIndex index = model.index(0, 0);
    QCOMPARE(model.data(index, WorkspaceListModel::IconNameRole).toString(),
             QStringLiteral("folder"));
    QCOMPARE(model.data(index, WorkspaceListModel::AccentColorRole).toString(),
             QStringLiteral("#abcdef"));
    QCOMPARE(model.data(index, WorkspaceListModel::TagsRole).toStringList(), seeded.tags);
    QCOMPARE(model.data(index, WorkspaceListModel::FavoriteRole).toBool(), false);
    QCOMPARE(model.data(index, WorkspaceListModel::ArchivedRole).toBool(), false);
    QCOMPARE(model.data(index, WorkspaceListModel::SortOrderRole).toInt(), 0);

    QVERIFY(model.updateWorkspace(created->id, QStringLiteral("Novo"), QStringLiteral("Descrição"),
                                  {QStringLiteral("etiqueta")}));
    const QModelIndex updated = model.index(0, 0);
    QCOMPARE(model.data(updated, WorkspaceListModel::NameRole).toString(), QStringLiteral("Novo"));
    QCOMPARE(model.data(updated, WorkspaceListModel::DescriptionRole).toString(),
             QStringLiteral("Descrição"));
    QCOMPARE(model.data(updated, WorkspaceListModel::TagsRole).toStringList(),
             QStringList({QStringLiteral("etiqueta")}));
    QCOMPARE(model.data(updated, WorkspaceListModel::IconNameRole).toString(),
             QStringLiteral("folder"));

    QVERIFY(!model.updateWorkspace(created->id, QStringLiteral(" "), QString(), {}));
    QVERIFY(!model.errorMessage().isEmpty());
    QCOMPARE(namesFrom(model), QStringList({QStringLiteral("Novo")}));
}

void WorkspaceListModelTest::duplicatesArchivesAndFavorites() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const auto created = repository.create(QStringLiteral("Único"), QString(), &error);
    QVERIFY2(created.has_value(), qPrintable(error));

    WorkspaceListModel model(&repository);
    QVERIFY(model.toggleFavorite(created->id));
    QVERIFY(model.data(model.index(0, 0), WorkspaceListModel::FavoriteRole).toBool());
    QVERIFY(repository.listAll(&error).constFirst().favorite);

    QVERIFY(model.duplicateWorkspace(created->id));
    QCOMPARE(model.count(), 2);
    QVERIFY(model.archiveWorkspace(created->id, true));
    QCOMPARE(model.count(), 1);
    QVERIFY(model.data(model.index(0, 0), WorkspaceListModel::WorkspaceIdRole).toString() !=
            created->id);
    QCOMPARE(repository.listAll(true, &error).size(), 2);

    model.setShowArchived(true);
    QCOMPARE(model.count(), 2);
    QVERIFY(model.archiveWorkspace(created->id, false));
    QCOMPARE(model.count(), 2);
    model.setShowArchived(false);
    QCOMPARE(model.count(), 2);
}

void WorkspaceListModelTest::movesAndSearches() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const auto first = repository.create(QStringLiteral("Primeiro"), QString(), &error);
    const auto second = repository.create(QStringLiteral("Segundo"), QString(), &error);
    const auto third = repository.create(QStringLiteral("Terceiro"), QString(), &error);
    QVERIFY2(first.has_value() && second.has_value() && third.has_value(), qPrintable(error));

    const QList<Workspace> initial = repository.listAll(&error);
    for (int index = 0; index < initial.size(); ++index) {
        Workspace seeded = initial.at(index);
        seeded.sortOrder = index * 10;
        QVERIFY2(repository.update(seeded, &error), qPrintable(error));
    }

    WorkspaceListModel model(&repository);
    QVERIFY(model.moveWorkspace(first->id, 1));
    QCOMPARE(namesFrom(model), QStringList({QStringLiteral("Segundo"), QStringLiteral("Primeiro"),
                                            QStringLiteral("Terceiro")}));

    model.setSearchFilter(QStringLiteral("seg"));
    QCOMPARE(namesFrom(model), QStringList({QStringLiteral("Segundo")}));
    model.setSearchFilter(QString());
    QCOMPARE(model.count(), 3);
    QVERIFY(model.errorMessage().isEmpty());
}

void WorkspaceListModelTest::exportsAndImportsFiles() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const auto created = repository.create(QStringLiteral("Exportável"), QString(), &error);
    QVERIFY2(created.has_value(), qPrintable(error));

    WorkspaceListModel model(&repository);
    const QString path = temporaryDirectory.filePath(QStringLiteral("contexto.json"));
    const QUrl fileUrl = QUrl::fromLocalFile(path);
    QVERIFY(model.exportWorkspaceToFile(created->id, fileUrl));
    QVERIFY(!model.statusMessage().isEmpty());

    QFile exported(path);
    QVERIFY(exported.open(QIODevice::ReadOnly));
    QVERIFY(!exported.readAll().isEmpty());
    exported.close();

    QVERIFY(model.removeWorkspace(created->id));
    QCOMPARE(model.count(), 0);
    QVERIFY(model.importWorkspaceFromFile(fileUrl));
    QCOMPARE(namesFrom(model), QStringList({QStringLiteral("Exportável")}));

    QFile invalid(path);
    QVERIFY(invalid.open(QIODevice::WriteOnly));
    invalid.write("not json");
    invalid.close();
    QVERIFY(!model.importWorkspaceFromFile(QUrl::fromLocalFile(path)));
    QVERIFY(!model.errorMessage().isEmpty());
    QCOMPARE(namesFrom(model), QStringList({QStringLiteral("Exportável")}));
}

QTEST_GUILESS_MAIN(WorkspaceListModelTest)

#include "tst_workspace_list_model.moc"
