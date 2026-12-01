#include "presentation/workspace_list_model.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QUrl>
#include <QUuid>
#include <QVariantList>
#include <QVariantMap>
#include <QtTest>

class WorkspaceListModelTest final : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void exposesExtendedRolesAndEdits();
    void editsAppearanceAndRejectsInvalidValues();
    void emitsChangeSignalsForMutationsAndErrors();
    void duplicatesArchivesAndFavorites();
    void movesAndSearches();
    void totalCountIncludesArchivedAndIgnoresFilters();
    void favoriteWorkspacesIgnoreSearchAndRespectArchiveVisibility();
    void workspaceIdentityIgnoresSearchAndArchiveFilters();
    void searchesDescriptionAndTags();
    void exportsAndImportsFiles();
    void exportsAndImportsProfilesAndRules();
    void managesLaunchEntriesWithValidation();
    void managesProfilesWithValidation();
    void rejectsNonObjectSelector();
    void managesUserRulesWithValidation();
    void editorDraftValidationAndWorkspaceIsolation();
    void saveLayoutDraftKeepsOtherWorkspaceRecords();
    void saveLayoutDraftRejectsDanglingUserRuleId();
};

namespace {

QStringList namesFrom(const WorkspaceListModel& model) {
    QStringList names;
    for (int row = 0; row < model.rowCount(); ++row) {
        names.append(model.data(model.index(row, 0), WorkspaceListModel::NameRole).toString());
    }
    return names;
}

QVariantMap profileRuleMap() {
    QVariantMap selector;
    selector.insert(QStringLiteral("desktopFileName"), QStringLiteral("org.kde.kate.desktop"));
    selector.insert(QStringLiteral("resourceClass"), QStringLiteral("kate"));
    selector.insert(QStringLiteral("outputName"), QStringLiteral("eDP-1"));
    selector.insert(QStringLiteral("outputSerial"), QStringLiteral("serial-1"));
    QVariantMap rule;
    rule.insert(QStringLiteral("windowId"), QStringLiteral("w-1"));
    rule.insert(QStringLiteral("selector"), selector);
    rule.insert(QStringLiteral("x"), 10);
    rule.insert(QStringLiteral("y"), 20);
    rule.insert(QStringLiteral("width"), 800);
    rule.insert(QStringLiteral("height"), 600);
    rule.insert(QStringLiteral("desktop"), 1);
    rule.insert(QStringLiteral("screen"), 0);
    return rule;
}

QVariantMap profileMap() {
    QVariantMap profile;
    profile.insert(QStringLiteral("name"), QStringLiteral("Portátil"));
    profile.insert(QStringLiteral("outputKey"), QStringLiteral("eDP-1"));
    profile.insert(QStringLiteral("outputSerial"), QStringLiteral("serial-1"));
    profile.insert(QStringLiteral("width"), 1920);
    profile.insert(QStringLiteral("height"), 1080);
    profile.insert(QStringLiteral("scalePercent"), 125);
    profile.insert(QStringLiteral("isDefault"), true);
    profile.insert(QStringLiteral("rules"), QVariantList{profileRuleMap()});
    return profile;
}

QVariantMap userRuleMap() {
    QVariantMap rule;
    rule.insert(QStringLiteral("desktopFileName"), QStringLiteral("org.kde.kate.desktop"));
    rule.insert(QStringLiteral("resourceClass"), QStringLiteral("kate"));
    rule.insert(QStringLiteral("windowRole"), QStringLiteral("mainWindow"));
    rule.insert(QStringLiteral("normalizedTitle"), QStringLiteral("untitled — kate"));
    rule.insert(QStringLiteral("outputName"), QStringLiteral("eDP-1"));
    rule.insert(QStringLiteral("enabled"), true);
    return rule;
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
                                  {QStringLiteral("etiqueta")}, QStringLiteral("folder"),
                                  QStringLiteral("#abcdef")));
    const QModelIndex updated = model.index(0, 0);
    QCOMPARE(model.data(updated, WorkspaceListModel::NameRole).toString(), QStringLiteral("Novo"));
    QCOMPARE(model.data(updated, WorkspaceListModel::DescriptionRole).toString(),
             QStringLiteral("Descrição"));
    QCOMPARE(model.data(updated, WorkspaceListModel::TagsRole).toStringList(),
             QStringList({QStringLiteral("etiqueta")}));
    QCOMPARE(model.data(updated, WorkspaceListModel::IconNameRole).toString(),
             QStringLiteral("folder"));

    QVERIFY(!model.updateWorkspace(created->id, QStringLiteral(" "), QString(), {}, QString(),
                                   QString()));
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

