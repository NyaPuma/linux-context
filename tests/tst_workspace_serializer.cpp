#include "application/workspace_serializer.h"
#include "domain/layout_profile.h"
#include "domain/user_match_rule.h"
#include "domain/window_identity.h"
#include "infrastructure/database.h"
#include "infrastructure/workspace_repository.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QtTest>

namespace {

Workspace sampleWorkspace() {
    Workspace workspace;
    workspace.id = QStringLiteral("11111111-1111-1111-1111-111111111111");
    workspace.name = QStringLiteral("Desenvolvimento");
    workspace.description = QStringLiteral("Código e documentação");
    workspace.createdAt =
        QDateTime::fromString(QStringLiteral("2026-01-02T03:04:05.000Z"), Qt::ISODateWithMs);
    workspace.updatedAt =
        QDateTime::fromString(QStringLiteral("2026-01-03T04:05:06.000Z"), Qt::ISODateWithMs);
    workspace.iconName = QStringLiteral("applications-development");
    workspace.accentColor = QStringLiteral("#2980b9");
    workspace.tags = {QStringLiteral("código"), QStringLiteral("foco")};
    workspace.favorite = true;
    workspace.archived = false;
    workspace.sortOrder = 4;
    return workspace;
}

QList<LaunchEntry> sampleEntries() {
    LaunchEntry editor;
    editor.id = QStringLiteral("entry-1");
    editor.desktopId = QStringLiteral("org.kde.kate.desktop");
    editor.path = QStringLiteral("/home/user/projeto");
    editor.arguments = {QStringLiteral("--new"), QStringLiteral("--line"), QStringLiteral("10")};
    editor.workingDirectory = QStringLiteral("/home/user/projeto");
    editor.type = QStringLiteral("desktop");
    editor.sortOrder = 2;

    LaunchEntry browser;
    browser.id = QStringLiteral("entry-2");
    browser.desktopId = QStringLiteral("org.kde.konqueror.desktop");
    browser.arguments = {QStringLiteral("https://example.test")};
    browser.sortOrder = 5;
    return {editor, browser};
}

std::optional<WindowLayout> sampleLayout() {
    WindowRule rule;
    rule.windowId = QStringLiteral("janela-1");
    rule.x = 10;
    rule.y = 20;
    rule.width = 800;
    rule.height = 600;
    rule.selector.desktopFileName = QStringLiteral("org.kde.kate");
    rule.selector.resourceClass = QStringLiteral("kate");
    rule.selector.resourceName = QStringLiteral("kate");
    rule.selector.windowRole = QStringLiteral("mainWindow");
    rule.selector.normalizedTitle = normalizeTitle(QStringLiteral("Untitled — Kate"));
    rule.selector.titleKey = titleKeyFor(rule.selector.normalizedTitle);
    rule.selector.outputName = QStringLiteral("eDP-1");
    rule.selector.outputSerial = QStringLiteral("serial-1");
    rule.selector.legacyWindowId = rule.windowId;
    rule.selector.userRuleId = QStringLiteral("regra-1");
    rule.selector.normalWindow = true;
    rule.selector.transient = false;
    rule.selector.ordinal = 2;

    WindowLayout layout;
    layout.id = QStringLiteral("layout-1");
    layout.name = QStringLiteral("Principal");
    layout.windows = {rule};
    return layout;
}

QList<Automation> sampleAutomations() {
    AutomationAction action;
    action.id = QStringLiteral("action-1");
    action.type = QStringLiteral("openUrl");
    action.target = QStringLiteral("https://example.test");
    action.delayMs = 250;

    Automation automation;
    automation.id = QStringLiteral("automation-1");
    automation.name = QStringLiteral("Arranque");
    automation.trigger = QStringLiteral("manual");
    automation.enabled = true;
    automation.actions = {action};
    return {automation};
}

QList<LayoutProfile> sampleProfiles() {
    WindowRule rule;
    rule.windowId = QStringLiteral("janela-1");
    rule.x = 10;
    rule.y = 20;
    rule.width = 800;
    rule.height = 600;
    rule.selector.desktopFileName = QStringLiteral("org.kde.kate");
    rule.selector.outputName = QStringLiteral("eDP-1");

    LayoutProfile profile;
    profile.id = QStringLiteral("perfil-1");
    profile.workspaceId = sampleWorkspace().id;
    profile.name = QStringLiteral("Portátil");
    profile.outputKey = QStringLiteral("eDP-1");
    profile.outputSerial = QStringLiteral("serial-1");
    profile.width = 1920;
    profile.height = 1080;
    profile.scalePercent = 125;
    profile.isDefault = true;
    profile.rules = {rule};
    return {profile};
}

QList<UserMatchRule> sampleUserRules() {
    UserMatchRule rule;
    rule.id = QStringLiteral("regra-1");
    rule.workspaceId = sampleWorkspace().id;
    rule.desktopFileName = QStringLiteral("org.kde.kate");
    rule.resourceClass = QStringLiteral("kate");
    rule.windowRole = QStringLiteral("mainWindow");
    rule.normalizedTitle = QStringLiteral("untitled kate");
    rule.outputName = QStringLiteral("eDP-1");
    rule.enabled = true;
    return {rule};
}

QByteArray sampleExport() {
    return QJsonDocument(WorkspaceSerializer::exportWorkspace(sampleWorkspace(), sampleEntries(),
                                                              sampleLayout(), sampleAutomations(),
                                                              {}, {}))
        .toJson(QJsonDocument::Compact);
}

QByteArray sampleSchema3Export() {
    return QJsonDocument(WorkspaceSerializer::exportWorkspace(sampleWorkspace(), sampleEntries(),
                                                              sampleLayout(), sampleAutomations(),
                                                              sampleProfiles(), sampleUserRules()))
        .toJson(QJsonDocument::Compact);
}

// Esquemas antigos não têm perfis nem regras; a importação preenche os valores por omissão.
QJsonObject asLegacyRoot(const QJsonObject& root, int version) {
    QJsonObject result = root;
    result.insert(QStringLiteral("schemaVersion"), version);
    QJsonObject workspace = result.value(QStringLiteral("workspace")).toObject();
    workspace.remove(QStringLiteral("profiles"));
    workspace.remove(QStringLiteral("matchRules"));
    result.insert(QStringLiteral("workspace"), workspace);
    return result;
}

QJsonObject rootObject(const QByteArray& data) {
    return QJsonDocument::fromJson(data).object();
}

QJsonObject withWorkspaceArrayField(const QJsonObject& root, const QString& arrayKey,
                                    const QString& field, const QJsonValue& value) {
    QJsonObject result = root;
    QJsonObject workspace = result.value(QStringLiteral("workspace")).toObject();
    QJsonArray items = workspace.value(arrayKey).toArray();
    QJsonObject item = items.isEmpty() ? QJsonObject() : items.at(0).toObject();
    if (value.isNull()) {
        item.remove(field);
    } else {
        item.insert(field, value);
    }
    if (items.isEmpty()) {
        items.append(item);
    } else {
        items.replace(0, item);
    }
    workspace.insert(arrayKey, items);
    result.insert(QStringLiteral("workspace"), workspace);
    return result;
}

QJsonObject withEntryField(const QJsonObject& root, const QString& field, const QJsonValue& value) {
    QJsonObject result = root;
    QJsonObject workspace = result.value(QStringLiteral("workspace")).toObject();
    QJsonArray entries = workspace.value(QStringLiteral("launchEntries")).toArray();
    QJsonObject entry = entries.isEmpty() ? QJsonObject() : entries.at(0).toObject();
    entry.insert(field, value);
    if (entries.isEmpty()) {
        entries.append(entry);
    } else {
        entries.replace(0, entry);
    }
    workspace.insert(QStringLiteral("launchEntries"), entries);
    result.insert(QStringLiteral("workspace"), workspace);
    return result;
}

QJsonObject withAutomationField(const QJsonObject& root, const QString& field,
                                const QJsonValue& value) {
    QJsonObject result = root;
    QJsonObject workspace = result.value(QStringLiteral("workspace")).toObject();
    QJsonArray automations = workspace.value(QStringLiteral("automations")).toArray();
    QJsonObject automation = automations.isEmpty() ? QJsonObject() : automations.at(0).toObject();
    QJsonArray actions = automation.value(QStringLiteral("actions")).toArray();
    QJsonObject action = actions.isEmpty() ? QJsonObject() : actions.at(0).toObject();
    if (value.isNull()) {
        action.remove(field);
    } else {
        action.insert(field, value);
    }
    if (actions.isEmpty()) {
        actions.append(action);
    } else {
        actions.replace(0, action);
    }
    automation.insert(QStringLiteral("actions"), actions);
    if (automations.isEmpty()) {
        automations.append(automation);
    } else {
        automations.replace(0, automation);
    }
    workspace.insert(QStringLiteral("automations"), automations);
    result.insert(QStringLiteral("workspace"), workspace);
    return result;
}

QJsonObject withWorkspaceField(const QJsonObject& root, const QString& field,
                               const QJsonValue& value) {
    QJsonObject result = root;
    QJsonObject workspace = result.value(QStringLiteral("workspace")).toObject();
    workspace.insert(field, value);
    result.insert(QStringLiteral("workspace"), workspace);
    return result;
}

QJsonObject withWindowField(const QJsonObject& root, const QString& field,
                            const QJsonValue& value) {
    QJsonObject result = root;
    QJsonObject workspace = result.value(QStringLiteral("workspace")).toObject();
    QJsonObject layout = workspace.value(QStringLiteral("windowLayout")).toObject();
    QJsonArray windows = layout.value(QStringLiteral("windows")).toArray();
    QJsonObject window = windows.isEmpty() ? QJsonObject() : windows.at(0).toObject();
    if (value.isNull()) {
        window.remove(field);
    } else {
        window.insert(field, value);
    }
    if (windows.isEmpty()) {
        windows.append(window);
    } else {
        windows.replace(0, window);
    }
    layout.insert(QStringLiteral("windows"), windows);
    workspace.insert(QStringLiteral("windowLayout"), layout);
    result.insert(QStringLiteral("workspace"), workspace);
    return result;
}

QJsonObject withSelectorField(const QJsonObject& root, const QString& field,
                              const QJsonValue& value) {
    QJsonObject window = root.value(QStringLiteral("workspace"))
                             .toObject()
                             .value(QStringLiteral("windowLayout"))
                             .toObject()
                             .value(QStringLiteral("windows"))
                             .toArray()
                             .at(0)
                             .toObject();
    QJsonObject selector = window.value(QStringLiteral("selector")).toObject();
    if (value.isNull()) {
        selector.remove(field);
    } else {
        selector.insert(field, value);
    }
    return withWindowField(root, QStringLiteral("selector"), selector);
}

int tableRowCount(const Database& database, const QString& statement) {
    QSqlQuery query(statement, database.database());
    return query.next() ? query.value(0).toInt() : -1;
}

} // namespace

