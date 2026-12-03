#include "infrastructure/workspace_repository.h"

#include <QFile>
#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QUuid>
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
    void crudLaunchEntries();
    void savesSingleWindowLayout();
    void savesAutomationForRoundTrip();
    void rejectsDuplicateSortOrders();
    void leavesDatabaseUsableAfterFailure();
    void searchesNameDescriptionAndTagsCaseInsensitive();
    void databaseFilesArePrivate();
    void saveLayoutDraftRollsBackWholeDraftOnFailure();
    void saveMethodsDoNotOverwriteAnotherWorkspace();
    void savesProfileWithDisplaysRoundTrip();
    void loadsLegacyProfileAsNormalizedDisplaySnapshot();
    void saveCapturedLayoutAndProfileIsAtomic();
    void rejectsCorruptedProfileDisplaysPayload();
    void saveCapturedLayoutAndProfileRejectsWorkspaceMismatch();
};

void WorkspaceRepositoryTest::createsAndListsWorkspace() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));

    const auto created =
        repository.create(QStringLiteral("Desenvolvimento"),
                          QStringLiteral("Código, terminal e documentação"), &error);
    QVERIFY2(created.has_value(), qPrintable(error));

    const QList<Workspace> workspaces = repository.listAll(&error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(workspaces.size(), 1);
    QCOMPARE(workspaces.constFirst().id, created->id);
    QCOMPARE(workspaces.constFirst().name, QStringLiteral("Desenvolvimento"));
    QCOMPARE(workspaces.constFirst().description,
             QStringLiteral("Código, terminal e documentação"));
}

void WorkspaceRepositoryTest::createsWorkspaceWithoutDescription() {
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

void WorkspaceRepositoryTest::rejectsBlankName() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));

    const auto created = repository.create(QStringLiteral("   "), QString(), &error);
    QVERIFY(!created.has_value());
    QVERIFY(!error.isEmpty());
}

void WorkspaceRepositoryTest::removesWorkspace() {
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

void WorkspaceRepositoryTest::crudLaunchEntries() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const auto created = repository.create(QStringLiteral("Acções"), QString(), &error);
    QVERIFY2(created.has_value(), qPrintable(error));

    LaunchEntry entry;
    entry.id = QStringLiteral("entry-1");
    entry.desktopId = QStringLiteral("org.kde.kate.desktop");
    entry.arguments = {QStringLiteral("--new")};
    entry.sortOrder = 2;
    QVERIFY2(repository.addLaunchEntry(created->id, entry, &error), qPrintable(error));

    QList<LaunchEntry> stored = repository.launchEntries(created->id, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(stored.size(), 1);
    QCOMPARE(stored.first().arguments, QStringList({QStringLiteral("--new")}));

    stored.first().desktopId = QStringLiteral("org.kde.konqueror.desktop");
    stored.first().arguments = {QStringLiteral("--url")};
    QVERIFY2(repository.updateLaunchEntry(stored.first(), &error), qPrintable(error));
    stored = repository.launchEntries(created->id, &error);
    QCOMPARE(stored.size(), 1);
    QCOMPARE(stored.first().desktopId, QStringLiteral("org.kde.konqueror.desktop"));
    QCOMPARE(stored.first().arguments, QStringList({QStringLiteral("--url")}));

    QVERIFY2(repository.removeLaunchEntry(entry.id, &error), qPrintable(error));
    QVERIFY(repository.launchEntries(created->id, &error).isEmpty());
    QVERIFY(!repository.removeLaunchEntry(entry.id, &error));
}

void WorkspaceRepositoryTest::savesSingleWindowLayout() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const auto created = repository.create(QStringLiteral("Janelas"), QString(), &error);
    QVERIFY2(created.has_value(), qPrintable(error));

    WindowRule rule;
    rule.windowId = QStringLiteral("janela-1");
    rule.x = 10;
    rule.y = 20;
    rule.width = 800;
    rule.height = 600;
    rule.desktop = 1;
    WindowLayout first;
    first.id = QStringLiteral("layout-1");
    first.windows = {rule};
    QVERIFY2(repository.saveWindowLayout(created->id, first, &error), qPrintable(error));

    WindowLayout replacement;
    replacement.id = QStringLiteral("layout-2");
    rule.x = 30;
    replacement.windows = {rule, rule};
    QVERIFY2(repository.saveWindowLayout(created->id, replacement, &error), qPrintable(error));

    const auto stored = repository.windowLayout(created->id, &error);
    QVERIFY2(stored.has_value(), qPrintable(error));
    QCOMPARE(stored->id, QStringLiteral("layout-2"));
    QCOMPARE(stored->windows.size(), 2);
    QCOMPARE(stored->windows.first().x, 30);
    QCOMPARE(stored->windows.first().desktop, 1);
}