void WorkspaceListModelTest::totalCountIncludesArchivedAndIgnoresFilters() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));

    WorkspaceListModel model(&repository);
    QSignalSpy totalCountSpy(&model, &WorkspaceListModel::totalCountChanged);
    QVERIFY(totalCountSpy.isValid());
    QCOMPARE(model.count(), 0);
    QCOMPARE(model.totalCount(), 0);

    QVERIFY(model.createWorkspace(QStringLiteral("Activo"), QString()));
    QVERIFY(model.createWorkspace(QStringLiteral("Arquivado"), QString()));
    QCOMPARE(model.count(), 2);
    QCOMPARE(model.totalCount(), 2);

    const QString archivedId =
        model.data(model.index(1, 0), WorkspaceListModel::WorkspaceIdRole).toString();
    QVERIFY(!archivedId.isEmpty());
    QVERIFY(model.archiveWorkspace(archivedId, true));
    QCOMPARE(model.count(), 1);
    QCOMPARE(model.totalCount(), 2);

    model.setSearchFilter(QStringLiteral("sem resultados"));
    QCOMPARE(model.count(), 0);
    QCOMPARE(model.totalCount(), 2);

    model.setShowArchived(true);
    QCOMPARE(model.count(), 0);
    QCOMPARE(model.totalCount(), 2);
    model.setSearchFilter(QString());
    QCOMPARE(model.count(), 2);

    QVERIFY(model.removeWorkspace(archivedId));
    QCOMPARE(model.count(), 1);
    QCOMPARE(model.totalCount(), 1);
    QCOMPARE(totalCountSpy.count(), 3);
}

void WorkspaceListModelTest::favoriteWorkspacesIgnoreSearchAndRespectArchiveVisibility() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));

    WorkspaceListModel model(&repository);
    QVERIFY(model.createWorkspace(QStringLiteral("Activo"), QString()));
    QVERIFY(model.createWorkspace(QStringLiteral("Arquivado"), QString()));
    const QString activeId =
        model.data(model.index(0, 0), WorkspaceListModel::WorkspaceIdRole).toString();
    const QString archivedId =
        model.data(model.index(1, 0), WorkspaceListModel::WorkspaceIdRole).toString();
    QVERIFY(model.toggleFavorite(activeId));
    QVERIFY(model.toggleFavorite(archivedId));
    QVERIFY(model.archiveWorkspace(archivedId, true));

    QVariantList favorites = model.favoriteWorkspaces();
    QCOMPARE(favorites.size(), 1);
    QVariantMap active = favorites.constFirst().toMap();
    QCOMPARE(active.value(QStringLiteral("workspaceId")).toString(), activeId);
    QCOMPARE(active.value(QStringLiteral("name")).toString(), QStringLiteral("Activo"));
    QCOMPARE(active.value(QStringLiteral("iconName")).toString(), QString());
    QCOMPARE(active.value(QStringLiteral("favorite")).toBool(), true);

    model.setSearchFilter(QStringLiteral("sem resultados"));
    QCOMPARE(model.count(), 0);
    QCOMPARE(model.favoriteWorkspaces().size(), 1);

    model.setShowArchived(true);
    QCOMPARE(model.count(), 0);
    favorites = model.favoriteWorkspaces();
    QCOMPARE(favorites.size(), 2);
    QCOMPARE(favorites.at(1).toMap().value(QStringLiteral("workspaceId")).toString(), archivedId);
}

void WorkspaceListModelTest::workspaceIdentityIgnoresSearchAndArchiveFilters() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));

    WorkspaceListModel model(&repository);
    QVERIFY(model.createWorkspace(QStringLiteral("Arquivado"), QString()));
    const QString workspaceId =
        model.data(model.index(0, 0), WorkspaceListModel::WorkspaceIdRole).toString();
    QVERIFY(!workspaceId.isEmpty());
    QVERIFY(model.archiveWorkspace(workspaceId, true));
    QCOMPARE(model.count(), 0);

    model.setSearchFilter(QStringLiteral("sem resultados"));
    QCOMPARE(model.count(), 0);
    QVERIFY(model.containsWorkspace(workspaceId));
    const QVariantMap info = model.workspaceInfo(workspaceId);
    QCOMPARE(info.value(QStringLiteral("workspaceId")).toString(), workspaceId);
    QCOMPARE(info.value(QStringLiteral("name")).toString(), QStringLiteral("Arquivado"));
    QVERIFY(info.value(QStringLiteral("archived")).toBool());

    QVERIFY(model.archiveWorkspace(workspaceId, false));
    model.setSearchFilter(QString());
    QVERIFY(model.removeWorkspace(workspaceId));
    QVERIFY(!model.containsWorkspace(workspaceId));
    QVERIFY(model.workspaceInfo(workspaceId).isEmpty());
}