class WorkspaceSerializerTest final : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void roundTripExportValidateImport();
    void windowRulePlacementRoundTrips();
    void rejectsUnsupportedVersion();
    void rejectsOversizedInput();
    void rejectsUnknownRootKey();
    void rejectsTraversalPaths();
    void rejectsShellMetacharacters();
    void rejectsMalformedAndWrongTypes();
    void leavesDatabaseUnchangedOnFailure();
    void automationActionsRoundTripWithTargetAndDelay();
    void acceptsLegacyAutomationActions();
    void rejectsInvalidAutomationActionsAndAppearance();
    void exportsSchema3WithSelectorsAndRoundTrips();
    void importsSchema1LegacyLayoutMigratingSelector();
    void rejectsFutureSchemaVersionWithActionableMessage();
    void rejectsUnknownSelectorKeysAndWrongTypes();
    void exportsSchema3WithProfilesAndRulesRoundTrip();
    void importsOlderSchemasMigratingMissingProfilesAndRules();
    void rejectsInvalidProfilesAndUserRules();
};

void WorkspaceSerializerTest::roundTripExportValidateImport() {
    const QByteArray data = sampleExport();
    QString error;
    QVERIFY2(WorkspaceSerializer::validate(data, &error), qPrintable(error));

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    Database database(directory.filePath(QStringLiteral("test.sqlite3")));
    WorkspaceRepository repository(&database);
    QVERIFY2(repository.initialize(&error), qPrintable(error));

    const auto imported = WorkspaceSerializer::importWorkspace(data, &repository, &error);
    QVERIFY2(imported.has_value(), qPrintable(error));

    const Workspace expected = sampleWorkspace();
    QCOMPARE(imported->id, expected.id);
    QCOMPARE(imported->name, expected.name);
    QCOMPARE(imported->description, expected.description);
    QCOMPARE(imported->iconName, expected.iconName);
    QCOMPARE(imported->accentColor, expected.accentColor);
    QCOMPARE(imported->tags, expected.tags);
    QCOMPARE(imported->favorite, expected.favorite);
    QCOMPARE(imported->archived, expected.archived);
    QCOMPARE(imported->sortOrder, expected.sortOrder);
    QCOMPARE(imported->createdAt.toString(Qt::ISODateWithMs),
             expected.createdAt.toString(Qt::ISODateWithMs));
    QCOMPARE(imported->updatedAt.toString(Qt::ISODateWithMs),
             expected.updatedAt.toString(Qt::ISODateWithMs));

    const QList<Workspace> stored = repository.listAll(true, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(stored.size(), 1);
    QCOMPARE(stored.constFirst().id, expected.id);

    QCOMPARE(tableRowCount(database, QStringLiteral("SELECT COUNT(*) FROM launch_entries")), 2);
    QCOMPARE(tableRowCount(database, QStringLiteral("SELECT COUNT(*) FROM window_layouts")), 1);
    QCOMPARE(tableRowCount(database, QStringLiteral("SELECT COUNT(*) FROM automations")), 1);
}

void WorkspaceSerializerTest::windowRulePlacementRoundTrips() {
    WindowRule rule;
    rule.windowId = QStringLiteral("janela-2");
    rule.x = 30;
    rule.y = 40;
    rule.width = 640;
    rule.height = 480;
    rule.desktop = 1;
    rule.screen = 2;

    WindowLayout layout;
    layout.id = QStringLiteral("layout-placement");
    layout.name = QStringLiteral("Secundário");
    layout.windows = {rule};
    const QByteArray data =
        QJsonDocument(WorkspaceSerializer::exportWorkspace(sampleWorkspace(), sampleEntries(),
                                                           layout, sampleAutomations(), {}, {}))
            .toJson(QJsonDocument::Compact);

    QString error;
    QVERIFY2(WorkspaceSerializer::validate(data, &error), qPrintable(error));

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    Database database(directory.filePath(QStringLiteral("test.sqlite3")));
    WorkspaceRepository repository(&database);
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    QVERIFY2(WorkspaceSerializer::importWorkspace(data, &repository, &error).has_value(),
             qPrintable(error));

    const auto stored = repository.windowLayout(sampleWorkspace().id, &error);
    QVERIFY2(stored.has_value(), qPrintable(error));
    QCOMPARE(stored->windows.size(), 1);
    QCOMPARE(stored->windows.first().desktop, 1);
    QCOMPARE(stored->windows.first().screen, 2);
    QCOMPARE(stored->windows.first().width, 640);

    // Exports created before desktop/screen existed stay importable.
    QJsonObject root = QJsonDocument::fromJson(data).object();
    QJsonObject workspace = root.value(QStringLiteral("workspace")).toObject();
    QJsonObject storedLayout = workspace.value(QStringLiteral("windowLayout")).toObject();
    QJsonArray windows = storedLayout.value(QStringLiteral("windows")).toArray();
    QJsonObject window = windows.at(0).toObject();
    window.remove(QStringLiteral("desktop"));
    window.remove(QStringLiteral("screen"));
    windows.replace(0, window);
    storedLayout.insert(QStringLiteral("windows"), windows);
    workspace.insert(QStringLiteral("windowLayout"), storedLayout);
    root.insert(QStringLiteral("workspace"), workspace);
    const QByteArray legacy = QJsonDocument(root).toJson(QJsonDocument::Compact);
    QVERIFY2(WorkspaceSerializer::validate(legacy, &error), qPrintable(error));

    window.insert(QStringLiteral("desktop"), -2);
    windows.replace(0, window);
    storedLayout.insert(QStringLiteral("windows"), windows);
    workspace.insert(QStringLiteral("windowLayout"), storedLayout);
    root.insert(QStringLiteral("workspace"), workspace);
    QVERIFY(!WorkspaceSerializer::validate(QJsonDocument(root).toJson(), &error));
}

void WorkspaceSerializerTest::rejectsUnsupportedVersion() {
    for (const double version : {0.0, 1.5, 1.9, -1.0}) {
        QJsonObject object = rootObject(sampleExport());
        object.insert(QStringLiteral("schemaVersion"), version);
        const QByteArray data = QJsonDocument(object).toJson(QJsonDocument::Compact);

        QString error;
        QVERIFY(!WorkspaceSerializer::validate(data, &error));
        QVERIFY(!error.isEmpty());
        QVERIFY(!WorkspaceSerializer::importWorkspace(data, nullptr, &error).has_value());
        QVERIFY(!error.isEmpty());
    }
}

void WorkspaceSerializerTest::rejectsOversizedInput() {
    const QByteArray data(1024 * 1024 + 1, 'a');
    QString error;
    QVERIFY(!WorkspaceSerializer::validate(data, &error));
    QVERIFY(!error.isEmpty());
}

void WorkspaceSerializerTest::rejectsUnknownRootKey() {
    QJsonObject object = rootObject(sampleExport());
    object.insert(QStringLiteral("unexpected"), true);
    QString error;
    QVERIFY(!WorkspaceSerializer::validate(QJsonDocument(object).toJson(), &error));
    QVERIFY(!error.isEmpty());
}

void WorkspaceSerializerTest::rejectsTraversalPaths() {
    {
        const QJsonObject object = withEntryField(
            rootObject(sampleExport()), QStringLiteral("path"), QStringLiteral("../../etc/passwd"));
        QString error;
        QVERIFY(!WorkspaceSerializer::validate(QJsonDocument(object).toJson(), &error));
        QVERIFY(!error.isEmpty());
    }
    {
        const QJsonObject object =
            withEntryField(rootObject(sampleExport()), QStringLiteral("workingDirectory"),
                           QStringLiteral("foo/../bar"));
        QString error;
        QVERIFY(!WorkspaceSerializer::validate(QJsonDocument(object).toJson(), &error));
    }
}

void WorkspaceSerializerTest::rejectsShellMetacharacters() {
    const QStringList dangerous{QStringLiteral("foo; rm -rf /"), QStringLiteral("foo | bar"),
                                QStringLiteral("foo `whoami`"), QStringLiteral("foo $(id)")};
    for (const QString& argument : dangerous) {
        const QJsonObject object = withEntryField(
            rootObject(sampleExport()), QStringLiteral("arguments"), QJsonArray{argument});
        QString error;
        QVERIFY(!WorkspaceSerializer::validate(QJsonDocument(object).toJson(), &error));
        QVERIFY(!error.isEmpty());
    }
}

void WorkspaceSerializerTest::rejectsMalformedAndWrongTypes() {
    QString error;
    QVERIFY(!WorkspaceSerializer::validate(QByteArrayLiteral("not json"), &error));
    QVERIFY(!WorkspaceSerializer::validate(QByteArrayLiteral("[]"), &error));

    QJsonObject object = rootObject(sampleExport());
    object.remove(QStringLiteral("workspace"));
    QVERIFY(!WorkspaceSerializer::validate(QJsonDocument(object).toJson(), &error));

    object = rootObject(sampleExport());
    object.insert(QStringLiteral("format"), QStringLiteral("evil.format"));
    QVERIFY(!WorkspaceSerializer::validate(QJsonDocument(object).toJson(), &error));

    object = rootObject(sampleExport());
    QJsonObject workspace = object.value(QStringLiteral("workspace")).toObject();
    workspace.insert(QStringLiteral("name"), 123);
    object.insert(QStringLiteral("workspace"), workspace);
    QVERIFY(!WorkspaceSerializer::validate(QJsonDocument(object).toJson(), &error));

    object = rootObject(sampleExport());
    workspace = object.value(QStringLiteral("workspace")).toObject();
    workspace.insert(QStringLiteral("favorite"), QStringLiteral("true"));
    object.insert(QStringLiteral("workspace"), workspace);
    QVERIFY(!WorkspaceSerializer::validate(QJsonDocument(object).toJson(), &error));

    object = rootObject(sampleExport());
    workspace = object.value(QStringLiteral("workspace")).toObject();
    workspace.insert(QStringLiteral("tags"), QJsonArray{42});
    object.insert(QStringLiteral("workspace"), workspace);
    QVERIFY(!WorkspaceSerializer::validate(QJsonDocument(object).toJson(), &error));

    object = rootObject(sampleExport());
    workspace = object.value(QStringLiteral("workspace")).toObject();
    workspace.insert(QStringLiteral("unknownField"), true);
    object.insert(QStringLiteral("workspace"), workspace);
    QVERIFY(!WorkspaceSerializer::validate(QJsonDocument(object).toJson(), &error));

    QVERIFY(!error.isEmpty());
}

void WorkspaceSerializerTest::leavesDatabaseUnchangedOnFailure() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    Database database(directory.filePath(QStringLiteral("test.sqlite3")));
    WorkspaceRepository repository(&database);
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));

    const auto existing = repository.create(QStringLiteral("Existente"), QString(), &error);
    QVERIFY2(existing.has_value(), qPrintable(error));

    const QJsonObject object =
        withEntryField(rootObject(sampleExport()), QStringLiteral("arguments"),
                       QJsonArray{QStringLiteral("foo; rm -rf /")});
    const QByteArray invalid = QJsonDocument(object).toJson(QJsonDocument::Compact);

    QVERIFY(!WorkspaceSerializer::importWorkspace(invalid, &repository, &error).has_value());
    QVERIFY(!error.isEmpty());

    QString listError;
    const QList<Workspace> stored = repository.listAll(true, &listError);
    QVERIFY2(listError.isEmpty(), qPrintable(listError));
    QCOMPARE(stored.size(), 1);
    QCOMPARE(stored.constFirst().id, existing->id);
    QCOMPARE(stored.constFirst().name, QStringLiteral("Existente"));
    QCOMPARE(tableRowCount(database, QStringLiteral("SELECT COUNT(*) FROM launch_entries")), 0);
    QCOMPARE(tableRowCount(database, QStringLiteral("SELECT COUNT(*) FROM window_layouts")), 0);
    QCOMPARE(tableRowCount(database, QStringLiteral("SELECT COUNT(*) FROM automations")), 0);
}

