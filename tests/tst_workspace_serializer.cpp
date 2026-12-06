#include "application/workspace_serializer.h"
#include "domain/automation.h"
#include "domain/layout_profile.h"
#include "domain/user_match_rule.h"
#include "domain/window_identity.h"
#include "infrastructure/database.h"
#include "infrastructure/workspace_repository.h"

#include <QDateTime>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

namespace {

Workspace sampleWorkspace() {
    Workspace workspace;
    workspace.id = QStringLiteral("11111111-1111-1111-1111-111111111111");
    workspace.name = QStringLiteral("Desenvolvimento");
    workspace.description = QStringLiteral("Code and documentation");
    workspace.createdAt =
        QDateTime::fromString(QStringLiteral("2026-01-02T03:04:05.000Z"), Qt::ISODateWithMs);
    workspace.updatedAt =
        QDateTime::fromString(QStringLiteral("2026-01-03T04:05:06.000Z"), Qt::ISODateWithMs);
    workspace.iconName = QStringLiteral("applications-development");
    workspace.accentColor = QStringLiteral("#2980b9");
    workspace.tags = {QStringLiteral("code"), QStringLiteral("focus")};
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
    rule.windowId = QStringLiteral("window-1");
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
    rule.selector.userRuleId = QStringLiteral("rule-1");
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
    action.conditions = {QStringLiteral("cond-1")};
    action.requiredPermissions = {QStringLiteral("openUrl")};
    action.confirmBeforeRun = true;

    AutomationVariable variable;
    variable.id = QStringLiteral("var-1");
    variable.name = QStringLiteral("destination");
    variable.kind = AutomationVariableKind::Text;
    variable.value = QStringLiteral("https://example.test");

    AutomationCondition condition;
    condition.id = QStringLiteral("cond-1");
    condition.automationId = QStringLiteral("automation-1");
    condition.variableName = QStringLiteral("destination");
    condition.op = AutomationConditionOp::Equals;
    condition.value = QStringLiteral("https://example.test");

    Automation automation;
    automation.id = QStringLiteral("automation-1");
    automation.name = QStringLiteral("Arranque");
    automation.trigger = QStringLiteral("manual");
    automation.enabled = true;
    automation.actions = {action};
    automation.variables = {variable};
    automation.conditions = {condition};
    automation.grantedPermissions = {QStringLiteral("openUrl")};
    automation.permissionsVersion = 1;
    automation.triggerPath = QDir::homePath() + QStringLiteral("/input");
    automation.triggerIntervalMs = 60000;
    automation.consentGiven = true;
    automation.consentRevision = 3;
    automation.consentRevisionAtGrant = 3;
    return {automation};
}

QList<LayoutProfile> sampleProfiles() {
    WindowRule rule;
    rule.windowId = QStringLiteral("window-1");
    rule.x = 10;
    rule.y = 20;
    rule.width = 800;
    rule.height = 600;
    rule.selector.desktopFileName = QStringLiteral("org.kde.kate");
    rule.selector.outputName = QStringLiteral("eDP-1");

    DisplaySnapshot display;
    display.name = QStringLiteral("eDP-1");
    display.serialNumber = QStringLiteral("serial-1");
    display.width = 1920;
    display.height = 1080;
    display.scalePercent = 125;
    display.hasLogicalOrigin = false;

    LayoutProfile profile;
    profile.id = QStringLiteral("profile-1");
    profile.workspaceId = sampleWorkspace().id;
    profile.name = QStringLiteral("Laptop");
    profile.outputKey = QStringLiteral("eDP-1");
    profile.outputSerial = QStringLiteral("serial-1");
    profile.width = 1920;
    profile.height = 1080;
    profile.scalePercent = 125;
    profile.isDefault = true;
    profile.rules = {rule};
    profile.displays = {display};
    return {profile};
}

QList<UserMatchRule> sampleUserRules() {
    UserMatchRule rule;
    rule.id = QStringLiteral("rule-1");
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

// Old schemas have no profiles, rules or automation extensions.
QJsonObject asLegacyRoot(const QJsonObject& root, int version) {
    QJsonObject result = root;
    result.insert(QStringLiteral("schemaVersion"), version);
    QJsonObject workspace = result.value(QStringLiteral("workspace")).toObject();
    if (version < 3) {
        workspace.remove(QStringLiteral("profiles"));
        workspace.remove(QStringLiteral("matchRules"));
    }
    if (version < 4) {
        QJsonArray automations = workspace.value(QStringLiteral("automations")).toArray();
        for (qsizetype index = 0; index < automations.size(); ++index) {
            QJsonObject automation = automations.at(index).toObject();
            for (const QString& key :
                 {QStringLiteral("variables"), QStringLiteral("conditions"),
                  QStringLiteral("triggerConfig"), QStringLiteral("permissions")}) {
                automation.remove(key);
            }
            QJsonArray actions = automation.value(QStringLiteral("actions")).toArray();
            for (qsizetype actionIndex = 0; actionIndex < actions.size(); ++actionIndex) {
                QJsonObject action = actions.at(actionIndex).toObject();
                for (const QString& key :
                     {QStringLiteral("conditions"), QStringLiteral("requiredPermissions"),
                      QStringLiteral("confirmBeforeRun")}) {
                    action.remove(key);
                }
                actions.replace(actionIndex, action);
            }
            automation.insert(QStringLiteral("actions"), actions);
            automations.replace(index, automation);
        }
        workspace.insert(QStringLiteral("automations"), automations);
    }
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

QJsonObject withAutomationRootField(const QJsonObject& root, const QString& field,
                                    const QJsonValue& value) {
    QJsonObject result = root;
    QJsonObject workspace = result.value(QStringLiteral("workspace")).toObject();
    QJsonArray automations = workspace.value(QStringLiteral("automations")).toArray();
    QJsonObject automation = automations.isEmpty() ? QJsonObject() : automations.at(0).toObject();
    if (value.isNull()) {
        automation.remove(field);
    } else {
        automation.insert(field, value);
    }
    if (automations.isEmpty()) {
        automations.append(automation);
    } else {
        automations.replace(0, automation);
    }
    workspace.insert(QStringLiteral("automations"), automations);
    result.insert(QStringLiteral("workspace"), workspace);
    return result;
}

QJsonObject withAutomationSectionField(const QJsonObject& root, const QString& section,
                                       const QString& field, const QJsonValue& value) {
    QJsonObject automation = root.value(QStringLiteral("workspace"))
                                 .toObject()
                                 .value(QStringLiteral("automations"))
                                 .toArray()
                                 .at(0)
                                 .toObject();
    QJsonObject object = automation.value(section).toObject();
    if (value.isNull()) {
        object.remove(field);
    } else {
        object.insert(field, value);
    }
    automation.insert(section, object);
    return withAutomationRootField(root, section, automation.value(section));
}

QJsonObject withAutomationArrayField(const QJsonObject& root, const QString& section,
                                     const QString& field, const QJsonValue& value) {
    QJsonObject automation = root.value(QStringLiteral("workspace"))
                                 .toObject()
                                 .value(QStringLiteral("automations"))
                                 .toArray()
                                 .at(0)
                                 .toObject();
    QJsonArray array = automation.value(section).toArray();
    QJsonObject item = array.isEmpty() ? QJsonObject() : array.at(0).toObject();
    if (value.isNull()) {
        item.remove(field);
    } else {
        item.insert(field, value);
    }
    if (array.isEmpty()) {
        array.append(item);
    } else {
        array.replace(0, item);
    }
    return withAutomationRootField(root, section, array);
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
    void exportsSchema5WithSelectorsAndRoundTrips();
    void importsSchema1LegacyLayoutMigratingSelector();
    void rejectsUnsafeSelectorUserRuleId();
    void rejectsUnknownSelectorKeysAndWrongTypes();
    void exportsSchema5WithProfilesAndRulesRoundTrip();
    void importsOlderSchemasMigratingMissingProfilesAndRules();
    void rejectsInvalidProfilesAndUserRules();
    void exportsSchema5WithVariablesConditionsAndPermissionsRoundTrip();
    void schema5VariableTriggerPathRoundTrips();
    void triggerPathRequiresDeclaredVariables();
    void importsOlderSchemasWithoutAutomationExtensions();
    void rejectsSchema6WithActionableMessage();
    void exportsSchema5ProfilesWithDisplays();
    void importsSchema1To5AndRejects6();
    void importsLegacyProfilesWithoutDisplaysAsSingleSnapshot();
    void roundTripsSchema5WithMultipleDisplays();
    void rejectsInvalidDisplaysFailClosed();
    void rejectsInvalidVariablesAndConditions();
    void rejectsInvalidTriggerConfigAndPermissions();
    void rejectsInvalidExtendedActionFields();
    void repositoryVariablesAndConditionsRoundTrip();
    void rejectsDanglingAutomationReferences();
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
    rule.windowId = QStringLiteral("window-2");
    rule.x = 30;
    rule.y = 40;
    rule.width = 640;
    rule.height = 480;
    rule.desktop = 1;
    rule.screen = 2;

    WindowLayout layout;
    layout.id = QStringLiteral("layout-placement");
    layout.name = QStringLiteral("Secondary");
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
                                QStringLiteral("foo `whoami`"),  QStringLiteral("foo $(id)"),
                                QStringLiteral("$HOME"),         QStringLiteral("foo > /tmp/x"),
                                QStringLiteral("foo < /tmp/x"),  QStringLiteral("foo & bg"),
                                QStringLiteral("line\nbreak")};
    for (const QString& argument : dangerous) {
        const QJsonObject object = withEntryField(
            rootObject(sampleExport()), QStringLiteral("arguments"), QJsonArray{argument});
        QString error;
        QVERIFY2(!WorkspaceSerializer::validate(QJsonDocument(object).toJson(), &error),
                 qPrintable(QStringLiteral("argument should be rejected: %1").arg(argument)));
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
    QJsonObject object = asLegacyRoot(rootObject(sampleExport()), 1);
    object = withWindowField(object, QStringLiteral("selector"), QJsonValue(QJsonValue::Null));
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

void WorkspaceSerializerTest::exportsSchema5WithSelectorsAndRoundTrips() {
    const QByteArray data = sampleExport();
    const QJsonObject root = rootObject(data);
    QCOMPARE(root.value(QStringLiteral("schemaVersion")).toInt(), 5);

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
    QCOMPARE(rule.windowId, QStringLiteral("window-1"));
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

void WorkspaceSerializerTest::rejectsSchema6WithActionableMessage() {
    QJsonObject root = rootObject(sampleExport());
    root.insert(QStringLiteral("schemaVersion"), 6);
    const QByteArray data = QJsonDocument(root).toJson(QJsonDocument::Compact);

    QString error;
    QVERIFY(!WorkspaceSerializer::validate(data, &error));
    QVERIFY2(error.contains(QStringLiteral("6")), qPrintable(error));
    QVERIFY2(error.contains(QStringLiteral("1, 2, 3, 4 and 5")), qPrintable(error));
    QVERIFY(!WorkspaceSerializer::importWorkspace(data, nullptr, &error).has_value());
    QVERIFY2(!error.isEmpty(), "the import must explain the rejection");
}

void WorkspaceSerializerTest::rejectsUnknownSelectorKeysAndWrongTypes() {
    {
        const QJsonObject object = withSelectorField(
            rootObject(sampleExport()), QStringLiteral("unexpected"), QStringLiteral("x"));
        QString error;
        QVERIFY(!WorkspaceSerializer::validate(QJsonDocument(object).toJson(), &error));
        QVERIFY2(error.contains(QStringLiteral("unknown key")), qPrintable(error));
    }
    {
        const QJsonObject object = withSelectorField(
            rootObject(sampleExport()), QStringLiteral("normalWindow"), QStringLiteral("yes"));
        QString error;
        QVERIFY(!WorkspaceSerializer::validate(QJsonDocument(object).toJson(), &error));
        QVERIFY2(!error.isEmpty(), "invalid selector type must be rejected");
    }
    {
        const QJsonObject object =
            withSelectorField(rootObject(sampleExport()), QStringLiteral("ordinal"), 1.5);
        QString error;
        QVERIFY(!WorkspaceSerializer::validate(QJsonDocument(object).toJson(), &error));
        QVERIFY2(!error.isEmpty(), "non-integer ordinal must be rejected");
    }
}

void WorkspaceSerializerTest::exportsSchema5WithProfilesAndRulesRoundTrip() {
    const QByteArray data = sampleSchema3Export();
    const QJsonObject root = rootObject(data);
    QCOMPARE(root.value(QStringLiteral("schemaVersion")).toInt(), 5);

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
        QCOMPARE(layout->windows.first().selector.legacyWindowId, QStringLiteral("window-1"));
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
    QVERIFY2(error.contains(QStringLiteral("unknown key")), qPrintable(error));
}

void WorkspaceSerializerTest::exportsSchema5WithVariablesConditionsAndPermissionsRoundTrip() {
    const QByteArray data = sampleExport();
    const QJsonObject root = rootObject(data);
    QCOMPARE(root.value(QStringLiteral("schemaVersion")).toInt(), 5);

    const QJsonObject automation = root.value(QStringLiteral("workspace"))
                                       .toObject()
                                       .value(QStringLiteral("automations"))
                                       .toArray()
                                       .at(0)
                                       .toObject();
    QVERIFY(automation.contains(QStringLiteral("variables")));
    QVERIFY(automation.contains(QStringLiteral("conditions")));
    QVERIFY(automation.contains(QStringLiteral("triggerConfig")));
    QVERIFY(automation.contains(QStringLiteral("permissions")));

    const QJsonObject variable =
        automation.value(QStringLiteral("variables")).toArray().at(0).toObject();
    QCOMPARE(variable.value(QStringLiteral("id")).toString(), QStringLiteral("var-1"));
    QCOMPARE(variable.value(QStringLiteral("name")).toString(), QStringLiteral("destination"));
    QCOMPARE(variable.value(QStringLiteral("kind")).toString(), QStringLiteral("Text"));
    QCOMPARE(variable.value(QStringLiteral("value")).toString(),
             QStringLiteral("https://example.test"));

    const QJsonObject condition =
        automation.value(QStringLiteral("conditions")).toArray().at(0).toObject();
    QCOMPARE(condition.value(QStringLiteral("id")).toString(), QStringLiteral("cond-1"));
    QCOMPARE(condition.value(QStringLiteral("automationId")).toString(),
             QStringLiteral("automation-1"));
    QCOMPARE(condition.value(QStringLiteral("variableName")).toString(),
             QStringLiteral("destination"));
    QCOMPARE(condition.value(QStringLiteral("op")).toString(), QStringLiteral("Equals"));

    const QJsonObject triggerConfig = automation.value(QStringLiteral("triggerConfig")).toObject();
    QCOMPARE(triggerConfig.value(QStringLiteral("path")).toString(),
             QDir::homePath() + QStringLiteral("/input"));
    QCOMPARE(triggerConfig.value(QStringLiteral("intervalMs")).toInt(), 60000);
    QVERIFY(triggerConfig.value(QStringLiteral("consentGiven")).toBool());
    QCOMPARE(triggerConfig.value(QStringLiteral("consentRevision")).toInt(), 3);
    QCOMPARE(triggerConfig.value(QStringLiteral("consentRevisionAtGrant")).toInt(), 3);

    const QJsonObject permissions = automation.value(QStringLiteral("permissions")).toObject();
    QCOMPARE(permissions.value(QStringLiteral("permissionsVersion")).toInt(), 1);
    QCOMPARE(permissions.value(QStringLiteral("grantedPermissions")).toArray().at(0).toString(),
             QStringLiteral("openUrl"));

    const QJsonObject action =
        automation.value(QStringLiteral("actions")).toArray().at(0).toObject();
    QCOMPARE(action.value(QStringLiteral("conditions")).toArray().at(0).toString(),
             QStringLiteral("cond-1"));
    QCOMPARE(action.value(QStringLiteral("requiredPermissions")).toArray().at(0).toString(),
             QStringLiteral("openUrl"));
    QVERIFY(action.value(QStringLiteral("confirmBeforeRun")).toBool());

    QString error;
    QVERIFY2(WorkspaceSerializer::validate(data, &error), qPrintable(error));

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
    const Automation& stored = automations.constFirst();
    QCOMPARE(stored.variables.size(), 1);
    QCOMPARE(stored.variables.first().id, QStringLiteral("var-1"));
    QCOMPARE(stored.variables.first().name, QStringLiteral("destination"));
    QCOMPARE(stored.variables.first().kind, AutomationVariableKind::Text);
    QCOMPARE(stored.conditions.size(), 1);
    QCOMPARE(stored.conditions.first().id, QStringLiteral("cond-1"));
    QCOMPARE(stored.conditions.first().automationId, QStringLiteral("automation-1"));
    QCOMPARE(stored.conditions.first().op, AutomationConditionOp::Equals);
    QCOMPARE(stored.actions.first().conditions, QStringList{QStringLiteral("cond-1")});
    QCOMPARE(stored.actions.first().requiredPermissions, QStringList{QStringLiteral("openUrl")});
    QVERIFY(stored.actions.first().confirmBeforeRun);
    QCOMPARE(stored.grantedPermissions, QStringList{QStringLiteral("openUrl")});
    QCOMPARE(stored.permissionsVersion, 1);
    QCOMPARE(stored.triggerPath, QDir::homePath() + QStringLiteral("/input"));
    QCOMPARE(stored.triggerIntervalMs, 60000);
    QVERIFY(stored.consentGiven);
    QCOMPARE(stored.consentRevision, 3ULL);
    QCOMPARE(stored.consentRevisionAtGrant, 3);
    QCOMPARE(tableRowCount(database, QStringLiteral("SELECT COUNT(*) FROM automation_variables")),
             1);
    QCOMPARE(tableRowCount(database, QStringLiteral("SELECT COUNT(*) FROM automation_conditions")),
             1);

    const QByteArray reexported =
        QJsonDocument(WorkspaceSerializer::exportWorkspace(sampleWorkspace(), sampleEntries(),
                                                           sampleLayout(), automations, {}, {}))
            .toJson(QJsonDocument::Compact);
    QVERIFY2(WorkspaceSerializer::validate(reexported, &error), qPrintable(error));
    QCOMPARE(rootObject(reexported), root);
}

void WorkspaceSerializerTest::schema5VariableTriggerPathRoundTrips() {
    QList<Automation> automations = sampleAutomations();
    Automation& automation = automations.first();
    AutomationVariable folder;
    folder.id = QStringLiteral("var-folder");
    folder.name = QStringLiteral("folder");
    folder.kind = AutomationVariableKind::Path;
    folder.value = QDir::homePath();
    automation.variables.append(folder);
    automation.triggerPath = QStringLiteral("${folder}/input.txt");

    const QByteArray data =
        QJsonDocument(WorkspaceSerializer::exportWorkspace(sampleWorkspace(), sampleEntries(),
                                                           sampleLayout(), automations, {}, {}))
            .toJson(QJsonDocument::Compact);
    QCOMPARE(rootObject(data).value(QStringLiteral("schemaVersion")).toInt(), 5);
    QString error;
    QVERIFY2(WorkspaceSerializer::validate(data, &error), qPrintable(error));

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    Database database(directory.filePath(QStringLiteral("test.sqlite3")));
    WorkspaceRepository repository(&database);
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const auto importedWorkspace = WorkspaceSerializer::importWorkspace(data, &repository, &error);
    QVERIFY2(importedWorkspace.has_value(), qPrintable(error));
    const QList<Automation> stored = repository.automations(importedWorkspace->id, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(stored.size(), 1);
    QCOMPARE(stored.first().triggerPath, QStringLiteral("${folder}/input.txt"));

    const QByteArray reexported =
        QJsonDocument(WorkspaceSerializer::exportWorkspace(sampleWorkspace(), sampleEntries(),
                                                           sampleLayout(), stored, {}, {}))
            .toJson(QJsonDocument::Compact);
    QVERIFY2(WorkspaceSerializer::validate(reexported, &error), qPrintable(error));

    QJsonObject unsafe = rootObject(data);
    QJsonObject workspace = unsafe.value(QStringLiteral("workspace")).toObject();
    QJsonArray automationValues = workspace.value(QStringLiteral("automations")).toArray();
    QJsonObject triggerConfig =
        automationValues.at(0).toObject().value(QStringLiteral("triggerConfig")).toObject();
    triggerConfig.insert(QStringLiteral("path"), QStringLiteral("${folder}/../../etc/passwd"));
    QJsonObject unsafeAutomation = automationValues.at(0).toObject();
    unsafeAutomation.insert(QStringLiteral("triggerConfig"), triggerConfig);
    automationValues.replace(0, unsafeAutomation);
    workspace.insert(QStringLiteral("automations"), automationValues);
    unsafe.insert(QStringLiteral("workspace"), workspace);
    QVERIFY(!WorkspaceSerializer::validate(QJsonDocument(unsafe).toJson(QJsonDocument::Compact),
                                           &error));
}

void WorkspaceSerializerTest::triggerPathRequiresDeclaredVariables() {
    const QJsonObject base = rootObject(sampleExport());
    QString error;
    const QJsonObject declared =
        withAutomationSectionField(base, QStringLiteral("triggerConfig"), QStringLiteral("path"),
                                   QStringLiteral("${destination}/input.txt"));
    QVERIFY2(WorkspaceSerializer::validate(QJsonDocument(declared).toJson(QJsonDocument::Compact),
                                           &error),
             qPrintable(error));

    const QJsonObject undeclared =
        withAutomationSectionField(base, QStringLiteral("triggerConfig"), QStringLiteral("path"),
                                   QStringLiteral("${undefined}/input.txt"));
    QVERIFY(!WorkspaceSerializer::validate(QJsonDocument(undeclared).toJson(QJsonDocument::Compact),
                                           &error));
    QVERIFY2(error.contains(QStringLiteral("nonexistent")), qPrintable(error));

    // Reserved names with a dot are not valid placeholders and fail path validation.
    const QJsonObject reserved =
        withAutomationSectionField(base, QStringLiteral("triggerConfig"), QStringLiteral("path"),
                                   QStringLiteral("${lc.lastRunStatus}/input.txt"));
    QVERIFY(!WorkspaceSerializer::validate(QJsonDocument(reserved).toJson(QJsonDocument::Compact),
                                           &error));
    QVERIFY(!error.isEmpty());
}

void WorkspaceSerializerTest::importsOlderSchemasWithoutAutomationExtensions() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    for (const int version : {1, 2, 3}) {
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

        const QList<Automation> automations = repository.automations(sampleWorkspace().id, &error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(automations.size(), 1);
        const Automation& stored = automations.constFirst();
        QVERIFY(stored.variables.isEmpty());
        QVERIFY(stored.conditions.isEmpty());
        QVERIFY(stored.grantedPermissions.isEmpty());
        QCOMPARE(stored.permissionsVersion, 0); // Legacy keeps previous behavior.
        QVERIFY(stored.triggerPath.isEmpty());
        QCOMPARE(stored.triggerIntervalMs, 0);
        QVERIFY(!stored.consentGiven);
        QCOMPARE(stored.consentRevision, 0ULL);
        QCOMPARE(stored.consentRevisionAtGrant, -1);
        QVERIFY(stored.actions.first().conditions.isEmpty());
        QVERIFY(stored.actions.first().requiredPermissions.isEmpty());
        QVERIFY(!stored.actions.first().confirmBeforeRun);
    }
}

void WorkspaceSerializerTest::rejectsInvalidVariablesAndConditions() {
    const QJsonObject base = rootObject(sampleExport());
    QList<QJsonObject> invalid;
    invalid.append(withAutomationArrayField(base, QStringLiteral("variables"),
                                            QStringLiteral("unexpected"), true));
    invalid.append(
        withAutomationArrayField(base, QStringLiteral("variables"), QStringLiteral("kind"), 42));
    invalid.append(withAutomationArrayField(base, QStringLiteral("variables"),
                                            QStringLiteral("kind"), QStringLiteral("Textual")));
    invalid.append(withAutomationArrayField(base, QStringLiteral("variables"),
                                            QStringLiteral("name"), QStringLiteral("1bad")));
    invalid.append(withAutomationArrayField(base, QStringLiteral("variables"),
                                            QStringLiteral("name"), QString(300, u'a')));
    invalid.append(withAutomationArrayField(base, QStringLiteral("variables"),
                                            QStringLiteral("value"), QStringLiteral("foo; rm")));
    invalid.append(withAutomationArrayField(base, QStringLiteral("variables"),
                                            QStringLiteral("value"),
                                            QStringLiteral("linha\noutra")));
    invalid.append(withAutomationArrayField(base, QStringLiteral("variables"),
                                            QStringLiteral("value"), QJsonValue(QJsonValue::Null)));
    invalid.append(withAutomationArrayField(base, QStringLiteral("conditions"),
                                            QStringLiteral("op"), QStringLiteral("Matches")));
    invalid.append(withAutomationArrayField(base, QStringLiteral("conditions"),
                                            QStringLiteral("variableName"), QStringLiteral("a-b")));
    invalid.append(withAutomationArrayField(base, QStringLiteral("conditions"),
                                            QStringLiteral("value"), QString(300, u'x')));
    invalid.append(withAutomationArrayField(base, QStringLiteral("conditions"),
                                            QStringLiteral("unexpected"), true));
    invalid.append(withAutomationRootField(base, QStringLiteral("variables"), 42));
    invalid.append(withAutomationRootField(base, QStringLiteral("conditions"), true));

    QJsonObject numberVariable = withAutomationArrayField(
        base, QStringLiteral("variables"), QStringLiteral("kind"), QStringLiteral("Number"));
    invalid.append(withAutomationArrayField(numberVariable, QStringLiteral("variables"),
                                            QStringLiteral("value"), QStringLiteral("dez")));
    QJsonObject pathVariable = withAutomationArrayField(
        base, QStringLiteral("variables"), QStringLiteral("kind"), QStringLiteral("Path"));
    invalid.append(withAutomationArrayField(pathVariable, QStringLiteral("variables"),
                                            QStringLiteral("value"), QStringLiteral("relativo")));
    invalid.append(withAutomationArrayField(pathVariable, QStringLiteral("variables"),
                                            QStringLiteral("value"), QStringLiteral("/proc/fora")));

    // Variable names and condition ids are unique within the automation.
    QJsonObject automation = base.value(QStringLiteral("workspace"))
                                 .toObject()
                                 .value(QStringLiteral("automations"))
                                 .toArray()
                                 .at(0)
                                 .toObject();
    QJsonArray variables = automation.value(QStringLiteral("variables")).toArray();
    variables.append(variables.at(0));
    invalid.append(withAutomationRootField(base, QStringLiteral("variables"), variables));
    QJsonArray conditions = automation.value(QStringLiteral("conditions")).toArray();
    conditions.append(conditions.at(0));
    invalid.append(withAutomationRootField(base, QStringLiteral("conditions"), conditions));

    for (const QJsonObject& object : invalid) {
        QString failure;
        QVERIFY(!WorkspaceSerializer::validate(QJsonDocument(object).toJson(QJsonDocument::Compact),
                                               &failure));
        QVERIFY2(!failure.isEmpty(), "each invalid field must indicate the reason");
    }

    const QJsonObject validNumber = withAutomationArrayField(
        withAutomationArrayField(base, QStringLiteral("variables"), QStringLiteral("kind"),
                                 QStringLiteral("Number")),
        QStringLiteral("variables"), QStringLiteral("value"), QStringLiteral("12.5"));
    QString error;
    QVERIFY2(WorkspaceSerializer::validate(QJsonDocument(validNumber).toJson(), &error),
             qPrintable(error));
    const QJsonObject validPath = withAutomationArrayField(
        withAutomationArrayField(base, QStringLiteral("variables"), QStringLiteral("kind"),
                                 QStringLiteral("Path")),
        QStringLiteral("variables"), QStringLiteral("value"),
        QString(QDir::homePath() + QStringLiteral("/documentos")));
    QVERIFY2(WorkspaceSerializer::validate(QJsonDocument(validPath).toJson(), &error),
             qPrintable(error));
}

void WorkspaceSerializerTest::rejectsInvalidTriggerConfigAndPermissions() {
    const QJsonObject base = rootObject(sampleExport());
    QList<QJsonObject> invalid;
    invalid.append(withAutomationSectionField(base, QStringLiteral("triggerConfig"),
                                              QStringLiteral("unexpected"), true));
    invalid.append(withAutomationSectionField(base, QStringLiteral("triggerConfig"),
                                              QStringLiteral("intervalMs"),
                                              QStringLiteral("60000")));
    invalid.append(withAutomationSectionField(base, QStringLiteral("triggerConfig"),
                                              QStringLiteral("intervalMs"), 1000));
    invalid.append(withAutomationSectionField(base, QStringLiteral("triggerConfig"),
                                              QStringLiteral("intervalMs"), 90000000));
    invalid.append(withAutomationSectionField(base, QStringLiteral("triggerConfig"),
                                              QStringLiteral("path"), QStringLiteral("relativo")));
    invalid.append(withAutomationSectionField(base, QStringLiteral("triggerConfig"),
                                              QStringLiteral("path"),
                                              QStringLiteral("/proc/fora")));
    invalid.append(withAutomationSectionField(base, QStringLiteral("triggerConfig"),
                                              QStringLiteral("consentGiven"),
                                              QStringLiteral("sim")));
    invalid.append(withAutomationSectionField(base, QStringLiteral("triggerConfig"),
                                              QStringLiteral("consentRevision"), -1));
    invalid.append(withAutomationSectionField(base, QStringLiteral("triggerConfig"),
                                              QStringLiteral("consentRevisionAtGrant"), -2));
    invalid.append(withAutomationSectionField(base, QStringLiteral("permissions"),
                                              QStringLiteral("unexpected"), true));
    invalid.append(withAutomationSectionField(base, QStringLiteral("permissions"),
                                              QStringLiteral("grantedPermissions"), 42));
    invalid.append(withAutomationSectionField(base, QStringLiteral("permissions"),
                                              QStringLiteral("grantedPermissions"),
                                              QJsonArray{QStringLiteral("sudo")}));
    QJsonObject automation = base.value(QStringLiteral("workspace"))
                                 .toObject()
                                 .value(QStringLiteral("automations"))
                                 .toArray()
                                 .at(0)
                                 .toObject();
    QJsonObject permissionsObject = automation.value(QStringLiteral("permissions")).toObject();
    QJsonArray granted = permissionsObject.value(QStringLiteral("grantedPermissions")).toArray();
    granted.append(granted.at(0));
    invalid.append(
        withAutomationRootField(base, QStringLiteral("permissions"),
                                QJsonObject{{QStringLiteral("grantedPermissions"), granted},
                                            {QStringLiteral("permissionsVersion"), 1}}));
    invalid.append(withAutomationSectionField(base, QStringLiteral("permissions"),
                                              QStringLiteral("permissionsVersion"), 2));
    invalid.append(withAutomationSectionField(base, QStringLiteral("permissions"),
                                              QStringLiteral("permissionsVersion"),
                                              QStringLiteral("1")));

    for (const QJsonObject& object : invalid) {
        QString failure;
        QVERIFY(!WorkspaceSerializer::validate(QJsonDocument(object).toJson(QJsonDocument::Compact),
                                               &failure));
        QVERIFY2(!failure.isEmpty(), "each invalid field must indicate the reason");
    }
}

void WorkspaceSerializerTest::rejectsInvalidExtendedActionFields() {
    const QJsonObject base = rootObject(sampleExport());
    QList<QJsonObject> invalid;
    invalid.append(withAutomationField(base, QStringLiteral("unexpected"), true));
    invalid.append(withAutomationField(base, QStringLiteral("conditions"), 42));
    invalid.append(withAutomationField(base, QStringLiteral("conditions"),
                                       QJsonArray{QStringLiteral("a;rm")}));
    invalid.append(withAutomationField(base, QStringLiteral("requiredPermissions"), true));
    invalid.append(withAutomationField(base, QStringLiteral("requiredPermissions"),
                                       QJsonArray{QStringLiteral("sudo")}));
    invalid.append(
        withAutomationField(base, QStringLiteral("confirmBeforeRun"), QStringLiteral("sim")));

    for (const QJsonObject& object : invalid) {
        QString failure;
        QVERIFY(!WorkspaceSerializer::validate(QJsonDocument(object).toJson(QJsonDocument::Compact),
                                               &failure));
        QVERIFY2(!failure.isEmpty(), "each invalid field must indicate the reason");
    }
}

void WorkspaceSerializerTest::repositoryVariablesAndConditionsRoundTrip() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    Database database(directory.filePath(QStringLiteral("test.sqlite3")));
    WorkspaceRepository repository(&database);
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const auto workspace = repository.create(QStringLiteral("Contexto"), QString(), &error);
    QVERIFY2(workspace.has_value(), qPrintable(error));

    Automation automation;
    automation.id = QStringLiteral("auto-vars");
    automation.workspaceId = workspace->id;
    automation.name = QStringLiteral("With variables");
    automation.trigger = QStringLiteral("manual");
    QVERIFY2(repository.saveAutomation(automation, &error), qPrintable(error));

    AutomationVariable variable;
    variable.name = QStringLiteral("alvo");
    variable.kind = AutomationVariableKind::Number;
    variable.value = QStringLiteral("42");
    const QString variableId = repository.saveVariable(automation.id, variable, &error);
    QVERIFY2(!variableId.isEmpty(), qPrintable(error));

    AutomationCondition condition;
    condition.variableName = QStringLiteral("alvo");
    condition.op = AutomationConditionOp::NotEquals;
    condition.value = QStringLiteral("0");
    const QString conditionId = repository.saveCondition(automation.id, condition, &error);
    QVERIFY2(!conditionId.isEmpty(), qPrintable(error));

    const QList<AutomationVariable> variables = repository.variables(automation.id, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(variables.size(), 1);
    QCOMPARE(variables.first().id, variableId);
    QCOMPARE(variables.first().kind, AutomationVariableKind::Number);
    QCOMPARE(variables.first().value, QStringLiteral("42"));

    const QList<AutomationCondition> conditions = repository.conditions(automation.id, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(conditions.size(), 1);
    QCOMPARE(conditions.first().id, conditionId);
    QCOMPARE(conditions.first().automationId, automation.id);
    QCOMPARE(conditions.first().op, AutomationConditionOp::NotEquals);
    QCOMPARE(repository.automations(workspace->id, &error).constFirst().variables.size(), 1);
    QCOMPARE(repository.automations(workspace->id, &error).constFirst().conditions.size(), 1);

    QVERIFY2(repository.removeVariable(automation.id, variableId, &error), qPrintable(error));
    QVERIFY2(repository.removeCondition(automation.id, conditionId, &error), qPrintable(error));
    QVERIFY(repository.variables(automation.id, &error).isEmpty());
    QVERIFY(repository.conditions(automation.id, &error).isEmpty());

    QVERIFY2(!repository.saveVariable(automation.id, variable, &error).isEmpty(),
             qPrintable(error));
    QVERIFY2(!repository.saveCondition(automation.id, condition, &error).isEmpty(),
             qPrintable(error));
    QSqlQuery query(database.database());
    QVERIFY(query.exec(QStringLiteral("DELETE FROM automations WHERE id = 'auto-vars'")));
    QCOMPARE(tableRowCount(database, QStringLiteral("SELECT COUNT(*) FROM automation_variables")),
             0);
    QCOMPARE(tableRowCount(database, QStringLiteral("SELECT COUNT(*) FROM automation_conditions")),
             0);
}

void WorkspaceSerializerTest::rejectsDanglingAutomationReferences() {
    const QJsonObject base = rootObject(sampleExport());
    QString error;
    QVERIFY2(WorkspaceSerializer::validate(QJsonDocument(base).toJson(), &error),
             qPrintable(error));

    struct Case final {
        QJsonObject data;
        QString reason;
    };
    const QList<Case> cases{
        {withAutomationField(base, QStringLiteral("conditions"),
                             QJsonArray{QStringLiteral("cond-nonexistent")}),
         QStringLiteral("non-existent")},
        {withAutomationArrayField(base, QStringLiteral("conditions"),
                                  QStringLiteral("automationId"), QStringLiteral("outra")),
         QStringLiteral("another automation")},
        {withAutomationArrayField(base, QStringLiteral("conditions"),
                                  QStringLiteral("variableName"), QStringLiteral("nonexistent")),
         QStringLiteral("non-existent variable")},
    };
    for (const Case& item : cases) {
        const QByteArray data = QJsonDocument(item.data).toJson(QJsonDocument::Compact);
        QString failure;
        QVERIFY(!WorkspaceSerializer::validate(data, &failure));
        QVERIFY2(failure.contains(item.reason), qPrintable(failure));
    }

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    Database database(directory.filePath(QStringLiteral("test.sqlite3")));
    WorkspaceRepository repository(&database);
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const QByteArray invalid =
        QJsonDocument(cases.constFirst().data).toJson(QJsonDocument::Compact);
    QVERIFY(!WorkspaceSerializer::importWorkspace(invalid, &repository, &error).has_value());
    QVERIFY2(error.contains(QStringLiteral("non-existent")), qPrintable(error));
    QCOMPARE(tableRowCount(database, QStringLiteral("SELECT COUNT(*) FROM automations")), 0);
}

void WorkspaceSerializerTest::exportsSchema5ProfilesWithDisplays() {
    LayoutProfile profile = sampleProfiles().constFirst();
    DisplaySnapshot primary;
    primary.name = QStringLiteral("DP-1");
    primary.serialNumber = QStringLiteral("SER-A");
    primary.width = 1920;
    primary.height = 1080;
    primary.scalePercent = 100;
    primary.logicalOriginX = 0;
    primary.logicalOriginY = 0;
    primary.hasLogicalOrigin = true;
    profile.displays = {primary};

    const QByteArray data = QJsonDocument(WorkspaceSerializer::exportWorkspace(
                                              sampleWorkspace(), sampleEntries(), sampleLayout(),
                                              sampleAutomations(), {profile}, sampleUserRules()))
                                .toJson(QJsonDocument::Compact);
    const QJsonObject root = rootObject(data);
    QCOMPARE(root.value(QStringLiteral("schemaVersion")).toInt(), 5);

    const QJsonObject exportedProfile = root.value(QStringLiteral("workspace"))
                                            .toObject()
                                            .value(QStringLiteral("profiles"))
                                            .toArray()
                                            .at(0)
                                            .toObject();
    const QJsonArray displays = exportedProfile.value(QStringLiteral("displays")).toArray();
    QCOMPARE(displays.size(), 1);
    const QJsonObject display = displays.at(0).toObject();
    QCOMPARE(display.value(QStringLiteral("name")).toString(), QStringLiteral("DP-1"));
    QCOMPARE(display.value(QStringLiteral("serialNumber")).toString(), QStringLiteral("SER-A"));
    QCOMPARE(display.value(QStringLiteral("width")).toInt(), 1920);
    QCOMPARE(display.value(QStringLiteral("height")).toInt(), 1080);
    QCOMPARE(display.value(QStringLiteral("scalePercent")).toInt(), 100);
    QCOMPARE(display.value(QStringLiteral("logicalOriginX")).toInt(), 0);
    QCOMPARE(display.value(QStringLiteral("logicalOriginY")).toInt(), 0);
    QVERIFY(display.value(QStringLiteral("hasLogicalOrigin")).toBool());
}

void WorkspaceSerializerTest::importsSchema1To5AndRejects6() {
    QString error;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());

    for (int version = 1; version <= 5; ++version) {
        QByteArray data;
        if (version == 5) {
            data = sampleExport();
        } else {
            QJsonObject root = asLegacyRoot(rootObject(sampleExport()), version);
            if (version == 1) {
                root =
                    withWindowField(root, QStringLiteral("selector"), QJsonValue(QJsonValue::Null));
            }
            data = QJsonDocument(root).toJson(QJsonDocument::Compact);
        }
        QVERIFY2(WorkspaceSerializer::validate(data, &error),
                 qPrintable(QStringLiteral("v%1: %2").arg(version).arg(error)));

        Database database(directory.filePath(QStringLiteral("v%1.sqlite3").arg(version)));
        WorkspaceRepository repository(&database);
        QVERIFY2(repository.initialize(&error), qPrintable(error));
        QVERIFY2(WorkspaceSerializer::importWorkspace(data, &repository, &error).has_value(),
                 qPrintable(QStringLiteral("v%1: %2").arg(version).arg(error)));
    }

    QJsonObject root = rootObject(sampleExport());
    root.insert(QStringLiteral("schemaVersion"), 6);
    const QByteArray invalid = QJsonDocument(root).toJson(QJsonDocument::Compact);
    QVERIFY(!WorkspaceSerializer::validate(invalid, &error));
    QVERIFY2(error.contains(QStringLiteral("1, 2, 3, 4 and 5")), qPrintable(error));
    QVERIFY(!WorkspaceSerializer::importWorkspace(invalid, nullptr, &error).has_value());
}

void WorkspaceSerializerTest::importsLegacyProfilesWithoutDisplaysAsSingleSnapshot() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());

    for (const int version : {3, 4}) {
        QJsonObject root = asLegacyRoot(rootObject(sampleSchema3Export()), version);
        QJsonObject workspace = root.value(QStringLiteral("workspace")).toObject();
        QJsonArray profiles = workspace.value(QStringLiteral("profiles")).toArray();
        QJsonObject profile = profiles.at(0).toObject();
        profile.remove(QStringLiteral("displays"));
        profiles.replace(0, profile);
        workspace.insert(QStringLiteral("profiles"), profiles);
        root.insert(QStringLiteral("workspace"), workspace);
        const QByteArray data = QJsonDocument(root).toJson(QJsonDocument::Compact);

        QString error;
        QVERIFY2(WorkspaceSerializer::validate(data, &error), qPrintable(error));

        Database database(
            directory.filePath(QStringLiteral("legacy-profile-v%1.sqlite3").arg(version)));
        WorkspaceRepository repository(&database);
        QVERIFY2(repository.initialize(&error), qPrintable(error));
        QVERIFY2(WorkspaceSerializer::importWorkspace(data, &repository, &error).has_value(),
                 qPrintable(error));

        const QList<LayoutProfile> stored = repository.profiles(sampleWorkspace().id, &error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(stored.size(), 1);
        const LayoutProfile& imported = stored.constFirst();
        QCOMPARE(imported.displays.size(), 1);
        const DisplaySnapshot display = imported.displays.constFirst();
        QCOMPARE(display.name, imported.outputKey);
        QCOMPARE(display.serialNumber, imported.outputSerial);
        QCOMPARE(display.width, imported.width);
        QCOMPARE(display.height, imported.height);
        QCOMPARE(display.scalePercent, imported.scalePercent);
        QCOMPARE(display.logicalOriginX, 0);
        QCOMPARE(display.logicalOriginY, 0);
        QVERIFY(!display.hasLogicalOrigin);
    }
}

void WorkspaceSerializerTest::roundTripsSchema5WithMultipleDisplays() {
    LayoutProfile profile = sampleProfiles().constFirst();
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
    secondary.logicalOriginY = -10;
    secondary.hasLogicalOrigin = true;
    profile.displays = {primary, secondary};

    const QByteArray data = QJsonDocument(WorkspaceSerializer::exportWorkspace(
                                              sampleWorkspace(), sampleEntries(), sampleLayout(),
                                              sampleAutomations(), {profile}, sampleUserRules()))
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

    const QList<LayoutProfile> stored = repository.profiles(sampleWorkspace().id, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(stored.size(), 1);
    const LayoutProfile& imported = stored.constFirst();
    QCOMPARE(imported.displays.size(), 2);
    QCOMPARE(imported.displays.at(0).name, primary.name);
    QCOMPARE(imported.displays.at(0).serialNumber, primary.serialNumber);
    QCOMPARE(imported.displays.at(0).width, primary.width);
    QCOMPARE(imported.displays.at(0).height, primary.height);
    QCOMPARE(imported.displays.at(0).scalePercent, primary.scalePercent);
    QCOMPARE(imported.displays.at(0).logicalOriginX, primary.logicalOriginX);
    QCOMPARE(imported.displays.at(0).logicalOriginY, primary.logicalOriginY);
    QCOMPARE(imported.displays.at(0).hasLogicalOrigin, primary.hasLogicalOrigin);
    QCOMPARE(imported.displays.at(1).name, secondary.name);
    QCOMPARE(imported.displays.at(1).serialNumber, secondary.serialNumber);
    QCOMPARE(imported.displays.at(1).width, secondary.width);
    QCOMPARE(imported.displays.at(1).height, secondary.height);
    QCOMPARE(imported.displays.at(1).scalePercent, secondary.scalePercent);
    QCOMPARE(imported.displays.at(1).logicalOriginX, secondary.logicalOriginX);
    QCOMPARE(imported.displays.at(1).logicalOriginY, secondary.logicalOriginY);
    QCOMPARE(imported.displays.at(1).hasLogicalOrigin, secondary.hasLogicalOrigin);

    const QByteArray reexported =
        QJsonDocument(WorkspaceSerializer::exportWorkspace(sampleWorkspace(), sampleEntries(),
                                                           sampleLayout(), sampleAutomations(),
                                                           stored, sampleUserRules()))
            .toJson(QJsonDocument::Compact);
    QVERIFY2(WorkspaceSerializer::validate(reexported, &error), qPrintable(error));
    QCOMPARE(rootObject(reexported)
                 .value(QStringLiteral("workspace"))
                 .toObject()
                 .value(QStringLiteral("profiles"))
                 .toArray()
                 .at(0)
                 .toObject()
                 .value(QStringLiteral("displays")),
             rootObject(data)
                 .value(QStringLiteral("workspace"))
                 .toObject()
                 .value(QStringLiteral("profiles"))
                 .toArray()
                 .at(0)
                 .toObject()
                 .value(QStringLiteral("displays")));
}

void WorkspaceSerializerTest::rejectsInvalidDisplaysFailClosed() {
    LayoutProfile profile = sampleProfiles().constFirst();
    DisplaySnapshot display;
    display.name = QStringLiteral("DP-1");
    display.serialNumber = QStringLiteral("SER-A");
    display.width = 1920;
    display.height = 1080;
    display.scalePercent = 100;
    display.logicalOriginX = 0;
    display.logicalOriginY = 0;
    display.hasLogicalOrigin = true;
    profile.displays = {display};

    const QJsonObject base =
        rootObject(QJsonDocument(WorkspaceSerializer::exportWorkspace(
                                     sampleWorkspace(), sampleEntries(), sampleLayout(),
                                     sampleAutomations(), {profile}, sampleUserRules()))
                       .toJson(QJsonDocument::Compact));

    auto withDisplayField = [&](const QString& field, const QJsonValue& value) {
        QJsonObject root = base;
        QJsonObject workspace = root.value(QStringLiteral("workspace")).toObject();
        QJsonArray profiles = workspace.value(QStringLiteral("profiles")).toArray();
        QJsonObject p = profiles.at(0).toObject();
        QJsonArray displays = p.value(QStringLiteral("displays")).toArray();
        QJsonObject d = displays.at(0).toObject();
        if (value.isUndefined()) {
            d.remove(field);
        } else {
            d.insert(field, value);
        }
        displays.replace(0, d);
        p.insert(QStringLiteral("displays"), displays);
        profiles.replace(0, p);
        workspace.insert(QStringLiteral("profiles"), profiles);
        root.insert(QStringLiteral("workspace"), workspace);
        return root;
    };

    const QList<QJsonObject> invalid{
        withDisplayField(QStringLiteral("unexpected"), true),
        withDisplayField(QStringLiteral("name"), 42),
        withDisplayField(QStringLiteral("serialNumber"), QJsonValue(QJsonValue::Null)),
        withDisplayField(QStringLiteral("width"), -1),
        withDisplayField(QStringLiteral("height"), QStringLiteral("1080")),
        withDisplayField(QStringLiteral("scalePercent"), 0),
        withDisplayField(QStringLiteral("scalePercent"), 1001),
        withDisplayField(QStringLiteral("logicalOriginX"), 1.5),
        withDisplayField(QStringLiteral("logicalOriginY"), QStringLiteral("0")),
        withDisplayField(QStringLiteral("hasLogicalOrigin"), QStringLiteral("true")),
        withDisplayField(QStringLiteral("name"), QJsonValue(QJsonValue::Undefined)),
    };

    QJsonObject missingDisplays = base;
    {
        QJsonObject workspace = missingDisplays.value(QStringLiteral("workspace")).toObject();
        QJsonArray profiles = workspace.value(QStringLiteral("profiles")).toArray();
        QJsonObject p = profiles.at(0).toObject();
        p.remove(QStringLiteral("displays"));
        profiles.replace(0, p);
        workspace.insert(QStringLiteral("profiles"), profiles);
        missingDisplays.insert(QStringLiteral("workspace"), workspace);
    }
    QList<QJsonObject> allInvalid = invalid;
    allInvalid.append(missingDisplays);

    QJsonObject displaysNotArray = base;
    {
        QJsonObject workspace = displaysNotArray.value(QStringLiteral("workspace")).toObject();
        QJsonArray profiles = workspace.value(QStringLiteral("profiles")).toArray();
        QJsonObject p = profiles.at(0).toObject();
        p.insert(QStringLiteral("displays"), 42);
        profiles.replace(0, p);
        workspace.insert(QStringLiteral("profiles"), profiles);
        displaysNotArray.insert(QStringLiteral("workspace"), workspace);
    }
    allInvalid.append(displaysNotArray);

    QJsonObject displayNotObject = base;
    {
        QJsonObject workspace = displayNotObject.value(QStringLiteral("workspace")).toObject();
        QJsonArray profiles = workspace.value(QStringLiteral("profiles")).toArray();
        QJsonObject p = profiles.at(0).toObject();
        p.insert(QStringLiteral("displays"), QJsonArray{42});
        profiles.replace(0, p);
        workspace.insert(QStringLiteral("profiles"), profiles);
        displayNotObject.insert(QStringLiteral("workspace"), workspace);
    }
    allInvalid.append(displayNotObject);

    QJsonObject emptyDisplays = base;
    {
        QJsonObject workspace = emptyDisplays.value(QStringLiteral("workspace")).toObject();
        QJsonArray profiles = workspace.value(QStringLiteral("profiles")).toArray();
        QJsonObject p = profiles.at(0).toObject();
        p.insert(QStringLiteral("displays"), QJsonArray{});
        profiles.replace(0, p);
        workspace.insert(QStringLiteral("profiles"), profiles);
        emptyDisplays.insert(QStringLiteral("workspace"), workspace);
    }
    allInvalid.append(emptyDisplays);

    for (const QJsonObject& object : allInvalid) {
        QString error;
        const QByteArray data = QJsonDocument(object).toJson(QJsonDocument::Compact);
        QVERIFY2(!WorkspaceSerializer::validate(data, &error),
                 qPrintable(QStringLiteral("should reject: %1").arg(QString::fromUtf8(data))));
        QVERIFY2(!error.isEmpty(), "rejection without reason");

        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        Database database(directory.filePath(QStringLiteral("test.sqlite3")));
        WorkspaceRepository repository(&database);
        QString dbError;
        QVERIFY2(repository.initialize(&dbError), qPrintable(dbError));
        QVERIFY(!WorkspaceSerializer::importWorkspace(data, &repository, &error).has_value());
        QCOMPARE(tableRowCount(database, QStringLiteral("SELECT COUNT(*) FROM workspaces")), 0);
        QCOMPARE(tableRowCount(database, QStringLiteral("SELECT COUNT(*) FROM layout_profiles")),
                 0);
    }
}

void WorkspaceSerializerTest::rejectsUnsafeSelectorUserRuleId() {
    QJsonObject object = rootObject(sampleExport());
    QJsonObject workspace = object.value(QStringLiteral("workspace")).toObject();
    QJsonObject layout = workspace.value(QStringLiteral("windowLayout")).toObject();
    QJsonArray windows = layout.value(QStringLiteral("windows")).toArray();
    QJsonObject window = windows.at(0).toObject();
    QJsonObject selector = window.value(QStringLiteral("selector")).toObject();
    selector.insert(QStringLiteral("userRuleId"), QStringLiteral("bad;id"));
    window.insert(QStringLiteral("selector"), selector);
    windows.replace(0, window);
    layout.insert(QStringLiteral("windows"), windows);
    workspace.insert(QStringLiteral("windowLayout"), layout);
    object.insert(QStringLiteral("workspace"), workspace);

    QString error;
    QVERIFY2(!WorkspaceSerializer::validate(QJsonDocument(object).toJson(QJsonDocument::Compact),
                                            &error),
             "unsafe selector userRuleId should be rejected");
    QVERIFY(error.contains(QStringLiteral("userRuleId")));
}

QTEST_GUILESS_MAIN(WorkspaceSerializerTest)

#include "tst_workspace_serializer.moc"