void WorkspaceListModelTest::editsAppearanceAndRejectsInvalidValues() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const auto created = repository.create(QStringLiteral("Aparência"), QString(), &error);
    QVERIFY2(created.has_value(), qPrintable(error));

    WorkspaceListModel model(&repository);
    QVERIFY(model.updateWorkspace(created->id, QStringLiteral("Aparência"), QString(), {},
                                  QStringLiteral("applications-games"), QStringLiteral("#3daee9")));
    QCOMPARE(model.data(model.index(0, 0), WorkspaceListModel::IconNameRole).toString(),
             QStringLiteral("applications-games"));
    QCOMPARE(model.data(model.index(0, 0), WorkspaceListModel::AccentColorRole).toString(),
             QStringLiteral("#3daee9"));
    QCOMPARE(repository.listAll(&error).constFirst().accentColor, QStringLiteral("#3daee9"));

    QVERIFY(!model.updateWorkspace(created->id, QStringLiteral("Aparência"), QString(), {},
                                   QString(), QStringLiteral("nao-e-uma-cor")));
    QVERIFY(!model.errorMessage().isEmpty());
    QCOMPARE(model.data(model.index(0, 0), WorkspaceListModel::AccentColorRole).toString(),
             QStringLiteral("#3daee9"));

    QVERIFY(!model.updateWorkspace(created->id, QStringLiteral("Aparência"), QString(), {},
                                   QStringLiteral("../fora"), QString()));
    QVERIFY(!model.errorMessage().isEmpty());
    QCOMPARE(model.data(model.index(0, 0), WorkspaceListModel::IconNameRole).toString(),
             QStringLiteral("applications-games"));

    model.clearError();
    QVERIFY(model.errorMessage().isEmpty());
    QVERIFY(model.updateWorkspace(created->id, QStringLiteral("Aparência"), QString(), {},
                                  QString(), QString()));
    QVERIFY(model.errorMessage().isEmpty());
}

void WorkspaceListModelTest::emitsChangeSignalsForMutationsAndErrors() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const auto created = repository.create(QStringLiteral("Sinais"), QString(), &error);
    QVERIFY2(created.has_value(), qPrintable(error));

    WorkspaceListModel model(&repository);
    QSignalSpy countSpy(&model, &WorkspaceListModel::countChanged);
    QSignalSpy errorSpy(&model, &WorkspaceListModel::errorMessageChanged);
    QSignalSpy statusSpy(&model, &WorkspaceListModel::statusMessageChanged);
    QSignalSpy archivedSpy(&model, &WorkspaceListModel::showArchivedChanged);

    QVERIFY(model.duplicateWorkspace(created->id));
    QCOMPARE(countSpy.count(), 1);
    QCOMPARE(errorSpy.count(), 0);

    QVERIFY(model.archiveWorkspace(created->id, true));
    QCOMPARE(countSpy.count(), 2);
    QVERIFY(model.archiveWorkspace(created->id, false));
    QCOMPARE(countSpy.count(), 3);

    QVERIFY(model.toggleFavorite(created->id));
    QVERIFY(model.data(model.index(0, 0), WorkspaceListModel::FavoriteRole).toBool());
    QCOMPARE(countSpy.count(), 3);

    QVERIFY(!model.toggleFavorite(QStringLiteral("inexistente")));
    QCOMPARE(errorSpy.count(), 1);

    QVERIFY(model.exportWorkspaceToFile(
        created->id,
        QUrl::fromLocalFile(temporaryDirectory.filePath(QStringLiteral("sinais.json")))));
    QCOMPARE(statusSpy.count(), 1);
    QVERIFY(!model.statusMessage().isEmpty());

    model.setShowArchived(true);
    QCOMPARE(model.count(), 2);
    QCOMPARE(countSpy.count(), 3);
    QCOMPARE(archivedSpy.count(), 1);
}