void WorkspaceSerializerTest::automationActionsRoundTripWithTargetAndDelay() {
    const QByteArray data = sampleExport();
    QString error;
    QVERIFY2(WorkspaceSerializer::validate(data, &error), qPrintable(error));

    const QJsonObject action = rootObject(data)
                                   .value(QStringLiteral("workspace"))
                                   .toObject()
                                   .value(QStringLiteral("automations"))
                                   .toArray()
                                   .at(0)
                                   .toObject()
                                   .value(QStringLiteral("actions"))
                                   .toArray()
                                   .at(0)
                                   .toObject();
    QCOMPARE(action.value(QStringLiteral("target")).toString(),
             QStringLiteral("https://example.test"));
    QCOMPARE(action.value(QStringLiteral("delayMs")).toInt(), 250);

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    Database database(directory.filePath(QStringLiteral("test.sqlite3")));
    WorkspaceRepository repository(&database);
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    QVERIFY2(WorkspaceSerializer::importWorkspace(data, &repository, &error).has_value(),
             qPrintable(error));
    const QList<Automation> automations = repository.automations(sampleWorkspace().id, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(automations.size(), 1);
    QCOMPARE(automations.first().actions.first().type, QStringLiteral("openUrl"));
    QCOMPARE(automations.first().actions.first().target, QStringLiteral("https://example.test"));
    QCOMPARE(automations.first().actions.first().delayMs, 250);
}

void WorkspaceSerializerTest::acceptsLegacyAutomationActions() {
    QJsonObject object = rootObject(sampleExport());
    object = withAutomationField(object, QStringLiteral("target"), QJsonValue(QJsonValue::Null));
    object = withAutomationField(object, QStringLiteral("delayMs"), QJsonValue(QJsonValue::Null));
    const QByteArray data = QJsonDocument(object).toJson(QJsonDocument::Compact);
    QString error;
    QVERIFY2(WorkspaceSerializer::validate(data, &error), qPrintable(error));

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    Database database(directory.filePath(QStringLiteral("test.sqlite3")));
    WorkspaceRepository repository(&database);
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    QVERIFY2(WorkspaceSerializer::importWorkspace(data, &repository, &error).has_value(),
             qPrintable(error));
    const Automation action = repository.automations(sampleWorkspace().id, &error).constFirst();
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(action.actions.first().target, QString());
    QCOMPARE(action.actions.first().delayMs, 0);
}

void WorkspaceSerializerTest::rejectsInvalidAutomationActionsAndAppearance() {
    QString error;
    QVERIFY(!WorkspaceSerializer::validate(
        QJsonDocument(
            withAutomationField(rootObject(sampleExport()), QStringLiteral("delayMs"), 300001))
            .toJson(),
        &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(!WorkspaceSerializer::validate(
        QJsonDocument(withAutomationField(rootObject(sampleExport()), QStringLiteral("type"),
                                          QStringLiteral("rm")))
            .toJson(),
        &error));
    QVERIFY(!WorkspaceSerializer::validate(
        QJsonDocument(withAutomationField(rootObject(sampleExport()), QStringLiteral("target"),
                                          QStringLiteral("https://a;rm -rf /")))
            .toJson(),
        &error));
    QVERIFY(!WorkspaceSerializer::validate(
        QJsonDocument(withWorkspaceField(rootObject(sampleExport()), QStringLiteral("iconName"),
                                         QStringLiteral("../fora")))
            .toJson(),
        &error));
    QVERIFY(!WorkspaceSerializer::validate(
        QJsonDocument(withWorkspaceField(rootObject(sampleExport()), QStringLiteral("accentColor"),
                                         QStringLiteral("vermelho")))
            .toJson(),
        &error));
}

void WorkspaceSerializerTest::exportsSchema3WithSelectorsAndRoundTrips() {
    const QByteArray data = sampleExport();
    const QJsonObject root = rootObject(data);
    QCOMPARE(root.value(QStringLiteral("schemaVersion")).toInt(), 3);

    const QJsonObject exportedSelector = root.value(QStringLiteral("workspace"))
                                             .toObject()
                                             .value(QStringLiteral("windowLayout"))
                                             .toObject()
                                             .value(QStringLiteral("windows"))
                                             .toArray()
                                             .at(0)
                                             .toObject()
                                             .value(QStringLiteral("selector"))
                                             .toObject();
    const WindowSelector expected = sampleLayout()->windows.first().selector;
    QCOMPARE(exportedSelector.value(QStringLiteral("desktopFileName")).toString(),
             expected.desktopFileName);
    QCOMPARE(exportedSelector.value(QStringLiteral("resourceClass")).toString(),
             expected.resourceClass);
    QCOMPARE(exportedSelector.value(QStringLiteral("resourceName")).toString(),
             expected.resourceName);
    QCOMPARE(exportedSelector.value(QStringLiteral("windowRole")).toString(), expected.windowRole);
    QCOMPARE(exportedSelector.value(QStringLiteral("normalizedTitle")).toString(),
             expected.normalizedTitle);
    QCOMPARE(exportedSelector.value(QStringLiteral("titleKey")).toString(), expected.titleKey);
    QCOMPARE(exportedSelector.value(QStringLiteral("outputName")).toString(), expected.outputName);
    QCOMPARE(exportedSelector.value(QStringLiteral("outputSerial")).toString(),
             expected.outputSerial);
    QCOMPARE(exportedSelector.value(QStringLiteral("legacyWindowId")).toString(),
             expected.legacyWindowId);
    QCOMPARE(exportedSelector.value(QStringLiteral("userRuleId")).toString(), expected.userRuleId);
    QCOMPARE(exportedSelector.value(QStringLiteral("normalWindow")).toBool(),
             expected.normalWindow);
    QCOMPARE(exportedSelector.value(QStringLiteral("transient")).toBool(), expected.transient);
    QCOMPARE(exportedSelector.value(QStringLiteral("ordinal")).toInt(), expected.ordinal);

    QString error;
    QVERIFY2(WorkspaceSerializer::validate(data, &error), qPrintable(error));
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    Database database(directory.filePath(QStringLiteral("test.sqlite3")));
    WorkspaceRepository repository(&database);
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    QVERIFY2(WorkspaceSerializer::importWorkspace(data, &repository, &error).has_value(),
             qPrintable(error));

    const auto stored = repository.windowLayout(sampleWorkspace().id, &error);
    QVERIFY2(stored.has_value(), qPrintable(error));
    QCOMPARE(stored->windows.size(), 1);
    QCOMPARE(stored->windows.first().windowId, expected.legacyWindowId);
    const WindowSelector actual = stored->windows.first().selector;
    QCOMPARE(actual.desktopFileName, expected.desktopFileName);
    QCOMPARE(actual.resourceClass, expected.resourceClass);
    QCOMPARE(actual.resourceName, expected.resourceName);
    QCOMPARE(actual.windowRole, expected.windowRole);
    QCOMPARE(actual.normalizedTitle, expected.normalizedTitle);
    QCOMPARE(actual.titleKey, expected.titleKey);
    QCOMPARE(actual.outputName, expected.outputName);
    QCOMPARE(actual.outputSerial, expected.outputSerial);
    QCOMPARE(actual.legacyWindowId, expected.legacyWindowId);
    QCOMPARE(actual.userRuleId, expected.userRuleId);
    QCOMPARE(actual.normalWindow, expected.normalWindow);
    QCOMPARE(actual.transient, expected.transient);
    QCOMPARE(actual.ordinal, expected.ordinal);
    QCOMPARE(tableRowCount(
                 database,
                 QStringLiteral("SELECT identity_version FROM window_layouts WHERE workspace_id = "
                                "'%1'")
                     .arg(sampleWorkspace().id)),
             1);

    const QByteArray reexported =
        QJsonDocument(WorkspaceSerializer::exportWorkspace(sampleWorkspace(), sampleEntries(),
                                                           stored, sampleAutomations(), {}, {}))
            .toJson(QJsonDocument::Compact);
    QVERIFY2(WorkspaceSerializer::validate(reexported, &error), qPrintable(error));
    QCOMPARE(rootObject(reexported), root);
}

void WorkspaceSerializerTest::importsSchema1LegacyLayoutMigratingSelector() {
    QJsonObject root = asLegacyRoot(rootObject(sampleExport()), 1);
    root = withWindowField(root, QStringLiteral("selector"), QJsonValue(QJsonValue::Null));
    const QByteArray legacy = QJsonDocument(root).toJson(QJsonDocument::Compact);

    QString error;
    QVERIFY2(WorkspaceSerializer::validate(legacy, &error), qPrintable(error));
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    Database database(directory.filePath(QStringLiteral("test.sqlite3")));
    WorkspaceRepository repository(&database);
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    QVERIFY2(WorkspaceSerializer::importWorkspace(legacy, &repository, &error).has_value(),
             qPrintable(error));

    const auto stored = repository.windowLayout(sampleWorkspace().id, &error);
    QVERIFY2(stored.has_value(), qPrintable(error));
    QCOMPARE(stored->windows.size(), 1);
    const WindowRule& rule = stored->windows.first();
    QCOMPARE(rule.windowId, QStringLiteral("janela-1"));
    QCOMPARE(rule.x, 10);
    QCOMPARE(rule.y, 20);
    QCOMPARE(rule.width, 800);
    QCOMPARE(rule.height, 600);
    QCOMPARE(rule.selector.legacyWindowId, rule.windowId);
    QVERIFY(rule.selector.desktopFileName.isEmpty());
    QVERIFY(rule.selector.normalizedTitle.isEmpty());
    QCOMPARE(rule.selector.ordinal, -1);
    QVERIFY(rule.selector.normalWindow);
    QVERIFY(!rule.selector.transient);

    QSqlQuery query(database.database());
    QVERIFY(query.exec(QStringLiteral("SELECT windows FROM window_layouts WHERE workspace_id = '") +
                       sampleWorkspace().id + QStringLiteral("'")));
    QVERIFY(query.next());
    const QJsonArray windows = QJsonDocument::fromJson(query.value(0).toString().toUtf8()).array();
    QCOMPARE(windows.size(), 1);
    QCOMPARE(windows.at(0)
                 .toObject()
                 .value(QStringLiteral("selector"))
                 .toObject()
                 .value(QStringLiteral("legacyWindowId"))
                 .toString(),
             rule.windowId);
}

void WorkspaceSerializerTest::rejectsFutureSchemaVersionWithActionableMessage() {
    QJsonObject root = rootObject(sampleSchema3Export());
    root.insert(QStringLiteral("schemaVersion"), 4);
    const QByteArray data = QJsonDocument(root).toJson(QJsonDocument::Compact);

    QString error;
    QVERIFY(!WorkspaceSerializer::validate(data, &error));
    QVERIFY2(error.contains(QStringLiteral("4")), qPrintable(error));
    QVERIFY2(error.contains(QStringLiteral("1, 2 e 3")), qPrintable(error));
    QVERIFY(!WorkspaceSerializer::importWorkspace(data, nullptr, &error).has_value());
    QVERIFY2(!error.isEmpty(), "a importação tem de explicar a rejeição");
}

void WorkspaceSerializerTest::rejectsUnknownSelectorKeysAndWrongTypes() {
    {
        const QJsonObject object = withSelectorField(
            rootObject(sampleExport()), QStringLiteral("unexpected"), QStringLiteral("x"));
        QString error;
        QVERIFY(!WorkspaceSerializer::validate(QJsonDocument(object).toJson(), &error));
        QVERIFY2(error.contains(QStringLiteral("chave desconhecida")), qPrintable(error));
    }
    {
        const QJsonObject object = withSelectorField(
            rootObject(sampleExport()), QStringLiteral("normalWindow"), QStringLiteral("yes"));
        QString error;
        QVERIFY(!WorkspaceSerializer::validate(QJsonDocument(object).toJson(), &error));
        QVERIFY2(!error.isEmpty(), "tipo inválido no selector tem de ser rejeitado");
    }
    {
        const QJsonObject object =
            withSelectorField(rootObject(sampleExport()), QStringLiteral("ordinal"), 1.5);
        QString error;
        QVERIFY(!WorkspaceSerializer::validate(QJsonDocument(object).toJson(), &error));
        QVERIFY2(!error.isEmpty(), "ordinal não inteiro tem de ser rejeitado");
    }
}

void WorkspaceSerializerTest::exportsSchema3WithProfilesAndRulesRoundTrip() {
    const QByteArray data = sampleSchema3Export();
    const QJsonObject root = rootObject(data);
    QCOMPARE(root.value(QStringLiteral("schemaVersion")).toInt(), 3);

    const QJsonObject workspace = root.value(QStringLiteral("workspace")).toObject();
    const QJsonArray profileValues = workspace.value(QStringLiteral("profiles")).toArray();
    QCOMPARE(profileValues.size(), 1);
    const QJsonObject exportedProfile = profileValues.at(0).toObject();
    const LayoutProfile expectedProfile = sampleProfiles().constFirst();
    QCOMPARE(exportedProfile.value(QStringLiteral("id")).toString(), expectedProfile.id);
    QCOMPARE(exportedProfile.value(QStringLiteral("workspaceId")).toString(),
             expectedProfile.workspaceId);
    QCOMPARE(exportedProfile.value(QStringLiteral("name")).toString(), expectedProfile.name);
    QCOMPARE(exportedProfile.value(QStringLiteral("outputKey")).toString(),
             expectedProfile.outputKey);
    QCOMPARE(exportedProfile.value(QStringLiteral("outputSerial")).toString(),
             expectedProfile.outputSerial);
    QCOMPARE(exportedProfile.value(QStringLiteral("width")).toInt(), expectedProfile.width);
    QCOMPARE(exportedProfile.value(QStringLiteral("height")).toInt(), expectedProfile.height);
    QCOMPARE(exportedProfile.value(QStringLiteral("scalePercent")).toInt(),
             expectedProfile.scalePercent);
    QCOMPARE(exportedProfile.value(QStringLiteral("isDefault")).toBool(),
             expectedProfile.isDefault);
    QCOMPARE(exportedProfile.value(QStringLiteral("rules")).toArray().size(), 1);

    const QJsonArray ruleValues = workspace.value(QStringLiteral("matchRules")).toArray();
    QCOMPARE(ruleValues.size(), 1);
    const QJsonObject exportedRule = ruleValues.at(0).toObject();
    const UserMatchRule expectedRule = sampleUserRules().constFirst();
    QCOMPARE(exportedRule.value(QStringLiteral("id")).toString(), expectedRule.id);
    QCOMPARE(exportedRule.value(QStringLiteral("workspaceId")).toString(),
             expectedRule.workspaceId);
    QCOMPARE(exportedRule.value(QStringLiteral("desktopFileName")).toString(),
             expectedRule.desktopFileName);
    QCOMPARE(exportedRule.value(QStringLiteral("resourceClass")).toString(),
             expectedRule.resourceClass);
    QCOMPARE(exportedRule.value(QStringLiteral("windowRole")).toString(), expectedRule.windowRole);
    QCOMPARE(exportedRule.value(QStringLiteral("normalizedTitle")).toString(),
             expectedRule.normalizedTitle);
    QCOMPARE(exportedRule.value(QStringLiteral("outputName")).toString(), expectedRule.outputName);
    QCOMPARE(exportedRule.value(QStringLiteral("enabled")).toBool(), expectedRule.enabled);

    QString error;
    QVERIFY2(WorkspaceSerializer::validate(data, &error), qPrintable(error));
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    Database database(directory.filePath(QStringLiteral("test.sqlite3")));
    WorkspaceRepository repository(&database);
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    QVERIFY2(WorkspaceSerializer::importWorkspace(data, &repository, &error).has_value(),
             qPrintable(error));

    const QList<LayoutProfile> profiles = repository.profiles(sampleWorkspace().id, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(profiles.size(), 1);
    QCOMPARE(profiles.first().id, expectedProfile.id);
    QCOMPARE(profiles.first().workspaceId, expectedProfile.workspaceId);
    QCOMPARE(profiles.first().name, expectedProfile.name);
    QCOMPARE(profiles.first().outputKey, expectedProfile.outputKey);
    QCOMPARE(profiles.first().outputSerial, expectedProfile.outputSerial);
    QCOMPARE(profiles.first().width, expectedProfile.width);
    QCOMPARE(profiles.first().height, expectedProfile.height);
    QCOMPARE(profiles.first().scalePercent, expectedProfile.scalePercent);
    QVERIFY(profiles.first().isDefault);
    QCOMPARE(profiles.first().rules.size(), 1);
    QCOMPARE(profiles.first().rules.first().windowId, expectedProfile.rules.first().windowId);
    QCOMPARE(profiles.first().rules.first().selector.outputName,
             expectedProfile.rules.first().selector.outputName);
    QCOMPARE(profiles.first().rules.first().width, expectedProfile.rules.first().width);

    const QList<UserMatchRule> rules = repository.userRules(sampleWorkspace().id, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(rules.size(), 1);
    QCOMPARE(rules.first().id, expectedRule.id);
    QCOMPARE(rules.first().workspaceId, expectedRule.workspaceId);
    QCOMPARE(rules.first().desktopFileName, expectedRule.desktopFileName);
    QCOMPARE(rules.first().resourceClass, expectedRule.resourceClass);
    QCOMPARE(rules.first().windowRole, expectedRule.windowRole);
    QCOMPARE(rules.first().normalizedTitle, expectedRule.normalizedTitle);
    QCOMPARE(rules.first().outputName, expectedRule.outputName);
    QVERIFY(rules.first().enabled);
    QCOMPARE(tableRowCount(database, QStringLiteral("SELECT COUNT(*) FROM layout_profiles")), 1);
    QCOMPARE(tableRowCount(database, QStringLiteral("SELECT COUNT(*) FROM match_rules")), 1);
}

void WorkspaceSerializerTest::importsOlderSchemasMigratingMissingProfilesAndRules() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    for (const int version : {1, 2}) {
        QJsonObject root = asLegacyRoot(rootObject(sampleExport()), version);
        if (version == 1) {
            root = withWindowField(root, QStringLiteral("selector"), QJsonValue(QJsonValue::Null));
        }
        const QByteArray data = QJsonDocument(root).toJson(QJsonDocument::Compact);

        QString error;
        QVERIFY2(WorkspaceSerializer::validate(data, &error), qPrintable(error));
        Database database(directory.filePath(QStringLiteral("legacy-%1.sqlite3").arg(version)));
        WorkspaceRepository repository(&database);
        QVERIFY2(repository.initialize(&error), qPrintable(error));
        QVERIFY2(WorkspaceSerializer::importWorkspace(data, &repository, &error).has_value(),
                 qPrintable(error));

        QVERIFY(repository.profiles(sampleWorkspace().id, &error).isEmpty());
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QVERIFY(repository.userRules(sampleWorkspace().id, &error).isEmpty());
        QVERIFY2(error.isEmpty(), qPrintable(error));
        const auto layout = repository.windowLayout(sampleWorkspace().id, &error);
        QVERIFY2(layout.has_value(), qPrintable(error));
        QCOMPARE(layout->windows.size(), 1);
        QCOMPARE(layout->windows.first().selector.legacyWindowId, QStringLiteral("janela-1"));
    }
}

void WorkspaceSerializerTest::rejectsInvalidProfilesAndUserRules() {
    const QJsonObject base = rootObject(sampleSchema3Export());
    QString error;
    QVERIFY2(
        WorkspaceSerializer::validate(QJsonDocument(base).toJson(QJsonDocument::Compact), &error),
        qPrintable(error));

    QList<QJsonObject> invalid;
    invalid.append(withWorkspaceArrayField(base, QStringLiteral("profiles"),
                                           QStringLiteral("unexpected"), true));
    invalid.append(withWorkspaceArrayField(base, QStringLiteral("profiles"),
                                           QStringLiteral("scalePercent"), QStringLiteral("125")));
    invalid.append(withWorkspaceArrayField(base, QStringLiteral("profiles"),
                                           QStringLiteral("scalePercent"), 1.5));
    invalid.append(withWorkspaceArrayField(base, QStringLiteral("profiles"),
                                           QStringLiteral("isDefault"), QStringLiteral("sim")));
    invalid.append(withWorkspaceArrayField(base, QStringLiteral("profiles"),
                                           QStringLiteral("width"), QStringLiteral("1920")));
    invalid.append(
        withWorkspaceArrayField(base, QStringLiteral("profiles"), QStringLiteral("rules"), true));
    invalid.append(withWorkspaceArrayField(base, QStringLiteral("profiles"),
                                           QStringLiteral("outputKey"), QJsonValue()));
    invalid.append(withWorkspaceField(base, QStringLiteral("profiles"), 42));
    invalid.append(withWorkspaceArrayField(base, QStringLiteral("matchRules"),
                                           QStringLiteral("unexpected"), true));
    invalid.append(withWorkspaceArrayField(base, QStringLiteral("matchRules"),
                                           QStringLiteral("enabled"), QStringLiteral("sim")));
    invalid.append(withWorkspaceArrayField(base, QStringLiteral("matchRules"),
                                           QStringLiteral("normalizedTitle"),
                                           QStringLiteral("foo; rm -rf /")));
    invalid.append(withWorkspaceArrayField(base, QStringLiteral("matchRules"),
                                           QStringLiteral("normalizedTitle"),
                                           QStringLiteral("linha\noutra")));
    invalid.append(withWorkspaceArrayField(base, QStringLiteral("matchRules"),
                                           QStringLiteral("resourceClass"),
                                           QStringLiteral("../fora")));
    invalid.append(withWorkspaceArrayField(base, QStringLiteral("matchRules"),
                                           QStringLiteral("outputName"), QString(300, u'a')));
    invalid.append(
        withWorkspaceField(base, QStringLiteral("matchRules"), QJsonValue(QJsonValue::Null)));

    QJsonObject legacyWithProfiles = base;
    legacyWithProfiles.insert(QStringLiteral("schemaVersion"), 2);
    invalid.append(legacyWithProfiles);

    for (const QJsonObject& object : invalid) {
        QString failure;
        QVERIFY(!WorkspaceSerializer::validate(QJsonDocument(object).toJson(QJsonDocument::Compact),
                                               &failure));
        QVERIFY2(!failure.isEmpty(), "each invalid field must report a reason");
    }

    const QJsonObject unknownKey = withWorkspaceArrayField(base, QStringLiteral("profiles"),
                                                           QStringLiteral("unexpected"), true);
    QVERIFY(!WorkspaceSerializer::validate(QJsonDocument(unknownKey).toJson(QJsonDocument::Compact),
                                           &error));
    QVERIFY2(error.contains(QStringLiteral("chave desconhecida")), qPrintable(error));
}

QTEST_GUILESS_MAIN(WorkspaceSerializerTest)

#include "tst_workspace_serializer.moc"