void WorkspaceRepositoryTest::savesAutomationForRoundTrip() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const auto created = repository.create(QStringLiteral("Automatizações"), QString(), &error);
    QVERIFY2(created.has_value(), qPrintable(error));

    AutomationAction action;
    action.id = QStringLiteral("action-1");
    action.type = QStringLiteral("openUrl");
    action.target = QStringLiteral("https://example.test");
    action.delayMs = 250;
    Automation automation;
    automation.id = QStringLiteral("auto-1");
    automation.workspaceId = created->id;
    automation.name = QStringLiteral("Arranque");
    automation.trigger = QStringLiteral("manual");
    automation.actions = {action};
    QVERIFY2(repository.saveAutomation(automation, &error), qPrintable(error));

    const QList<Automation> stored = repository.automations(created->id, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(stored.size(), 1);
    QCOMPARE(stored.first().actions.first().target, QStringLiteral("https://example.test"));
    QCOMPARE(stored.first().actions.first().delayMs, 250);

    action.target = QStringLiteral("https://outro.test");
    automation.actions = {action};
    QVERIFY2(repository.saveAutomation(automation, &error), qPrintable(error));
    QCOMPARE(repository.automations(created->id, &error).size(), 1);
    QCOMPARE(repository.automations(created->id, &error).first().actions.first().target,
             QStringLiteral("https://outro.test"));
}