void WorkspaceListModelTest::searchesDescriptionAndTags() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const auto created = repository.create(QStringLiteral("Projeto"),
                                           QStringLiteral("Documentação do Texas"), &error);
    QVERIFY2(created.has_value(), qPrintable(error));
    Workspace seeded = *created;
    seeded.tags = {QStringLiteral("planeamento"), QStringLiteral("foco")};
    QVERIFY2(repository.update(seeded, &error), qPrintable(error));

    WorkspaceListModel model(&repository);
    model.setSearchFilter(QStringLiteral("TEXAS"));
    QCOMPARE(namesFrom(model), QStringList({QStringLiteral("Projeto")}));
    model.setSearchFilter(QStringLiteral("plane"));
    QCOMPARE(namesFrom(model), QStringList({QStringLiteral("Projeto")}));
    model.setSearchFilter(QStringLiteral("  foco  "));
    QCOMPARE(namesFrom(model), QStringList({QStringLiteral("Projeto")}));
    model.setSearchFilter(QStringLiteral("nada-corresponde"));
    QCOMPARE(model.count(), 0);
    model.setSearchFilter(QString());
    QCOMPARE(model.count(), 1);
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

void WorkspaceListModelTest::exportsAndImportsProfilesAndRules() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const auto created = repository.create(QStringLiteral("Completo"), QString(), &error);
    QVERIFY2(created.has_value(), qPrintable(error));

    WorkspaceListModel model(&repository);
    QVERIFY2(model.saveProfile(created->id, profileMap()), qPrintable(model.errorMessage()));
    QVariantMap userRule = userRuleMap();
    userRule.insert(QStringLiteral("id"), QUuid::createUuid().toString(QUuid::WithoutBraces));
    QVERIFY2(model.saveUserRule(created->id, userRule), qPrintable(model.errorMessage()));

    const QString path = temporaryDirectory.filePath(QStringLiteral("completo.json"));
    const QUrl fileUrl = QUrl::fromLocalFile(path);
    QVERIFY2(model.exportWorkspaceToFile(created->id, fileUrl), qPrintable(model.errorMessage()));

    QFile exported(path);
    QVERIFY(exported.open(QIODevice::ReadOnly));
    const QJsonObject root = QJsonDocument::fromJson(exported.readAll()).object();
    exported.close();
    QCOMPARE(root.value(QStringLiteral("schemaVersion")).toInt(), 4);
    const QJsonObject workspace = root.value(QStringLiteral("workspace")).toObject();
    QCOMPARE(workspace.value(QStringLiteral("profiles")).toArray().size(), 1);
    QCOMPARE(workspace.value(QStringLiteral("matchRules")).toArray().size(), 1);

    QVERIFY(model.removeWorkspace(created->id));
    QVERIFY2(model.importWorkspaceFromFile(fileUrl), qPrintable(model.errorMessage()));

    QCOMPARE(model.profiles(created->id).size(), 1);
    const QVariantMap restoredProfile = model.profiles(created->id).constFirst().toMap();
    QCOMPARE(restoredProfile.value(QStringLiteral("name")).toString(), QStringLiteral("Portátil"));
    QCOMPARE(restoredProfile.value(QStringLiteral("rules")).toList().size(), 1);
    QCOMPARE(model.userRules(created->id).size(), 1);
    QCOMPARE(model.userRules(created->id)
                 .constFirst()
                 .toMap()
                 .value(QStringLiteral("windowRole"))
                 .toString(),
             QStringLiteral("mainWindow"));
}

