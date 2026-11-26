#include "application/workspace_serializer.h"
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

QByteArray sampleExport() {
    return QJsonDocument(WorkspaceSerializer::exportWorkspace(sampleWorkspace(), sampleEntries(),
                                                              sampleLayout(), sampleAutomations()))
        .toJson(QJsonDocument::Compact);
}

QJsonObject rootObject(const QByteArray& data) {
    return QJsonDocument::fromJson(data).object();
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
                                                           layout, sampleAutomations()))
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
    for (const double version : {2.0, 1.5, 1.9}) {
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

QTEST_GUILESS_MAIN(WorkspaceSerializerTest)

#include "tst_workspace_serializer.moc"