void WorkspaceRepositoryTest::rejectsDuplicateSortOrders() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const auto created = repository.create(QStringLiteral("Único"), QString(), &error);
    QVERIFY2(created.has_value(), qPrintable(error));
    QVERIFY(!repository.reorder({created->id, created->id}, &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(!repository.reorder({}, &error));
    QVERIFY2(repository.reorder({created->id}, &error), qPrintable(error));
}

void WorkspaceRepositoryTest::leavesDatabaseUsableAfterFailure() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const auto created = repository.create(QStringLiteral("Transacções"), QString(), &error);
    QVERIFY2(created.has_value(), qPrintable(error));

    QVERIFY(!repository.duplicate(QStringLiteral("inexistente"), &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(!repository.reorder({QStringLiteral("inexistente")}, &error));
    QVERIFY(!error.isEmpty());

    const auto copy = repository.duplicate(created->id, &error);
    QVERIFY2(copy.has_value(), qPrintable(error));
    QVERIFY2(repository.reorder({copy->id, created->id}, &error), qPrintable(error));
    QCOMPARE(repository.listAll(&error).size(), 2);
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

void WorkspaceRepositoryTest::databaseFilesArePrivate() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString path = temporaryDirectory.filePath(QStringLiteral("test.sqlite3"));

    WorkspaceRepository repository(path);
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const auto created = repository.create(QStringLiteral("Privado"), QString(), &error);
    QVERIFY2(created.has_value(), qPrintable(error));

    const QFile::Permissions ownerOnly =
        QFile::ReadOwner | QFile::WriteOwner | QFile::ReadUser | QFile::WriteUser;
    QCOMPARE(QFileInfo(path).permissions(), ownerOnly);
    for (const QString& suffix : {QStringLiteral("-wal"), QStringLiteral("-shm")}) {
        const QString sidecar = path + suffix;
        QVERIFY2(QFileInfo::exists(sidecar), qPrintable(sidecar));
        QCOMPARE(QFileInfo(sidecar).permissions(), ownerOnly);
    }
}

void WorkspaceRepositoryTest::saveLayoutDraftRollsBackWholeDraftOnFailure() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString path = temporaryDirectory.filePath(QStringLiteral("test.sqlite3"));

    WorkspaceRepository repository(path);
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const auto created = repository.create(QStringLiteral("Rascunho"), QString(), &error);
    QVERIFY2(created.has_value(), qPrintable(error));

    LayoutProfile seededProfile;
    seededProfile.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    seededProfile.workspaceId = created->id;
    seededProfile.name = QStringLiteral("Semeado");
    QVERIFY2(repository.saveProfile(seededProfile, &error), qPrintable(error));
    UserMatchRule seededRule;
    seededRule.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    seededRule.workspaceId = created->id;
    seededRule.resourceClass = QStringLiteral("semeado");
    QVERIFY2(repository.saveUserRule(seededRule, &error), qPrintable(error));

    // Uma ligação separada injeta a falha na segunda escrita do rascunho.
    const QString connectionName =
        QStringLiteral("inject-%1").arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
    QSqlDatabase injector = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
    injector.setDatabaseName(path);
    QVERIFY2(injector.open(), qPrintable(injector.lastError().text()));
    QSqlQuery injectorQuery(injector);
    QVERIFY2(injectorQuery.exec(
                 QStringLiteral("CREATE TRIGGER fail_match_rules BEFORE INSERT ON match_rules "
                                "BEGIN SELECT RAISE(ABORT, 'inject'); END")),
             qPrintable(injectorQuery.lastError().text()));

    QList<LayoutProfile> profiles;
    for (int index = 0; index < 2; ++index) {
        LayoutProfile profile;
        profile.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        profile.workspaceId = created->id;
        profile.name = QStringLiteral("Novo %1").arg(index);
        profiles.append(profile);
    }
    QList<UserMatchRule> rules;
    for (int index = 0; index < 2; ++index) {
        UserMatchRule rule;
        rule.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        rule.workspaceId = created->id;
        rule.resourceClass = QStringLiteral("novo-%1").arg(index);
        rules.append(rule);
    }

    QVERIFY(!repository.saveLayoutDraft(created->id, profiles, rules, &error));
    QVERIFY(!error.isEmpty());

    error.clear();
    const QList<LayoutProfile> storedProfiles = repository.profiles(created->id, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(storedProfiles.size(), 1);
    QCOMPARE(storedProfiles.constFirst().id, seededProfile.id);
    QCOMPARE(storedProfiles.constFirst().name, seededProfile.name);
    const QList<UserMatchRule> storedRules = repository.userRules(created->id, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(storedRules.size(), 1);
    QCOMPARE(storedRules.constFirst().id, seededRule.id);
    QCOMPARE(storedRules.constFirst().resourceClass, seededRule.resourceClass);

    QVERIFY2(injectorQuery.exec(QStringLiteral("DROP TRIGGER fail_match_rules")),
             qPrintable(injectorQuery.lastError().text()));
    injectorQuery.clear();
    injector.close();
    injector = QSqlDatabase();
    QSqlDatabase::removeDatabase(connectionName);
}

void WorkspaceRepositoryTest::saveMethodsDoNotOverwriteAnotherWorkspace() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const auto first = repository.create(QStringLiteral("Primeiro"), QString(), &error);
    const auto second = repository.create(QStringLiteral("Segundo"), QString(), &error);
    QVERIFY2(first.has_value() && second.has_value(), qPrintable(error));

    LayoutProfile profile;
    profile.id = QStringLiteral("perfil-1");
    profile.workspaceId = first->id;
    profile.name = QStringLiteral("Original");
    QVERIFY2(repository.saveProfile(profile, &error), qPrintable(error));
    UserMatchRule rule;
    rule.id = QStringLiteral("regra-1");
    rule.workspaceId = first->id;
    rule.resourceClass = QStringLiteral("original");
    QVERIFY2(repository.saveUserRule(rule, &error), qPrintable(error));
    Automation automation;
    automation.id = QStringLiteral("auto-1");
    automation.workspaceId = first->id;
    automation.name = QStringLiteral("Original");
    automation.trigger = QStringLiteral("manual");
    QVERIFY2(repository.saveAutomation(automation, &error), qPrintable(error));

    // Ids do primeiro contexto com o workspace do segundo não podem apagar nem substituir os
    // registos originais.
    profile.workspaceId = second->id;
    profile.name = QStringLiteral("Falsificado");
    repository.saveProfile(profile, &error);
    rule.workspaceId = second->id;
    rule.resourceClass = QStringLiteral("falsificado");
    repository.saveUserRule(rule, &error);
    automation.workspaceId = second->id;
    automation.name = QStringLiteral("Falsificado");
    repository.saveAutomation(automation, &error);

    error.clear();
    const QList<LayoutProfile> storedProfiles = repository.profiles(first->id, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(storedProfiles.size(), 1);
    QCOMPARE(storedProfiles.constFirst().id, profile.id);
    QCOMPARE(storedProfiles.constFirst().name, QStringLiteral("Original"));
    const QList<UserMatchRule> storedRules = repository.userRules(first->id, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(storedRules.size(), 1);
    QCOMPARE(storedRules.constFirst().id, rule.id);
    QCOMPARE(storedRules.constFirst().resourceClass, QStringLiteral("original"));
    const QList<Automation> storedAutomations = repository.automations(first->id, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(storedAutomations.size(), 1);
    QCOMPARE(storedAutomations.constFirst().id, automation.id);
    QCOMPARE(storedAutomations.constFirst().name, QStringLiteral("Original"));
}

void WorkspaceRepositoryTest::savesProfileWithDisplaysRoundTrip() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const auto created = repository.create(QStringLiteral("Multi-monitor"), QString(), &error);
    QVERIFY2(created.has_value(), qPrintable(error));

    LayoutProfile profile;
    profile.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    profile.workspaceId = created->id;
    profile.name = QStringLiteral("Escritório");
    profile.outputKey = QStringLiteral("DP-1");
    profile.outputSerial = QStringLiteral("SER-A");
    profile.width = 1920;
    profile.height = 1080;
    profile.scalePercent = 100;
    profile.isDefault = true;

    DisplaySnapshot primary;
    primary.name = QStringLiteral("DP-1");
    primary.serialNumber = QStringLiteral("SER-A");
    primary.width = 1920;
    primary.height = 1080;
    primary.scalePercent = 100;
    primary.logicalOriginX = 0;
    primary.logicalOriginY = 0;
    primary.hasLogicalOrigin = true;

    DisplaySnapshot secondary;
    secondary.name = QStringLiteral("HDMI-1");
    secondary.serialNumber = QStringLiteral("SER-B");
    secondary.width = 2560;
    secondary.height = 1440;
    secondary.scalePercent = 125;
    secondary.logicalOriginX = 1920;
    secondary.logicalOriginY = 0;
    secondary.hasLogicalOrigin = true;

    profile.displays = {primary, secondary};
    QVERIFY2(repository.saveProfile(profile, &error), qPrintable(error));

    const QList<LayoutProfile> stored = repository.profiles(created->id, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(stored.size(), 1);
    const LayoutProfile loaded = stored.constFirst();
    QCOMPARE(loaded.id, profile.id);
    QCOMPARE(loaded.displays.size(), 2);
    QCOMPARE(loaded.displays.at(0).name, QStringLiteral("DP-1"));
    QCOMPARE(loaded.displays.at(0).serialNumber, QStringLiteral("SER-A"));
    QCOMPARE(loaded.displays.at(0).width, 1920);
    QCOMPARE(loaded.displays.at(0).height, 1080);
    QCOMPARE(loaded.displays.at(0).scalePercent, 100);
    QCOMPARE(loaded.displays.at(0).logicalOriginX, 0);
    QCOMPARE(loaded.displays.at(0).logicalOriginY, 0);
    QCOMPARE(loaded.displays.at(0).hasLogicalOrigin, true);
    QCOMPARE(loaded.displays.at(1).name, QStringLiteral("HDMI-1"));
    QCOMPARE(loaded.displays.at(1).serialNumber, QStringLiteral("SER-B"));
    QCOMPARE(loaded.displays.at(1).width, 2560);
    QCOMPARE(loaded.displays.at(1).height, 1440);
    QCOMPARE(loaded.displays.at(1).scalePercent, 125);
    QCOMPARE(loaded.displays.at(1).logicalOriginX, 1920);
    QCOMPARE(loaded.displays.at(1).logicalOriginY, 0);
    QCOMPARE(loaded.displays.at(1).hasLogicalOrigin, true);
}

void WorkspaceRepositoryTest::loadsLegacyProfileAsNormalizedDisplaySnapshot() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString path = temporaryDirectory.filePath(QStringLiteral("test.sqlite3"));

    WorkspaceRepository repository(path);
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const auto created = repository.create(QStringLiteral("Legado"), QString(), &error);
    QVERIFY2(created.has_value(), qPrintable(error));

    const QString connectionName =
        QStringLiteral("legacy-%1").arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
    {
        QSqlDatabase database =
            QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
        database.setDatabaseName(path);
        QVERIFY2(database.open(), qPrintable(database.lastError().text()));
        QSqlQuery query(database);
        query.prepare(QStringLiteral(
            "INSERT INTO layout_profiles (id, workspace_id, name, output_key, output_serial, "
            "width, "
            "height, scale_percent, is_default, rules, displays) "
            "VALUES ('legacy-profile', :workspace_id, 'Legado', 'eDP-1', 'SER123', 1920, 1080, "
            "125, 0, '[]', '[]')"));
        query.bindValue(QStringLiteral(":workspace_id"), created->id);
        QVERIFY2(query.exec(), qPrintable(query.lastError().text()));
        database.close();
    }
    QSqlDatabase::removeDatabase(connectionName);

    const QList<LayoutProfile> stored = repository.profiles(created->id, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(stored.size(), 1);
    const LayoutProfile loaded = stored.constFirst();
    QCOMPARE(loaded.displays.size(), 1);
    const DisplaySnapshot display = loaded.displays.constFirst();
    QCOMPARE(display.name, QStringLiteral("eDP-1"));
    QCOMPARE(display.serialNumber, QStringLiteral("SER123"));
    QCOMPARE(display.width, 1920);
    QCOMPARE(display.height, 1080);
    QCOMPARE(display.scalePercent, 125);
    QCOMPARE(display.logicalOriginX, 0);
    QCOMPARE(display.logicalOriginY, 0);
    QCOMPARE(display.hasLogicalOrigin, false);
}

void WorkspaceRepositoryTest::saveCapturedLayoutAndProfileIsAtomic() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString path = temporaryDirectory.filePath(QStringLiteral("test.sqlite3"));

    WorkspaceRepository repository(path);
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const auto created = repository.create(QStringLiteral("Atómico"), QString(), &error);
    QVERIFY2(created.has_value(), qPrintable(error));

    WindowLayout layout;
    layout.id = QStringLiteral("layout-1");
    layout.name = QStringLiteral("Layout");
    WindowRule rule;
    rule.windowId = QStringLiteral("win-1");
    rule.width = 800;
    rule.height = 600;
    layout.windows.append(rule);

    LayoutProfile profile;
    profile.id = QStringLiteral("profile-1");
    profile.workspaceId = created->id;
    profile.name = QStringLiteral("Perfil");
    profile.outputKey = QStringLiteral("DP-1");
    profile.width = 1920;
    profile.height = 1080;
    DisplaySnapshot display;
    display.name = QStringLiteral("DP-1");
    display.width = 1920;
    display.height = 1080;
    display.hasLogicalOrigin = true;
    profile.displays = {display};

    QVERIFY2(repository.saveCapturedLayoutAndProfile(created->id, layout, profile, &error),
             qPrintable(error));

    const auto storedLayout = repository.windowLayout(created->id, &error);
    QVERIFY2(storedLayout.has_value(), qPrintable(error));
    QCOMPARE(storedLayout->id, layout.id);
    QCOMPARE(storedLayout->windows.size(), 1);
    const QList<LayoutProfile> storedProfiles = repository.profiles(created->id, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(storedProfiles.size(), 1);
    QCOMPARE(storedProfiles.constFirst().id, profile.id);
    QCOMPARE(storedProfiles.constFirst().displays.size(), 1);
    QCOMPARE(storedProfiles.constFirst().displays.constFirst().hasLogicalOrigin, true);

    // Falha ao gravar o perfil não pode deixar layout parcial.
    const QString connectionName =
        QStringLiteral("inject-%1").arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
    QSqlDatabase injector = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
    injector.setDatabaseName(path);
    QVERIFY2(injector.open(), qPrintable(injector.lastError().text()));
    QSqlQuery injectorQuery(injector);
    QVERIFY2(injectorQuery.exec(QStringLiteral(
                 "CREATE TRIGGER fail_profile_insert BEFORE INSERT ON layout_profiles "
                 "BEGIN SELECT RAISE(ABORT, 'inject'); END")),
             qPrintable(injectorQuery.lastError().text()));

    WindowLayout badLayout;
    badLayout.id = QStringLiteral("layout-bad");
    badLayout.name = QStringLiteral("Bad");
    LayoutProfile badProfile;
    badProfile.id = QStringLiteral("profile-bad");
    badProfile.workspaceId = created->id;
    badProfile.name = QStringLiteral("Bad");
    QVERIFY(!repository.saveCapturedLayoutAndProfile(created->id, badLayout, badProfile, &error));
    QVERIFY(!error.isEmpty());

    error.clear();
    const auto layoutAfterFailure = repository.windowLayout(created->id, &error);
    QVERIFY2(layoutAfterFailure.has_value(), qPrintable(error));
    QCOMPARE(layoutAfterFailure->id, layout.id);
    const QList<LayoutProfile> profilesAfterFailure = repository.profiles(created->id, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(profilesAfterFailure.size(), 1);
    QCOMPARE(profilesAfterFailure.constFirst().id, profile.id);

    QVERIFY2(injectorQuery.exec(QStringLiteral("DROP TRIGGER fail_profile_insert")),
             qPrintable(injectorQuery.lastError().text()));
    injectorQuery.clear();
    injector.close();
    injector = QSqlDatabase();
    QSqlDatabase::removeDatabase(connectionName);
}

void WorkspaceRepositoryTest::rejectsCorruptedProfileDisplaysPayload() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString path = temporaryDirectory.filePath(QStringLiteral("test.sqlite3"));

    WorkspaceRepository repository(path);
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const auto created = repository.create(QStringLiteral("Corrompido"), QString(), &error);
    QVERIFY2(created.has_value(), qPrintable(error));

    const QString connectionName =
        QStringLiteral("corrupt-%1").arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
    {
        QSqlDatabase database =
            QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
        database.setDatabaseName(path);
        QVERIFY2(database.open(), qPrintable(database.lastError().text()));
        QSqlQuery query(database);
        query.prepare(QStringLiteral(
            "INSERT INTO layout_profiles (id, workspace_id, name, output_key, output_serial, "
            "width, "
            "height, scale_percent, is_default, rules, displays) "
            "VALUES ('bad-profile', :workspace_id, 'Bad', 'eDP-1', 'SER123', 1920, 1080, 100, 0, "
            "'[]', '{invalid')"));
        query.bindValue(QStringLiteral(":workspace_id"), created->id);
        QVERIFY2(query.exec(), qPrintable(query.lastError().text()));
        database.close();
    }
    QSqlDatabase::removeDatabase(connectionName);

    QList<LayoutProfile> stored = repository.profiles(created->id, &error);
    QVERIFY(stored.isEmpty());
    QVERIFY2(error.contains(QStringLiteral("inválidos")), qPrintable(error));

    // Wrong type / missing key must also fail closed.
    error.clear();
    const QString connectionName2 =
        QStringLiteral("corrupt2-%1").arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
    {
        QSqlDatabase database =
            QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName2);
        database.setDatabaseName(path);
        QVERIFY2(database.open(), qPrintable(database.lastError().text()));
        QSqlQuery del(database);
        del.prepare(QStringLiteral("DELETE FROM layout_profiles WHERE id = 'bad-profile' AND "
                                   "workspace_id = :workspace_id"));
        del.bindValue(QStringLiteral(":workspace_id"), created->id);
        QVERIFY2(del.exec(), qPrintable(del.lastError().text()));
        QSqlQuery query(database);
        query.prepare(QStringLiteral(
            "INSERT INTO layout_profiles (id, workspace_id, name, output_key, output_serial, "
            "width, height, scale_percent, is_default, rules, displays) "
            "VALUES ('bad-profile-2', :workspace_id, 'Bad', 'eDP-1', 'SER123', 1920, 1080, 100, "
            "0, '[]', '[{\"name\":\"eDP-1\",\"serialNumber\":\"SER123\",\"width\":\"1920\","
            "\"height\":1080,\"scalePercent\":100,\"logicalOriginX\":0,\"logicalOriginY\":0,"
            "\"hasLogicalOrigin\":false}]')"));
        query.bindValue(QStringLiteral(":workspace_id"), created->id);
        QVERIFY2(query.exec(), qPrintable(query.lastError().text()));
        database.close();
    }
    QSqlDatabase::removeDatabase(connectionName2);

    stored = repository.profiles(created->id, &error);
    QVERIFY(stored.isEmpty());
    QVERIFY2(error.contains(QStringLiteral("inválidos")), qPrintable(error));
}

void WorkspaceRepositoryTest::saveCapturedLayoutAndProfileRejectsWorkspaceMismatch() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const auto first = repository.create(QStringLiteral("Primeiro"), QString(), &error);
    const auto second = repository.create(QStringLiteral("Segundo"), QString(), &error);
    QVERIFY2(first.has_value() && second.has_value(), qPrintable(error));

    WindowLayout layout;
    layout.id = QStringLiteral("layout-1");
    layout.name = QStringLiteral("Layout");

    LayoutProfile profile;
    profile.id = QStringLiteral("profile-1");
    profile.workspaceId = second->id;
    profile.name = QStringLiteral("Perfil");
    profile.displays.append(DisplaySnapshot{});

    QVERIFY(!repository.saveCapturedLayoutAndProfile(first->id, layout, profile, &error));
    QVERIFY2(error.contains(QStringLiteral("não pertence")), qPrintable(error));

    error.clear();
    const auto storedLayout = repository.windowLayout(first->id, &error);
    QVERIFY2(!storedLayout.has_value(), qPrintable(error));
    const QList<LayoutProfile> storedProfiles = repository.profiles(first->id, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(storedProfiles.isEmpty());
}

QTEST_GUILESS_MAIN(WorkspaceRepositoryTest)

#include "tst_workspace_repository.moc"