void WorkspaceListModelTest::managesLaunchEntriesWithValidation() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const auto created = repository.create(QStringLiteral("Acções"), QString(), &error);
    QVERIFY2(created.has_value(), qPrintable(error));
    WorkspaceListModel model(&repository);

    QVERIFY(model.addLaunchEntry(created->id, QStringLiteral("org.kde.kate.desktop"), QString(),
                                 {QStringLiteral("--new")}, temporaryDirectory.path(),
                                 QStringLiteral("application"), 0));
    QVERIFY(model.errorMessage().isEmpty());
    const QVariantList rows = model.launchEntries(created->id);
    QCOMPARE(rows.size(), 1);
    const QVariantMap row = rows.constFirst().toMap();
    QCOMPARE(row.value(QStringLiteral("desktopId")).toString(),
             QStringLiteral("org.kde.kate.desktop"));
    QCOMPARE(row.value(QStringLiteral("arguments")).toStringList(),
             QStringList({QStringLiteral("--new")}));

    const QString id = row.value(QStringLiteral("id")).toString();
    QVERIFY2(model.updateLaunchEntry(id, QString(), QStringLiteral("https://example.test"), {}, {},
                                     QStringLiteral("url"), 1),
             qPrintable(model.errorMessage()));
    const QVariantMap updated = model.launchEntries(created->id).constFirst().toMap();
    QCOMPARE(updated.value(QStringLiteral("type")).toString(), QStringLiteral("url"));
    QCOMPARE(updated.value(QStringLiteral("sortOrder")).toInt(), 1);
    QVERIFY(model.removeLaunchEntry(id));
    QVERIFY(model.launchEntries(created->id).isEmpty());

    QVERIFY(!model.addLaunchEntry(created->id, QStringLiteral("../mal.desktop"), QString(), {}, {},
                                  QStringLiteral("application"), 0));
    QVERIFY(!model.errorMessage().isEmpty());
    QVERIFY(!model.addLaunchEntry(created->id, QString(), QStringLiteral("https://example.test"),
                                  {QStringLiteral("a;rm -rf")}, {}, QStringLiteral("url"), 0));
    QVERIFY(!model.errorMessage().isEmpty());
    QVERIFY(!model.addLaunchEntry(created->id, QString(), QStringLiteral("../fora"), {}, {},
                                  QStringLiteral("file"), 0));
    QVERIFY(!model.errorMessage().isEmpty());
    QVERIFY(!model.addLaunchEntry(created->id, QString(), QString(), {}, {},
                                  QStringLiteral("desconhecido"), 0));
    QVERIFY(!model.errorMessage().isEmpty());
    QVERIFY(model.launchEntries(created->id).isEmpty());
}

void WorkspaceListModelTest::managesProfilesWithValidation() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const auto created = repository.create(QStringLiteral("Perfis"), QString(), &error);
    QVERIFY2(created.has_value(), qPrintable(error));
    WorkspaceListModel model(&repository);

    QVERIFY2(model.saveProfile(created->id, profileMap()), qPrintable(model.errorMessage()));
    const QVariantList rows = model.profiles(created->id);
    QCOMPARE(rows.size(), 1);
    const QVariantMap row = rows.constFirst().toMap();
    const QString id = row.value(QStringLiteral("id")).toString();
    QVERIFY(!id.isEmpty());
    QCOMPARE(row.value(QStringLiteral("workspaceId")).toString(), created->id);
    QCOMPARE(row.value(QStringLiteral("name")).toString(), QStringLiteral("Portátil"));
    QCOMPARE(row.value(QStringLiteral("scalePercent")).toInt(), 125);
    QCOMPARE(row.value(QStringLiteral("rules")).toList().size(), 1);

    QVariantMap changed = profileMap();
    changed.insert(QStringLiteral("id"), id);
    changed.insert(QStringLiteral("name"), QStringLiteral("Novo nome"));
    QVERIFY2(model.saveProfile(created->id, changed), qPrintable(model.errorMessage()));
    QCOMPARE(model.profiles(created->id).size(), 1);
    QCOMPARE(
        model.profiles(created->id).constFirst().toMap().value(QStringLiteral("name")).toString(),
        QStringLiteral("Novo nome"));

    QVariantMap invalid = profileMap();
    invalid.insert(QStringLiteral("scalePercent"), 0);
    QVERIFY(!model.saveProfile(created->id, invalid));
    QVERIFY(!model.errorMessage().isEmpty());
    invalid = profileMap();
    invalid.insert(QStringLiteral("name"), QStringLiteral("a;rm -rf /tmp"));
    QVERIFY(!model.saveProfile(created->id, invalid));
    QVERIFY(!model.errorMessage().isEmpty());
    QVariantMap badRule = profileRuleMap();
    badRule.insert(QStringLiteral("desktop"), -5);
    invalid = profileMap();
    invalid.insert(QStringLiteral("rules"), QVariantList{badRule});
    QVERIFY(!model.saveProfile(created->id, invalid));
    QVERIFY(!model.errorMessage().isEmpty());
    QCOMPARE(model.profiles(created->id).size(), 1);

    QVERIFY(model.removeProfile(created->id, id));
    QVERIFY(model.profiles(created->id).isEmpty());
    QVERIFY(!model.removeProfile(created->id, id));
    QVERIFY(!model.errorMessage().isEmpty());
}

void WorkspaceListModelTest::rejectsNonObjectSelector() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const auto created = repository.create(QStringLiteral("Selectores"), QString(), &error);
    QVERIFY2(created.has_value(), qPrintable(error));
    WorkspaceListModel model(&repository);

    QVariantMap rule = profileRuleMap();
    rule.insert(QStringLiteral("selector"), QStringLiteral("nao-e-objecto"));
    QVariantMap profile = profileMap();
    profile.insert(QStringLiteral("rules"), QVariantList{rule});
    QVERIFY(!model.saveProfile(created->id, profile));
    QVERIFY(model.errorMessage().contains(QStringLiteral("selector")));
    QVERIFY(model.profiles(created->id).isEmpty());
}

void WorkspaceListModelTest::managesUserRulesWithValidation() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const auto created = repository.create(QStringLiteral("Regras"), QString(), &error);
    QVERIFY2(created.has_value(), qPrintable(error));
    WorkspaceListModel model(&repository);

    QVERIFY2(model.saveUserRule(created->id, userRuleMap()), qPrintable(model.errorMessage()));
    const QVariantList rows = model.userRules(created->id);
    QCOMPARE(rows.size(), 1);
    const QString id = rows.constFirst().toMap().value(QStringLiteral("id")).toString();
    QVERIFY(!id.isEmpty());
    QCOMPARE(rows.constFirst().toMap().value(QStringLiteral("workspaceId")).toString(),
             created->id);
    QVERIFY(rows.constFirst().toMap().value(QStringLiteral("enabled")).toBool());

    QVariantMap changed = userRuleMap();
    changed.insert(QStringLiteral("id"), id);
    changed.insert(QStringLiteral("windowRole"), QStringLiteral("otherRole"));
    QVERIFY2(model.saveUserRule(created->id, changed), qPrintable(model.errorMessage()));
    QCOMPARE(model.userRules(created->id).size(), 1);
    QCOMPARE(model.userRules(created->id)
                 .constFirst()
                 .toMap()
                 .value(QStringLiteral("windowRole"))
                 .toString(),
             QStringLiteral("otherRole"));

    QVariantMap invalid = userRuleMap();
    invalid.insert(QStringLiteral("desktopFileName"), QStringLiteral("../mal.desktop"));
    QVERIFY(!model.saveUserRule(created->id, invalid));
    QVERIFY(!model.errorMessage().isEmpty());
    invalid = userRuleMap();
    invalid.insert(QStringLiteral("normalizedTitle"), QStringLiteral("uma\nlinha"));
    QVERIFY(!model.saveUserRule(created->id, invalid));
    QVERIFY(!model.errorMessage().isEmpty());
    invalid = userRuleMap();
    invalid.insert(QStringLiteral("resourceClass"), QStringLiteral("kate`id"));
    QVERIFY(!model.saveUserRule(created->id, invalid));
    QVERIFY(!model.errorMessage().isEmpty());
    QCOMPARE(model.userRules(created->id).size(), 1);

    QVERIFY(model.removeUserRule(created->id, id));
    QVERIFY(model.userRules(created->id).isEmpty());
    QVERIFY(!model.removeUserRule(created->id, id));
    QVERIFY(!model.errorMessage().isEmpty());
}

void WorkspaceListModelTest::editorDraftValidationAndWorkspaceIsolation() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const auto first = repository.create(QStringLiteral("Primeiro"), QString(), &error);
    const auto second = repository.create(QStringLiteral("Segundo"), QString(), &error);
    QVERIFY2(first.has_value() && second.has_value(), qPrintable(error));
    WorkspaceListModel model(&repository);

    QVariantMap spoofed = profileMap();
    spoofed.insert(QStringLiteral("workspaceId"), second->id);
    spoofed.insert(QStringLiteral("id"), QStringLiteral("../perfil;rm -rf /tmp"));
    QVERIFY2(model.saveProfile(first->id, spoofed), qPrintable(model.errorMessage()));
    QCOMPARE(model.profiles(first->id).size(), 1);
    QVERIFY(model.profiles(second->id).isEmpty());
    const QString profileId =
        model.profiles(first->id).constFirst().toMap().value(QStringLiteral("id")).toString();
    QVERIFY(!QUuid::fromString(profileId).isNull());
    QVERIFY(profileId != spoofed.value(QStringLiteral("id")).toString());

    QVariantMap spoofedRule = userRuleMap();
    spoofedRule.insert(QStringLiteral("workspaceId"), second->id);
    spoofedRule.insert(QStringLiteral("id"), QStringLiteral("regra\nmaliciosa"));
    QVERIFY2(model.saveUserRule(first->id, spoofedRule), qPrintable(model.errorMessage()));
    QCOMPARE(model.userRules(first->id).size(), 1);
    QVERIFY(model.userRules(second->id).isEmpty());
    const QString ruleId =
        model.userRules(first->id).constFirst().toMap().value(QStringLiteral("id")).toString();
    QVERIFY(!QUuid::fromString(ruleId).isNull());
    QVERIFY(ruleId != spoofedRule.value(QStringLiteral("id")).toString());

    // Um UUID válido pertencente a outro contexto não pode transferir o registo.
    QVariantMap stolen = profileMap();
    stolen.insert(QStringLiteral("id"), profileId);
    QVERIFY2(model.saveProfile(second->id, stolen), qPrintable(model.errorMessage()));
    QCOMPARE(model.profiles(first->id).size(), 1);
    QCOMPARE(model.profiles(second->id).size(), 1);
    const QString secondProfileId =
        model.profiles(second->id).constFirst().toMap().value(QStringLiteral("id")).toString();
    QVERIFY(secondProfileId != profileId);
    QCOMPARE(
        model.profiles(first->id).constFirst().toMap().value(QStringLiteral("name")).toString(),
        QStringLiteral("Portátil"));

    model.clearError();
    QVERIFY(!model.validateLayoutDraft(
        QVariantList{QVariantMap{{QStringLiteral("name"), QStringLiteral("x;rm")}}},
        QVariantList{}));
    QVERIFY(!model.errorMessage().isEmpty());
    QVERIFY(!model.saveLayoutDraft(
        first->id, QVariantList{QVariantMap{{QStringLiteral("name"), QStringLiteral("x;rm")}}},
        QVariantList{}));
    QCOMPARE(model.profiles(first->id).size(), 1);

    QVariantMap validProfile = profileMap();
    validProfile.insert(QStringLiteral("id"), profileId);
    QVERIFY2(model.validateLayoutDraft(QVariantList{validProfile}, QVariantList{userRuleMap()}),
             qPrintable(model.errorMessage()));
    QVERIFY(!model.statusMessage().isEmpty());
    QVERIFY2(
        model.saveLayoutDraft(first->id, QVariantList{validProfile}, QVariantList{userRuleMap()}),
        qPrintable(model.errorMessage()));
    QCOMPARE(model.profiles(first->id).size(), 1);
    QCOMPARE(model.profiles(first->id).constFirst().toMap().value(QStringLiteral("id")).toString(),
             profileId);
    QCOMPARE(model.userRules(first->id).size(), 2);

    // A remoção é sempre limitada ao workspace da chamada, mesmo com um id válido alheio.
    QVariantMap secondUserRule = userRuleMap();
    QVERIFY2(model.saveUserRule(second->id, secondUserRule), qPrintable(model.errorMessage()));
    const QString secondRuleId =
        model.userRules(second->id).constFirst().toMap().value(QStringLiteral("id")).toString();
    QVERIFY(!model.removeProfile(first->id, secondProfileId));
    QVERIFY(!model.removeUserRule(first->id, secondRuleId));
    QCOMPARE(model.profiles(second->id).size(), 1);
    QCOMPARE(model.userRules(second->id).size(), 1);
    QVERIFY(model.removeProfile(second->id, secondProfileId));
    QVERIFY(model.removeUserRule(second->id, secondRuleId));
    QVERIFY(model.profiles(second->id).isEmpty());
    QVERIFY(model.userRules(second->id).isEmpty());
}

void WorkspaceListModelTest::saveLayoutDraftKeepsOtherWorkspaceRecords() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const auto first = repository.create(QStringLiteral("Primeiro"), QString(), &error);
    const auto second = repository.create(QStringLiteral("Segundo"), QString(), &error);
    QVERIFY2(first.has_value() && second.has_value(), qPrintable(error));
    WorkspaceListModel model(&repository);

    QVERIFY2(model.saveProfile(first->id, profileMap()), qPrintable(model.errorMessage()));
    QVERIFY2(model.saveUserRule(first->id, userRuleMap()), qPrintable(model.errorMessage()));
    const QString firstProfileId =
        model.profiles(first->id).constFirst().toMap().value(QStringLiteral("id")).toString();
    const QString firstRuleId =
        model.userRules(first->id).constFirst().toMap().value(QStringLiteral("id")).toString();

    QVariantMap stolenProfile = profileMap();
    stolenProfile.insert(QStringLiteral("id"), firstProfileId);
    stolenProfile.insert(QStringLiteral("workspaceId"), first->id);
    QVariantMap stolenRule = userRuleMap();
    stolenRule.insert(QStringLiteral("id"), firstRuleId);
    stolenRule.insert(QStringLiteral("workspaceId"), first->id);

    QVERIFY2(
        model.saveLayoutDraft(second->id, QVariantList{stolenProfile}, QVariantList{stolenRule}),
        qPrintable(model.errorMessage()));
    QVERIFY(model.errorMessage().isEmpty());

    const QList<LayoutProfile> firstProfiles = repository.profiles(first->id, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(firstProfiles.size(), 1);
    QCOMPARE(firstProfiles.constFirst().id, firstProfileId);
    const QList<UserMatchRule> firstRules = repository.userRules(first->id, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(firstRules.size(), 1);
    QCOMPARE(firstRules.constFirst().id, firstRuleId);

    const QList<LayoutProfile> secondProfiles = repository.profiles(second->id, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(secondProfiles.size(), 1);
    QVERIFY(!QUuid::fromString(secondProfiles.constFirst().id).isNull());
    QVERIFY(secondProfiles.constFirst().id != firstProfileId);
    QCOMPARE(secondProfiles.constFirst().workspaceId, second->id);
    const QList<UserMatchRule> secondRules = repository.userRules(second->id, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(secondRules.size(), 1);
    QVERIFY(!QUuid::fromString(secondRules.constFirst().id).isNull());
    QVERIFY(secondRules.constFirst().id != firstRuleId);
    QCOMPARE(secondRules.constFirst().workspaceId, second->id);
}

void WorkspaceListModelTest::saveLayoutDraftRejectsDanglingUserRuleId() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const auto created = repository.create(QStringLiteral("Referencias"), QString(), &error);
    QVERIFY2(created.has_value(), qPrintable(error));
    WorkspaceListModel model(&repository);

    QVariantMap rule = userRuleMap();
    QVERIFY2(model.saveUserRule(created->id, rule), qPrintable(model.errorMessage()));
    const QString validRuleId =
        model.userRules(created->id).constFirst().toMap().value(QStringLiteral("id")).toString();
    rule.insert(QStringLiteral("id"), validRuleId);

    // Um perfil referencia um id de regra que não existe no rascunho do contexto.
    QVariantMap danglingSelector = profileRuleMap().value(QStringLiteral("selector")).toMap();
    danglingSelector.insert(QStringLiteral("userRuleId"),
                            QUuid::createUuid().toString(QUuid::WithoutBraces));
    QVariantMap danglingWindowRule = profileRuleMap();
    danglingWindowRule.insert(QStringLiteral("selector"), danglingSelector);
    QVariantMap danglingProfile = profileMap();
    danglingProfile.insert(QStringLiteral("rules"), QVariantList{danglingWindowRule});

    QVERIFY(!model.saveLayoutDraft(created->id, QVariantList{danglingProfile}, QVariantList{rule}));
    QVERIFY(model.errorMessage().contains(QStringLiteral("regra de utilizador")));
    QVERIFY(model.profiles(created->id).isEmpty());

    // Uma referência válida continua a ser aceite.
    QVariantMap validSelector = profileRuleMap().value(QStringLiteral("selector")).toMap();
    validSelector.insert(QStringLiteral("userRuleId"), validRuleId);
    QVariantMap validWindowRule = profileRuleMap();
    validWindowRule.insert(QStringLiteral("selector"), validSelector);
    QVariantMap validProfile = profileMap();
    validProfile.insert(QStringLiteral("rules"), QVariantList{validWindowRule});
    QVERIFY2(model.saveLayoutDraft(created->id, QVariantList{validProfile}, QVariantList{rule}),
             qPrintable(model.errorMessage()));
    QCOMPARE(model.profiles(created->id).size(), 1);
}

QTEST_GUILESS_MAIN(WorkspaceListModelTest)

#include "tst_workspace_list_model.moc"
