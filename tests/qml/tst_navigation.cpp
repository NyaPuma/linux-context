#include "infrastructure/settings.h"
#include "infrastructure/workspace_repository.h"
#include "presentation/settings_model.h"
#include "presentation/workspace_list_model.h"

#include <KConfig>
#include <QDir>
#include <QFile>
#include <QPointer>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QScopedPointer>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

namespace {

class TranslationStub final : public QObject {
    Q_OBJECT
  public:
    Q_INVOKABLE QString i18n(const QString& text) const {
        return text;
    }
    Q_INVOKABLE QString i18n(const QString& text, const QVariant&) const {
        return text;
    }
};

class ActivationServiceStub final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool active READ active CONSTANT)
    Q_PROPERTY(QStringList resultList READ resultList CONSTANT)
    Q_PROPERTY(QString layoutStatus READ layoutStatus CONSTANT)
    Q_PROPERTY(QString layoutProgress READ layoutProgress CONSTANT)
    Q_PROPERTY(QString backendStatus READ backendStatus CONSTANT)
    Q_PROPERTY(QString backendId READ backendId CONSTANT)
    Q_PROPERTY(QString previewStatus READ previewStatus NOTIFY previewStatusChanged)
    Q_PROPERTY(QStringList previewList READ previewList NOTIFY previewListChanged)
  public:
    bool active() const {
        return false;
    }
    QStringList resultList() const {
        return {};
    }

    QString layoutStatus() const {
        return {};
    }
    QString layoutProgress() const {
        return {};
    }
    QString backendStatus() const {
        return QStringLiteral("supported");
    }
    QString backendId() const {
        return QStringLiteral("kwin-wayland");
    }
    QString previewStatus() const {
        return QStringLiteral("empty");
    }
    QStringList previewList() const {
        return {};
    }
    Q_INVOKABLE void activateWorkspace(const QString&) {}
    Q_INVOKABLE void captureWorkspaceLayout(const QString&) {}
    Q_INVOKABLE void restoreWorkspaceLayout(const QString&) {}
    Q_INVOKABLE void refreshBackendStatus() {}
    Q_INVOKABLE void showPreview(const QString&) {}
  Q_SIGNALS:
    void previewStatusChanged();
    void previewListChanged();
};

class AutomationEngineStub final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool running READ running CONSTANT)
    Q_PROPERTY(QVariantList runHistory READ runHistory CONSTANT)
    Q_PROPERTY(QString saveError READ saveError CONSTANT)
  public:
    bool running() const {
        return false;
    }
    QVariantList runHistory() const {
        return {};
    }
    QString saveError() const {
        return {};
    }
    Q_INVOKABLE QString createId() const {
        return QStringLiteral("stub-id");
    }
    Q_INVOKABLE bool triggerRequiresConsent(const QString&) const {
        return false;
    }
    Q_INVOKABLE bool validateAutomationDraft(const QVariantMap&, const QStringList&) const {
        return false;
    }
    Q_INVOKABLE QString saveAutomationDraft(const QString&, const QString&, const QVariantMap&,
                                            const QStringList&) const {
        return {};
    }
    Q_INVOKABLE QString runDraft(const QString&, const QString&, const QString&, const QStringList&,
                                 bool, const QString&) const {
        return {};
    }
    Q_INVOKABLE QString runSaved(const QString&, const QString&, bool) const {
        return {};
    }
    Q_INVOKABLE QStringList previewDraft(const QStringList&, const QString&, bool) const {
        return {};
    }
    Q_INVOKABLE QVariantList savedAutomations(const QString&) const {
        return {};
    }
    Q_INVOKABLE void cancelRun(const QString&) {}
    Q_INVOKABLE void clearError() {}
    Q_INVOKABLE bool consentValid(const QString&, const QString&) const {
        return false;
    }
    Q_INVOKABLE QString repeat(const QString&) const {
        return {};
    }
};

class AutomationTriggersStub final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList registeredTriggers READ registeredTriggers CONSTANT)
  public:
    QVariantList registeredTriggers() const {
        return {};
    }
    Q_INVOKABLE void registerTriggers(bool = true) {}
};

class NavigationFixture final {
  public:
    NavigationFixture()
        : m_repository(m_dir.filePath(QStringLiteral("nav.sqlite3"))),
          m_workspaceModel(&m_repository),
          m_config(m_dir.filePath(QStringLiteral("settings.rc")), KConfig::SimpleConfig),
          m_settings(&m_config), m_settingsModel(&m_settings, nullptr) {
        QString dbError;
        m_ok = m_repository.initialize(&dbError);
        if (!m_ok) {
            m_error = QStringLiteral("db: ") + dbError;
            return;
        }
        m_ok = setupModule();
        if (!m_ok)
            return;
        m_engine.addImportPath(m_moduleRoot.path());
        m_engine.rootContext()->setContextProperty(QStringLiteral("settingsModel"),
                                                   &m_settingsModel);
        m_engine.rootContext()->setContextProperty(QStringLiteral("workspaceModel"),
                                                   &m_workspaceModel);
        m_engine.rootContext()->setContextProperty(QStringLiteral("activationService"),
                                                   &m_activation);
        m_engine.rootContext()->setContextProperty(QStringLiteral("automationEngine"),
                                                   &m_automationEngine);
        m_engine.rootContext()->setContextProperty(QStringLiteral("automationTriggers"),
                                                   &m_automationTriggers);
        m_engine.rootContext()->setContextObject(&m_translation);
    }

    bool ok() const {
        return m_ok;
    }
    QString error() const {
        return m_error;
    }
    QQmlEngine* engine() {
        return &m_engine;
    }
    SettingsModel* settingsModel() {
        return &m_settingsModel;
    }
    WorkspaceListModel* workspaceModel() {
        return &m_workspaceModel;
    }
    WorkspaceRepository* repository() {
        return &m_repository;
    }

    bool create(const QString& typeName, QObject** out, QString* error) {
        QQmlComponent c(&m_engine, QStringLiteral("org.linuxcontext.app"), typeName);
        if (c.status() == QQmlComponent::Loading)
            c.loadUrl(c.url());
        if (c.isError()) {
            *error = c.errorString();
            return false;
        }
        QObject* obj = c.create();
        if (!obj) {
            QStringList errs;
            for (const auto& e : c.errors())
                errs << e.toString();
            *error = errs.join(QStringLiteral(" | "));
            if (error->isEmpty())
                *error = QStringLiteral("create failed, status=") + QString::number(c.status());
            return false;
        }
        m_obj.reset(obj);
        *out = obj;
        return true;
    }

    bool createInline(const QByteArray& qml, QObject** out, QString* error) {
        QQmlComponent c(&m_engine);
        c.setData(qml, QUrl(QStringLiteral("inline:NavTest.qml")));
        for (int i = 0; i < 500 && c.status() == QQmlComponent::Loading; ++i)
            QTest::qWait(10);
        if (c.isError()) {
            *error = c.errorString();
            return false;
        }
        QObject* obj = c.create();
        if (!obj) {
            *error = c.errorString();
            if (error->isEmpty())
                *error = QStringLiteral("inline create failed");
            return false;
        }
        m_obj.reset(obj);
        *out = obj;
        return true;
    }

  private:
    bool setupModule() {
        const QDir root(m_moduleRoot.path());
        const QString modPath = root.filePath(QStringLiteral("org/linuxcontext/app"));
        if (!QDir().mkpath(modPath)) {
            m_error = QStringLiteral("mkpath failed");
            return false;
        }
        const QString src = QString::fromUtf8(P12_QML_SRC_DIR);
        auto link = [&](const QString& rel, const QString& targetName) -> bool {
            const QString dst = modPath + QLatin1Char('/') + targetName;
            QFile::remove(dst);
            return QFile::link(src + QStringLiteral("/") + rel, dst);
        };
        if (!link(QStringLiteral("theme/AppTheme.qml"), QStringLiteral("AppTheme.qml"))) {
            m_error = QStringLiteral("link AppTheme");
            return false;
        }
        QFile qmldir(modPath + QStringLiteral("/qmldir"));
        if (!qmldir.open(QIODevice::WriteOnly | QIODevice::Text)) {
            m_error = QStringLiteral("qmldir open");
            return false;
        }
        qmldir.write("module org.linuxcontext.app\n");
        qmldir.write("singleton AppTheme 254.0 AppTheme.qml\n");

        auto linkDir = [&](const QString& dir) -> bool {
            const QDir d(src + QLatin1Char('/') + dir);
            const auto entries = d.entryList({QStringLiteral("*.qml")}, QDir::Files, QDir::Name);
            for (const QString& entry : entries) {
                const QString rel = dir + QLatin1Char('/') + entry;
                const QString name = QFileInfo(entry).baseName();
                if (!link(rel, entry)) {
                    m_error = QStringLiteral("link ") + name;
                    return false;
                }
                qmldir.write(
                    (name + QStringLiteral(" 254.0 ") + entry + QStringLiteral("\n")).toUtf8());
            }
            return true;
        };

        if (!linkDir(QStringLiteral("components")))
            return false;
        if (!linkDir(QStringLiteral("dialogs")))
            return false;
        if (!linkDir(QStringLiteral("pages")))
            return false;
        qmldir.close();
        return true;
    }

    QTemporaryDir m_moduleRoot;
    QTemporaryDir m_dir;
    WorkspaceRepository m_repository;
    WorkspaceListModel m_workspaceModel;
    KConfig m_config;
    Settings m_settings;
    SettingsModel m_settingsModel;
    TranslationStub m_translation;
    ActivationServiceStub m_activation;
    AutomationEngineStub m_automationEngine;
    AutomationTriggersStub m_automationTriggers;
    QQmlEngine m_engine;
    QScopedPointer<QObject> m_obj;
    bool m_ok = false;
    QString m_error;
};

} // namespace

class NavigationTest final : public QObject {
    Q_OBJECT
  private Q_SLOTS:
    void navButtonExposesSelectedState() {
        NavigationFixture fx;
        QVERIFY2(fx.ok(), qPrintable(fx.error()));
        QObject* obj = nullptr;
        QString err;
        QVERIFY2(fx.create(QStringLiteral("NavButton"), &obj, &err), qPrintable(err));
        obj->setProperty("text", QStringLiteral("Visão geral"));
        obj->setProperty("selected", true);
        QCOMPARE(obj->property("selected").toBool(), true);
        obj->setProperty("compact", true);
        QCOMPARE(obj->property("compact").toBool(), true);
    }

    void appSidebarEmitsSectionRequests() {
        NavigationFixture fx;
        QVERIFY2(fx.ok(), qPrintable(fx.error()));
        QObject* obj = nullptr;
        QString err;
        QVERIFY2(fx.create(QStringLiteral("AppSidebar"), &obj, &err), qPrintable(err));
        QSignalSpy sectionSpy(obj, SIGNAL(sectionRequested(QString)));
        QVERIFY(sectionSpy.isValid());
        QMetaObject::invokeMethod(obj, "sectionRequested",
                                  Q_ARG(QString, QStringLiteral("plugins")));
        QCOMPARE(sectionSpy.count(), 1);
        QCOMPARE(sectionSpy.takeFirst().at(0).toString(), QStringLiteral("plugins"));
    }

    void emptyStateEmitsAction() {
        NavigationFixture fx;
        QVERIFY2(fx.ok(), qPrintable(fx.error()));
        QObject* obj = nullptr;
        QString err;
        QVERIFY2(fx.create(QStringLiteral("EmptyState"), &obj, &err), qPrintable(err));
        obj->setProperty("actionText", QStringLiteral("Criar"));
        QSignalSpy spy(obj, SIGNAL(actionTriggered()));
        QVERIFY(spy.isValid());
        QMetaObject::invokeMethod(obj, "actionTriggered");
        QCOMPARE(spy.count(), 1);
    }

    void appThemeTokensFollowRuntimeSettings() {
        NavigationFixture fx;
        QVERIFY2(fx.ok(), qPrintable(fx.error()));

        QQmlComponent c(fx.engine());
        c.setData(QByteArrayLiteral("import QtQuick\n"
                                    "import org.linuxcontext.app\n"
                                    "QtObject {\n"
                                    "  readonly property real scale: AppTheme.densityScale\n"
                                    "  readonly property real spacing: AppTheme.spacing\n"
                                    "  readonly property bool dark: AppTheme.dark\n"
                                    "  readonly property color surface: AppTheme.surface\n"
                                    "  readonly property color primary: AppTheme.textPrimary\n"
                                    "}\n"),
                  QUrl(QStringLiteral("inline:AppThemeDensityProbe.qml")));
        for (int i = 0; i < 500 && c.status() == QQmlComponent::Loading; ++i)
            QTest::qWait(10);
        if (c.isError())
            QFAIL(qPrintable(c.errorString()));
        QScopedPointer<QObject> obj(c.create());
        if (c.isError())
            QFAIL(qPrintable(c.errorString()));
        QVERIFY2(!obj.isNull(), "AppTheme probe component failed to create");

        fx.settingsModel()->setDensity(QStringLiteral("Comfortable"));
        QTRY_COMPARE(qRound(obj->property("scale").toDouble() * 100), 100);
        const double comfortableSpacing = obj->property("spacing").toDouble();
        QVERIFY(comfortableSpacing > 0.0);

        fx.settingsModel()->setDensity(QStringLiteral("Compact"));
        QTRY_COMPARE(qRound(obj->property("scale").toDouble() * 100), 80);
        const double compactSpacing = obj->property("spacing").toDouble();
        QVERIFY(compactSpacing > 0.0);
        QVERIFY(compactSpacing < comfortableSpacing);

        fx.settingsModel()->setTheme(QStringLiteral("Dark"));
        QTRY_VERIFY(obj->property("dark").toBool());
        QTRY_COMPARE(obj->property("surface").value<QColor>(),
                     fx.settingsModel()->backgroundColor());
        QTRY_COMPARE(obj->property("primary").value<QColor>(), fx.settingsModel()->textColor());

        fx.settingsModel()->setTheme(QStringLiteral("Light"));
        QTRY_VERIFY(!obj->property("dark").toBool());
        QTRY_COMPARE(obj->property("surface").value<QColor>(),
                     fx.settingsModel()->backgroundColor());
        QTRY_COMPARE(obj->property("primary").value<QColor>(), fx.settingsModel()->textColor());
        QCOMPARE(fx.settingsModel()->theme(), QStringLiteral("Light"));

        fx.settingsModel()->setTheme(QStringLiteral("System"));
        QTRY_COMPARE(obj->property("surface").value<QColor>(),
                     fx.settingsModel()->backgroundColor());
        QTRY_COMPARE(obj->property("primary").value<QColor>(), fx.settingsModel()->textColor());
    }

    void preferencesThemeControlStaysSynchronized() {
        NavigationFixture fx;
        QVERIFY2(fx.ok(), qPrintable(fx.error()));

        QObject* page = nullptr;
        QString err;
        QVERIFY2(fx.create(QStringLiteral("Preferences"), &page, &err), qPrintable(err));
        QObject* themeControl = findByObjectName(page, QStringLiteral("themePreference"));
        QVERIFY2(themeControl != nullptr, "theme preference control not found");
        QCOMPARE(themeControl->property("currentIndex").toInt(), 0);

        fx.settingsModel()->setTheme(QStringLiteral("Dark"));
        QTRY_COMPARE(themeControl->property("currentIndex").toInt(), 2);

        QVERIFY(QMetaObject::invokeMethod(themeControl, "activated", Q_ARG(int, 1)));
        QTRY_COMPARE(fx.settingsModel()->theme(), QStringLiteral("Light"));
        QTRY_COMPARE(themeControl->property("currentIndex").toInt(), 1);
    }

    void removingSelectedWorkspaceClearsSelection() {
        NavigationFixture fx;
        QVERIFY2(fx.ok(), qPrintable(fx.error()));
        QVERIFY(fx.workspaceModel()->createWorkspace(QStringLiteral("A"), QStringLiteral("")));
        QVERIFY(fx.workspaceModel()->createWorkspace(QStringLiteral("B"), QStringLiteral("")));
        QCOMPARE(fx.workspaceModel()->rowCount(), 2);
        const QString idA =
            fx.workspaceModel()
                ->data(fx.workspaceModel()->index(0, 0), WorkspaceListModel::WorkspaceIdRole)
                .toString();
        QVERIFY(!idA.isEmpty());

        QObject* obj = nullptr;
        QString err;
        QVERIFY2(fx.createInline(QByteArrayLiteral(R"qml(
import QtQuick
import org.linuxcontext.app
QtObject {
    id: root
    property string selectedWorkspaceId: ""
    property string activeSection: "context"
    property string activeContextSection: "launch"
    property int navigationsToContexts: 0

    property WorkspaceSelectionGuard guard: WorkspaceSelectionGuard {
        model: workspaceModel
        selectedWorkspaceId: root.selectedWorkspaceId
        onSelectionInvalidated: {
            root.selectedWorkspaceId = ""
            root.activeSection = "contexts"
            root.activeContextSection = "context-overview"
            root.navigationsToContexts += 1
        }
    }

    function workspaceExists(id) { return guard.workspaceExists(id) }
}
)qml"),
                                 &obj, &err),
                 qPrintable(err));

        obj->setProperty("selectedWorkspaceId", idA);
        QCOMPARE(obj->property("selectedWorkspaceId").toString(), idA);

        QObject* guard = qvariant_cast<QObject*>(obj->property("guard"));
        QVERIFY(guard != nullptr);
        QVariant existsResult;
        QVERIFY(QMetaObject::invokeMethod(
            guard, "workspaceExists", Q_RETURN_ARG(QVariant, existsResult), Q_ARG(QVariant, idA)));
        QVERIFY(existsResult.toBool());

        QVERIFY(fx.workspaceModel()->removeWorkspace(idA));
        QTRY_COMPARE(obj->property("selectedWorkspaceId").toString(), QString());
        QCOMPARE(obj->property("activeSection").toString(), QStringLiteral("contexts"));
        QCOMPARE(obj->property("activeContextSection").toString(),
                 QStringLiteral("context-overview"));
        QVERIFY(obj->property("navigationsToContexts").toInt() >= 1);
    }

    void backNavigationFollowsHistory() {
        NavigationFixture fx;
        QVERIFY2(fx.ok(), qPrintable(fx.error()));
        QVERIFY(fx.workspaceModel()->createWorkspace(QStringLiteral("WS"), QStringLiteral("")));
        const QString wsId =
            fx.workspaceModel()
                ->data(fx.workspaceModel()->index(0, 0), WorkspaceListModel::WorkspaceIdRole)
                .toString();
        QVERIFY(!wsId.isEmpty());

        QObject* obj = nullptr;
        QString err;
        QVERIFY2(fx.createInline(QByteArrayLiteral(R"qml(
import QtQuick
import org.linuxcontext.app
QtObject {
    property NavigationController nav: NavigationController { model: workspaceModel }
}
)qml"),
                                 &obj, &err),
                 qPrintable(err));

        QObject* nav = qvariant_cast<QObject*>(obj->property("nav"));
        QVERIFY(nav != nullptr);

        // Sequence: Overview -> Contexts -> Context(context-overview) -> Launch -> Back...
        QVERIFY(QMetaObject::invokeMethod(nav, "openSection",
                                          Q_ARG(QVariant, QStringLiteral("contexts"))));
        QCOMPARE(nav->property("activeSection").toString(), QStringLiteral("contexts"));

        QVERIFY(QMetaObject::invokeMethod(nav, "openContextSection",
                                          Q_ARG(QVariant, QStringLiteral("context-overview")),
                                          Q_ARG(QVariant, wsId)));
        QCOMPARE(nav->property("activeSection").toString(), QStringLiteral("context"));
        QCOMPARE(nav->property("activeContextSection").toString(),
                 QStringLiteral("context-overview"));
        QCOMPARE(nav->property("selectedWorkspaceId").toString(), wsId);

        QVERIFY(QMetaObject::invokeMethod(nav, "openContextSection",
                                          Q_ARG(QVariant, QStringLiteral("launch")),
                                          Q_ARG(QVariant, wsId)));
        QCOMPARE(nav->property("activeContextSection").toString(), QStringLiteral("launch"));

        // Back from Launch -> Context overview
        QVERIFY(QMetaObject::invokeMethod(nav, "goBack"));
        QCOMPARE(nav->property("activeSection").toString(), QStringLiteral("context"));
        QCOMPARE(nav->property("activeContextSection").toString(),
                 QStringLiteral("context-overview"));

        // Back from Context overview -> Contexts
        QVERIFY(QMetaObject::invokeMethod(nav, "goBack"));
        QCOMPARE(nav->property("activeSection").toString(), QStringLiteral("contexts"));

        // Back from Contexts -> Overview
        QVERIFY(QMetaObject::invokeMethod(nav, "goBack"));
        QCOMPARE(nav->property("activeSection").toString(), QStringLiteral("overview"));

        // Extra back at root stays put
        QVERIFY(QMetaObject::invokeMethod(nav, "goBack"));
        QCOMPARE(nav->property("activeSection").toString(), QStringLiteral("overview"));
    }

    void backSkipsInvalidContextHistory() {
        NavigationFixture fx;
        QVERIFY2(fx.ok(), qPrintable(fx.error()));
        QVERIFY(fx.workspaceModel()->createWorkspace(QStringLiteral("WS"), QStringLiteral("")));
        const QString wsId =
            fx.workspaceModel()
                ->data(fx.workspaceModel()->index(0, 0), WorkspaceListModel::WorkspaceIdRole)
                .toString();
        QVERIFY(!wsId.isEmpty());

        QObject* obj = nullptr;
        QString err;
        QVERIFY2(fx.createInline(QByteArrayLiteral(R"qml(
import QtQuick
import org.linuxcontext.app
QtObject {
    property NavigationController nav: NavigationController { model: workspaceModel }
}
)qml"),
                                 &obj, &err),
                 qPrintable(err));
        QObject* nav = qvariant_cast<QObject*>(obj->property("nav"));
        QVERIFY(nav != nullptr);

        QVERIFY(QMetaObject::invokeMethod(nav, "openSection",
                                          Q_ARG(QVariant, QStringLiteral("contexts"))));
        QVERIFY(QMetaObject::invokeMethod(nav, "openContextSection",
                                          Q_ARG(QVariant, QStringLiteral("context-overview")),
                                          Q_ARG(QVariant, wsId)));
        QVERIFY(QMetaObject::invokeMethod(nav, "openSection",
                                          Q_ARG(QVariant, QStringLiteral("preferences"))));
        QCOMPARE(nav->property("activeSection").toString(), QStringLiteral("preferences"));

        // Remove the workspace; history may still contain the context dest. goBack must not land on
        // it.
        QVERIFY(fx.workspaceModel()->removeWorkspace(wsId));
        QVERIFY(QMetaObject::invokeMethod(nav, "goBack"));
        const QString section = nav->property("activeSection").toString();
        QVERIFY(section == QStringLiteral("contexts") || section == QStringLiteral("overview"));
        QVERIFY(nav->property("selectedWorkspaceId").toString().isEmpty());
    }

    void selectedContextSurvivesFiltersAndClearsWhenRemoved() {
        NavigationFixture fx;
        QVERIFY2(fx.ok(), qPrintable(fx.error()));
        QVERIFY(
            fx.workspaceModel()->createWorkspace(QStringLiteral("Project"), QStringLiteral("")));
        const QString workspaceId =
            fx.workspaceModel()
                ->data(fx.workspaceModel()->index(0, 0), WorkspaceListModel::WorkspaceIdRole)
                .toString();
        QVERIFY(!workspaceId.isEmpty());
        QVERIFY(fx.workspaceModel()->updateWorkspace(workspaceId, QStringLiteral("Project"),
                                                     QString(), {}, QStringLiteral("folder-code"),
                                                     QStringLiteral("#4488AA")));

        fx.workspaceModel()->setSearchFilter(QStringLiteral("sem resultados"));
        QCOMPARE(fx.workspaceModel()->rowCount(), 0);

        QObject* sidebar = nullptr;
        QString sidebarError;
        QVERIFY2(fx.create(QStringLiteral("AppSidebar"), &sidebar, &sidebarError),
                 qPrintable(sidebarError));
        sidebar->setProperty("selectedWorkspaceId", workspaceId);
        QVariant selectedName;
        QVERIFY(QMetaObject::invokeMethod(sidebar, "selectedWorkspaceName",
                                          Q_RETURN_ARG(QVariant, selectedName)));
        QCOMPARE(selectedName.toString(), QStringLiteral("Project"));
        QVariant selectedIcon;
        QVERIFY(QMetaObject::invokeMethod(sidebar, "selectedWorkspaceIcon",
                                          Q_RETURN_ARG(QVariant, selectedIcon)));
        QCOMPARE(selectedIcon.toString(), QStringLiteral("folder-code"));

        QObject* host = nullptr;
        QString err;
        QVERIFY2(fx.createInline(QByteArrayLiteral(R"qml(
import QtQuick
import org.linuxcontext.app
Item {
    property NavigationController nav: NavigationController { model: workspaceModel }
    WorkspaceSelectionGuard {
        model: workspaceModel
        selectedWorkspaceId: nav.selectedWorkspaceId
        onSelectionInvalidated: nav.clearSelectionToContexts(false)
    }
}
)qml"),
                                 &host, &err),
                 qPrintable(err));
        QObject* nav = qvariant_cast<QObject*>(host->property("nav"));
        QVERIFY(nav != nullptr);

        QVERIFY(QMetaObject::invokeMethod(nav, "openContextSection",
                                          Q_ARG(QVariant, QStringLiteral("launch")),
                                          Q_ARG(QVariant, workspaceId)));
        QCOMPARE(nav->property("selectedWorkspaceId").toString(), workspaceId);
        QCOMPARE(nav->property("activeContextSection").toString(), QStringLiteral("launch"));

        QVERIFY(fx.workspaceModel()->archiveWorkspace(workspaceId, true));
        QCOMPARE(fx.workspaceModel()->rowCount(), 0);
        QCOMPARE(nav->property("selectedWorkspaceId").toString(), workspaceId);

        QVERIFY(fx.workspaceModel()->archiveWorkspace(workspaceId, false));
        fx.workspaceModel()->setSearchFilter(QString());
        QCOMPARE(fx.workspaceModel()->rowCount(), 1);
        QCOMPARE(nav->property("selectedWorkspaceId").toString(), workspaceId);
        QVERIFY(fx.workspaceModel()->removeWorkspace(workspaceId));
        QTRY_COMPARE(nav->property("selectedWorkspaceId").toString(), QString());
        QCOMPARE(nav->property("activeSection").toString(), QStringLiteral("contexts"));
    }

    void routeStackRestoresEditorInstanceAndResetsOnRemoval() {
        NavigationFixture fx;
        QVERIFY2(fx.ok(), qPrintable(fx.error()));
        QVERIFY(fx.workspaceModel()->createWorkspace(QStringLiteral("A"), QStringLiteral("")));
        QVERIFY(fx.workspaceModel()->createWorkspace(QStringLiteral("B"), QStringLiteral("")));
        QVERIFY(fx.workspaceModel()->createWorkspace(QStringLiteral("C"), QStringLiteral("")));
        const QString workspaceA =
            fx.workspaceModel()
                ->data(fx.workspaceModel()->index(0, 0), WorkspaceListModel::WorkspaceIdRole)
                .toString();
        const QString workspaceB =
            fx.workspaceModel()
                ->data(fx.workspaceModel()->index(1, 0), WorkspaceListModel::WorkspaceIdRole)
                .toString();
        const QString workspaceC =
            fx.workspaceModel()
                ->data(fx.workspaceModel()->index(2, 0), WorkspaceListModel::WorkspaceIdRole)
                .toString();
        QVERIFY(!workspaceA.isEmpty());
        QVERIFY(!workspaceB.isEmpty());
        QVERIFY(!workspaceC.isEmpty());

        QObject* host = nullptr;
        QString err;
        QVERIFY2(fx.createInline(QByteArrayLiteral(R"qml(
import QtQuick
import org.linuxcontext.app
Item {
    id: root
    width: 900
    height: 700
    property alias navigationController: nav
    property alias navigationStack: stack
    property alias routeDescriptors: stack.routeDescriptors

    NavigationController {
        id: nav
        model: workspaceModel
    }

    WorkspaceSelectionGuard {
        model: workspaceModel
        selectedWorkspaceId: nav.selectedWorkspaceId
        onSelectionInvalidated: nav.clearSelectionToContexts(false)
    }

    NavigationStackController {
        id: stack
        anchors.fill: parent
        navigationController: nav
        initialPage: overviewRoute
        initialRoute: ({ section: "overview", contextSection: "context-overview", workspaceId: "" })
        routeResolver: function(section, contextSection) {
            if (section === "context" && contextSection === "launch")
                return launchRoute
            if (section === "preferences")
                return preferencesRoute
            if (section === "contexts")
                return contextsRoute
            return overviewRoute
        }
    }

    Component {
        id: overviewRoute
        Item { objectName: "overview-route" }
    }
    Component {
        id: launchRoute
        LaunchActionsPage {
            objectName: "launch-route"
            workspaceId: nav.selectedWorkspaceId
            onNavigateBackRequested: nav.goBack()
        }
    }
    Component {
        id: preferencesRoute
        Item { objectName: "preferences-route" }
    }
    Component {
        id: contextsRoute
        Item { objectName: "contexts-route" }
    }
}
)qml"),
                                 &host, &err),
                 qPrintable(err));

        auto* hostItem = qobject_cast<QQuickItem*>(host);
        QVERIFY(hostItem != nullptr);
        QQuickWindow window;
        window.resize(900, 700);
        hostItem->setParentItem(window.contentItem());
        hostItem->setSize(QSizeF(window.size()));
        window.show();
        QCoreApplication::processEvents();

        QObject* nav = qvariant_cast<QObject*>(host->property("navigationController"));
        QObject* router = qvariant_cast<QObject*>(host->property("navigationStack"));
        QObject* stack =
            findByProperty(router, QStringLiteral("objectName"), QStringLiteral("navigationStack"));
        QVERIFY(nav != nullptr);
        QVERIFY(router != nullptr);
        QVERIFY(stack != nullptr);
        QSignalSpy routeSpy(nav, SIGNAL(applied(QString, QString, QString, QString)));
        QVERIFY(routeSpy.isValid());
        auto currentItem = [stack]() {
            return qvariant_cast<QObject*>(stack->property("currentItem"));
        };

        QVERIFY(QMetaObject::invokeMethod(nav, "openContextSection",
                                          Q_ARG(QVariant, QStringLiteral("launch")),
                                          Q_ARG(QVariant, workspaceA)));
        QTRY_COMPARE(stack->property("depth").toInt(), 2);
        QTRY_VERIFY(!stack->property("busy").toBool());
        QObject* editorA = currentItem();
        QVERIFY(editorA != nullptr);
        QCOMPARE(editorA->property("workspaceId").toString(), workspaceA);
        QObject* unsavedField =
            findByProperty(editorA, QStringLiteral("placeholderText"),
                           QStringLiteral("ID .desktop, ex.: org.kde.kate.desktop"));
        QVERIFY2(unsavedField != nullptr, "launch editor application field not found");
        unsavedField->setProperty("text", QStringLiteral("unsaved application value"));

        QVERIFY(QMetaObject::invokeMethod(nav, "openContextSection",
                                          Q_ARG(QVariant, QStringLiteral("launch")),
                                          Q_ARG(QVariant, workspaceB)));
        QTRY_COMPARE(stack->property("depth").toInt(), 3);
        QTRY_VERIFY(!stack->property("busy").toBool());
        QObject* editorB = currentItem();
        QVERIFY(editorB != nullptr);
        QVERIFY(editorB != editorA);
        QCOMPARE(editorB->property("workspaceId").toString(), workspaceB);

        QVERIFY(QMetaObject::invokeMethod(nav, "goBack"));
        QTRY_VERIFY(currentItem() == editorA);
        QTRY_VERIFY(!stack->property("busy").toBool());
        QCOMPARE(nav->property("selectedWorkspaceId").toString(), workspaceA);
        QCOMPARE(unsavedField->property("text").toString(),
                 QStringLiteral("unsaved application value"));

        QVERIFY(QMetaObject::invokeMethod(nav, "openContextSection",
                                          Q_ARG(QVariant, QStringLiteral("launch")),
                                          Q_ARG(QVariant, workspaceB)));
        QTRY_COMPARE(stack->property("depth").toInt(), 3);
        QTRY_VERIFY(!stack->property("busy").toBool());
        QObject* secondEditorB = currentItem();
        QVERIFY(secondEditorB != nullptr);
        QCOMPARE(secondEditorB->property("workspaceId").toString(), workspaceB);
        QVERIFY(QMetaObject::invokeMethod(nav, "openContextSection",
                                          Q_ARG(QVariant, QStringLiteral("launch")),
                                          Q_ARG(QVariant, workspaceC)));
        QTRY_COMPARE(stack->property("depth").toInt(), 4);
        QTRY_VERIFY(!stack->property("busy").toBool());
        QObject* editorC = currentItem();
        QVERIFY(editorC != nullptr);
        QCOMPARE(editorC->property("workspaceId").toString(), workspaceC);

        const QPointer<QObject> removedEditorB(secondEditorB);
        const QPointer<QObject> removedEditorC(editorC);
        QVERIFY(fx.workspaceModel()->removeWorkspace(workspaceB));
        QCOMPARE(nav->property("selectedWorkspaceId").toString(), workspaceC);
        QCOMPARE(stack->property("depth").toInt(), 4);
        QVERIFY(QMetaObject::invokeMethod(nav, "goBack"));
        QTRY_VERIFY(currentItem() == editorA);
        QCOMPARE(nav->property("selectedWorkspaceId").toString(), workspaceA);
        QCOMPARE(unsavedField->property("text").toString(),
                 QStringLiteral("unsaved application value"));
        QTRY_COMPARE(stack->property("depth").toInt(), 2);
        QTRY_VERIFY(!stack->property("busy").toBool());
        const QVariantList restoredRoutes = host->property("routeDescriptors").toList();
        QCOMPARE(restoredRoutes.size(), 2);
        QCOMPARE(restoredRoutes.at(1).toMap().value(QStringLiteral("workspaceId")).toString(),
                 workspaceA);
        QTRY_VERIFY(removedEditorB.isNull());
        QTRY_VERIFY(removedEditorC.isNull());

        QVERIFY(QMetaObject::invokeMethod(nav, "openSection",
                                          Q_ARG(QVariant, QStringLiteral("preferences"))));
        QTRY_COMPARE(stack->property("depth").toInt(), 3);
        QCOMPARE(currentItem()->objectName(), QStringLiteral("preferences-route"));
        QVERIFY(QMetaObject::invokeMethod(nav, "goBack"));
        QTRY_VERIFY(currentItem() == editorA);
        QCOMPARE(unsavedField->property("text").toString(),
                 QStringLiteral("unsaved application value"));

        const QPointer<QObject> oldEditor(editorA);
        QVERIFY(fx.workspaceModel()->removeWorkspace(workspaceA));
        QTRY_COMPARE(nav->property("activeSection").toString(), QStringLiteral("contexts"));
        QTRY_COMPARE(nav->property("selectedWorkspaceId").toString(), QString());
        QTRY_COMPARE(stack->property("depth").toInt(), 1);
        QTRY_VERIFY(currentItem() != nullptr);
        QCOMPARE(currentItem()->objectName(), QStringLiteral("contexts-route"));
        QTRY_VERIFY(oldEditor.isNull());
        QCOMPARE(host->property("routeDescriptors").toList().size(), 1);
        QCOMPARE(host->property("routeDescriptors").toList().size(),
                 stack->property("depth").toInt());

        QCOMPARE(routeSpy.size(), 9);
        QCOMPARE(routeSpy.at(0).at(3).toString(), QStringLiteral("push"));
        QCOMPARE(routeSpy.at(1).at(3).toString(), QStringLiteral("push"));
        QCOMPARE(routeSpy.at(2).at(3).toString(), QStringLiteral("pop"));
        QCOMPARE(routeSpy.at(3).at(3).toString(), QStringLiteral("push"));
        QCOMPARE(routeSpy.at(4).at(3).toString(), QStringLiteral("push"));
        QCOMPARE(routeSpy.at(5).at(3).toString(), QStringLiteral("pop"));
        QCOMPARE(routeSpy.at(6).at(3).toString(), QStringLiteral("push"));
        QCOMPARE(routeSpy.at(7).at(3).toString(), QStringLiteral("pop"));
        QCOMPARE(routeSpy.at(8).at(3).toString(), QStringLiteral("reset"));
    }

    void backWithEmptyHistoryDoesNotPush() {
        NavigationFixture fx;
        QVERIFY2(fx.ok(), qPrintable(fx.error()));
        QObject* obj = nullptr;
        QString err;
        QVERIFY2(fx.createInline(QByteArrayLiteral(R"qml(
import QtQuick
import org.linuxcontext.app
QtObject {
    property NavigationController nav: NavigationController { model: workspaceModel }
}
)qml"),
                                 &obj, &err),
                 qPrintable(err));
        QObject* nav = qvariant_cast<QObject*>(obj->property("nav"));
        QVERIFY(nav != nullptr);

        // No history: goBack from contexts should go to overview without creating a back entry.
        nav->setProperty("activeSection", QStringLiteral("contexts"));
        QVERIFY(QMetaObject::invokeMethod(nav, "goBack"));
        QCOMPARE(nav->property("activeSection").toString(), QStringLiteral("overview"));

        QObject* hist = qvariant_cast<QObject*>(nav->property("navHistory"));
        QVERIFY(hist != nullptr);
        QCOMPARE(hist->property("entries").toList().size(), 0);

        // Going back again at overview stays put, still no history.
        QVERIFY(QMetaObject::invokeMethod(nav, "goBack"));
        QCOMPARE(nav->property("activeSection").toString(), QStringLiteral("overview"));
        QCOMPARE(hist->property("entries").toList().size(), 0);
    }

    void navigationHistorySkipsDuplicatesAndLoops() {
        NavigationFixture fx;
        QVERIFY2(fx.ok(), qPrintable(fx.error()));
        QObject* obj = nullptr;
        QString err;
        QVERIFY2(fx.createInline(QByteArrayLiteral(R"qml(
import QtQuick
import org.linuxcontext.app
QtObject {
    property NavigationHistory navHistory: NavigationHistory {}
    function dest(s, cs, ws) { return { section: s, contextSection: cs, workspaceId: ws } }
}
)qml"),
                                 &obj, &err),
                 qPrintable(err));

        QObject* hist = qvariant_cast<QObject*>(obj->property("navHistory"));
        QVERIFY(hist != nullptr);

        auto push = [&](const QString& s, const QString& cs, const QString& ws) -> bool {
            QVariant ok;
            const QVariant entry = QVariantMap{{QStringLiteral("section"), s},
                                               {QStringLiteral("contextSection"), cs},
                                               {QStringLiteral("workspaceId"), ws}};
            if (!QMetaObject::invokeMethod(hist, "push", Q_RETURN_ARG(QVariant, ok),
                                           Q_ARG(QVariant, entry)))
                return false;
            return ok.toBool();
        };

        QVERIFY(push(QStringLiteral("overview"), QStringLiteral("context-overview"), QString()));
        QVERIFY(!push(QStringLiteral("overview"), QStringLiteral("context-overview"),
                      QString())); // duplicate
        QVERIFY(push(QStringLiteral("contexts"), QStringLiteral("context-overview"), QString()));

        QVariant prev;
        QVERIFY(QMetaObject::invokeMethod(hist, "pop", Q_RETURN_ARG(QVariant, prev)));
        const auto prevMap = prev.toMap();
        QCOMPARE(prevMap.value(QStringLiteral("section")).toString(), QStringLiteral("contexts"));

        // After popping contexts, top is overview; pushing overview again is a duplicate.
        QVERIFY(!push(QStringLiteral("overview"), QStringLiteral("context-overview"), QString()));
    }

    void contextsGridTogglePersistsViewMode() {
        NavigationFixture fx;
        QVERIFY2(fx.ok(), qPrintable(fx.error()));
        fx.settingsModel()->setViewMode(QStringLiteral("Grid"));

        QObject* page = nullptr;
        QString err;
        QVERIFY2(fx.create(QStringLiteral("ContextsPage"), &page, &err), qPrintable(err));
        QCOMPARE(page->property("gridView").toBool(), true);

        QObject* toggle = findByText(page, QStringLiteral("Lista"));
        QVERIFY2(toggle != nullptr, "grid toggle button not found");

        QMetaObject::invokeMethod(toggle, "clicked");
        QTRY_COMPARE(fx.settingsModel()->viewMode(), QStringLiteral("List"));
        QTRY_COMPARE(page->property("gridView").toBool(), false);

        QObject* toggleList = findByText(page, QStringLiteral("Grelha"));
        QVERIFY2(toggleList != nullptr, "list toggle button not found");
        QMetaObject::invokeMethod(toggleList, "clicked");
        QTRY_COMPARE(fx.settingsModel()->viewMode(), QStringLiteral("Grid"));
        QTRY_COMPARE(page->property("gridView").toBool(), true);
    }

    void contextsEmptyStateReflectsLocalFilters() {
        NavigationFixture fx;
        QVERIFY2(fx.ok(), qPrintable(fx.error()));
        QVERIFY(fx.workspaceModel()->createWorkspace(QStringLiteral("A"), QStringLiteral("")));
        QVERIFY(fx.workspaceModel()->createWorkspace(QStringLiteral("B"), QStringLiteral("")));

        QObject* page = nullptr;
        QString err;
        QVERIFY2(fx.create(QStringLiteral("ContextsPage"), &page, &err), qPrintable(err));
        QCOMPARE(fx.workspaceModel()->rowCount(), 2);

        page->setProperty("favoritesOnly", true);
        QTRY_VERIFY(findByText(page, QStringLiteral("Limpar filtros")) != nullptr);
        QVERIFY(findByText(page, QStringLiteral("Ainda não existem contextos")) == nullptr);
        QVERIFY(findByText(page, QStringLiteral("Não existem contextos favoritos.")) != nullptr ||
                findByText(page, QStringLiteral("Nenhum contexto corresponde aos filtros.")) !=
                    nullptr);

        QObject* clear = findByText(page, QStringLiteral("Limpar filtros"));
        QVERIFY2(clear != nullptr, "clear filters action not found");
        QMetaObject::invokeMethod(clear, "actionTriggered");
        QTRY_COMPARE(page->property("favoritesOnly").toBool(), false);
    }

    void overviewShowsNoFavoritesState() {
        NavigationFixture fx;
        QVERIFY2(fx.ok(), qPrintable(fx.error()));
        QVERIFY(fx.workspaceModel()->createWorkspace(QStringLiteral("A"), QStringLiteral("")));

        QObject* page = nullptr;
        QString err;
        QVERIFY2(fx.create(QStringLiteral("OverviewPage"), &page, &err), qPrintable(err));

        QTRY_VERIFY(findByText(page, QStringLiteral("Ainda não tens favoritos visíveis")) !=
                    nullptr);
        QObject* action = findByText(page, QStringLiteral("Ver contextos"));
        QVERIFY2(action != nullptr, "open contexts action not found");
    }

    void contextEditorsIsolateWorkspaceInContextMode() {
        NavigationFixture fx;
        QVERIFY2(fx.ok(), qPrintable(fx.error()));
        QVERIFY(fx.workspaceModel()->createWorkspace(QStringLiteral("Ctx"), QStringLiteral("")));
        const QString wsId =
            fx.workspaceModel()
                ->data(fx.workspaceModel()->index(0, 0), WorkspaceListModel::WorkspaceIdRole)
                .toString();
        QVERIFY(!wsId.isEmpty());
        fx.workspaceModel()->setSearchFilter(QStringLiteral("sem resultados"));
        QCOMPARE(fx.workspaceModel()->rowCount(), 0);

        {
            QObject* editor = nullptr;
            QString err;
            QVERIFY2(fx.create(QStringLiteral("LaunchEditor"), &editor, &err), qPrintable(err));
            editor->setProperty("workspaceId", wsId);
            QTRY_COMPARE(editor->property("contextMode").toBool(), true);
            QCOMPARE(editor->property("hasUsableContext").toBool(), true);
            QVariant workspaceName;
            QVERIFY(QMetaObject::invokeMethod(editor, "workspaceName",
                                              Q_RETURN_ARG(QVariant, workspaceName)));
            QCOMPARE(workspaceName.toString(), QStringLiteral("Ctx"));
            QObject* combo =
                findByProperty(editor, QStringLiteral("valueRole"), QStringLiteral("workspaceId"));
            QVERIFY2(combo != nullptr, "workspace ComboBox not found in LaunchEditor");
            QCOMPARE(combo->property("visible").toBool(), false);
            QVariant selected;
            QVERIFY(QMetaObject::invokeMethod(editor, "selectedWorkspaceId",
                                              Q_RETURN_ARG(QVariant, selected)));
            QCOMPARE(selected.toString(), wsId);
            QObject* addAction = findByText(editor, QStringLiteral("Adicionar acção"));
            QVERIFY2(addAction != nullptr, "launch action button not found");
            QCOMPARE(addAction->property("enabled").toBool(), true);
        }
        {
            QObject* editor = nullptr;
            QString err;
            QVERIFY2(fx.create(QStringLiteral("AutomationEditor"), &editor, &err), qPrintable(err));
            editor->setProperty("workspaceId", wsId);
            QTRY_COMPARE(editor->property("contextMode").toBool(), true);
            QCOMPARE(editor->property("hasUsableContext").toBool(), true);
            QVariant workspaceName;
            QVERIFY(QMetaObject::invokeMethod(editor, "workspaceName",
                                              Q_RETURN_ARG(QVariant, workspaceName)));
            QCOMPARE(workspaceName.toString(), QStringLiteral("Ctx"));
            QObject* combo =
                findByProperty(editor, QStringLiteral("valueRole"), QStringLiteral("workspaceId"));
            QVERIFY2(combo != nullptr, "workspace ComboBox not found in AutomationEditor");
            QCOMPARE(combo->property("visible").toBool(), false);
            QVariant selected;
            QVERIFY(QMetaObject::invokeMethod(editor, "selectedWorkspaceId",
                                              Q_RETURN_ARG(QVariant, selected)));
            QCOMPARE(selected.toString(), wsId);
            QObject* addAction = findByText(editor, QStringLiteral("Adicionar acção"));
            QVERIFY2(addAction != nullptr, "automation action button not found");
            QCOMPARE(addAction->property("enabled").toBool(), true);
        }
    }

    void keyControlsExposeAccessibleNamesAndFocus() {
        NavigationFixture fx;
        QVERIFY2(fx.ok(), qPrintable(fx.error()));

        QObject* obj = nullptr;
        QString err;
        QVERIFY2(fx.createInline(QByteArrayLiteral(R"qml(
import QtQuick
import QtQuick.Controls as Controls
import org.linuxcontext.app
Item {
    width: 800; height: 600
    NavButton {
        id: nav
        text: "Visão geral"
        icon.name: "go-home"
    }
    SearchField {
        id: search
        anchors.top: nav.bottom
        width: 300
        placeholderText: "Pesquisar contextos..."
    }
    property alias navBtn: nav
    property alias searchField: search
    property string navAccessibleName: nav.Accessible.name
    property bool navFocus: nav.activeFocusOnTab
    property string searchAccessibleName: search.Accessible.name
}
)qml"),
                                 &obj, &err),
                 qPrintable(err));

        QCOMPARE(obj->property("navAccessibleName").toString(), QStringLiteral("Visão geral"));
        QCOMPARE(obj->property("navFocus").toBool(), true);
        QVERIFY(!obj->property("searchAccessibleName").toString().isEmpty());

        // AppSidebar nav buttons should be focusable and named.
        QObject* sidebar = nullptr;
        QVERIFY2(fx.create(QStringLiteral("AppSidebar"), &sidebar, &err), qPrintable(err));
        QObject* contextsBtn = findByText(sidebar, QStringLiteral("Contextos"));
        QVERIFY2(contextsBtn != nullptr, "Contexts nav button not found");
        QCOMPARE(contextsBtn->property("activeFocusOnTab").toBool(), true);

        // ContextsPage filter controls should be accessible and focusable.
        QVERIFY(fx.workspaceModel()->createWorkspace(QStringLiteral("A"), QStringLiteral("")));
        QObject* page = nullptr;
        QVERIFY2(fx.create(QStringLiteral("ContextsPage"), &page, &err), qPrintable(err));
        QObject* fav = findByText(page, QStringLiteral("Favoritos"));
        QVERIFY2(fav != nullptr, "Favoritos filter not found");
        QCOMPARE(fav->property("activeFocusOnTab").toBool(), true);
        QObject* archived = findByText(page, QStringLiteral("Arquivados"));
        QVERIFY2(archived != nullptr, "Arquivados filter not found");
        QCOMPARE(archived->property("activeFocusOnTab").toBool(), true);
        QObject* newCtx = findByText(page, QStringLiteral("Novo contexto"));
        QVERIFY2(newCtx != nullptr, "Novo contexto button not found");
        QCOMPARE(newCtx->property("activeFocusOnTab").toBool(), true);
    }

    void contextsQuickActionsMenuOpensRemoveDialogAndRemoves() {
        NavigationFixture fx;
        QVERIFY2(fx.ok(), qPrintable(fx.error()));
        QVERIFY(
            fx.workspaceModel()->createWorkspace(QStringLiteral("Trabalho"), QStringLiteral("")));
        const QString wsId =
            fx.workspaceModel()
                ->data(fx.workspaceModel()->index(0, 0), WorkspaceListModel::WorkspaceIdRole)
                .toString();

        QObject* page = nullptr;
        QString err;
        QVERIFY2(fx.create(QStringLiteral("ContextsPage"), &page, &err), qPrintable(err));
        auto* pageItem = qobject_cast<QQuickItem*>(page);
        QVERIFY(pageItem != nullptr);
        QQuickWindow window;
        window.resize(900, 700);
        pageItem->setParentItem(window.contentItem());
        pageItem->setSize(QSizeF(window.size()));
        window.show();
        QCoreApplication::processEvents();

        QObject* card = findByObjectName(page, QStringLiteral("contextCard"));
        QVERIFY2(card != nullptr, "context card not found");
        QCOMPARE(card->property("name").toString(), QStringLiteral("Trabalho"));
        QCOMPARE(card->property("workspaceId").toString(), wsId);

        QObject* menu = findByProperty(card, QStringLiteral("count"), 14);
        QVERIFY2(menu != nullptr, "quick actions menu not found");
        QStringList expectedTexts;
        expectedTexts << QStringLiteral("Abrir contexto") << QStringLiteral("Activar contexto")
                      << QStringLiteral("Capturar janelas") << QStringLiteral("Repor janelas")
                      << QStringLiteral("Adicionar aos favoritos") << QStringLiteral("Duplicar")
                      << QStringLiteral("Arquivar") << QStringLiteral("Subir")
                      << QStringLiteral("Descer") << QStringLiteral("Editar")
                      << QStringLiteral("Exportar") << QStringLiteral("Pré-visualizar acções")
                      << QStringLiteral("Editar disposição") << QStringLiteral("Remover");
        for (const QString& text : expectedTexts) {
            const QString message = QStringLiteral("menu item not found: %1").arg(text);
            QVERIFY2(findByText(card, text) != nullptr, qPrintable(message));
        }

        QObject* menuButton = findByText(card, QStringLiteral("Acções rápidas"));
        QVERIFY2(menuButton != nullptr, "quick actions button not found");
        QCOMPARE(menu->property("visible").toBool(), false);
        QMetaObject::invokeMethod(menuButton, "clicked");
        QTRY_COMPARE(menu->property("visible").toBool(), true);
        QMetaObject::invokeMethod(menu, "close");
        QTRY_COMPARE(menu->property("visible").toBool(), false);

        QObject* removeItem = findByText(card, QStringLiteral("Remover"));
        QVERIFY2(removeItem != nullptr, "remove menu item not found");
        QMetaObject::invokeMethod(removeItem, "triggered");
        QObject* removeDialog =
            findByProperty(page, QStringLiteral("workspaceName"), QStringLiteral("Trabalho"));
        QTRY_VERIFY(removeDialog != nullptr);
        QTRY_COMPARE(removeDialog->property("visible").toBool(), true);
        QCOMPARE(removeDialog->property("workspaceId").toString(), wsId);

        // Cancel keeps the context; the confirmation removes it and closes the dialog.
        QObject* cancel = findByText(removeDialog, QStringLiteral("Cancelar"));
        QVERIFY2(cancel != nullptr, "cancel button not found");
        QMetaObject::invokeMethod(cancel, "clicked");
        QTRY_COMPARE(removeDialog->property("visible").toBool(), false);
        QCOMPARE(fx.workspaceModel()->rowCount(), 1);

        QVERIFY(QMetaObject::invokeMethod(removeDialog, "openFor", Q_ARG(QVariant, QVariant(wsId)),
                                          Q_ARG(QVariant, QVariant(QStringLiteral("Trabalho")))));
        QTRY_COMPARE(removeDialog->property("visible").toBool(), true);
        QObject* confirm = findByText(removeDialog, QStringLiteral("Remover"));
        QVERIFY2(confirm != nullptr, "remove button not found");
        QMetaObject::invokeMethod(confirm, "clicked");
        QTRY_COMPARE(fx.workspaceModel()->rowCount(), 0);
        QTRY_COMPARE(removeDialog->property("visible").toBool(), false);
    }

    void contextEditorDialogCreatesAndRejectsInvalidColor() {
        NavigationFixture fx;
        QVERIFY2(fx.ok(), qPrintable(fx.error()));
        QVERIFY(fx.workspaceModel()->createWorkspace(QStringLiteral("Orig"), QStringLiteral("")));
        const QString wsId =
            fx.workspaceModel()
                ->data(fx.workspaceModel()->index(0, 0), WorkspaceListModel::WorkspaceIdRole)
                .toString();

        QObject* page = nullptr;
        QString err;
        QVERIFY2(fx.create(QStringLiteral("ContextsPage"), &page, &err), qPrintable(err));
        auto* pageItem = qobject_cast<QQuickItem*>(page);
        QVERIFY(pageItem != nullptr);
        QQuickWindow window;
        window.resize(900, 700);
        pageItem->setParentItem(window.contentItem());
        pageItem->setSize(QSizeF(window.size()));
        window.show();
        QCoreApplication::processEvents();

        // Create through the page's own button and dialog.
        QObject* newContext = findByText(page, QStringLiteral("Novo contexto"));
        QVERIFY2(newContext != nullptr, "new context button not found");
        QMetaObject::invokeMethod(newContext, "clicked");
        QObject* createDialog = findByProperty(page, QStringLiteral("editing"), false);
        QTRY_VERIFY(createDialog != nullptr);
        QTRY_COMPARE(createDialog->property("visible").toBool(), true);
        QObject* nameField = findByProperty(createDialog, QStringLiteral("placeholderText"),
                                            QStringLiteral("Ex.: Desenvolvimento"));
        QVERIFY2(nameField != nullptr, "context name field not found");
        nameField->setProperty("text", QStringLiteral("Novo"));
        QObject* create = findByText(createDialog, QStringLiteral("Criar"));
        QVERIFY2(create != nullptr, "create button not found");
        QTRY_COMPARE(create->property("enabled").toBool(), true);
        QMetaObject::invokeMethod(create, "clicked");
        QTRY_COMPARE(fx.workspaceModel()->rowCount(), 2);
        QTRY_COMPARE(createDialog->property("visible").toBool(), false);

        // Edit through the card menu; an invalid colour is rejected by the C++ model and
        // the dialog stays open showing the model error.
        QObject* card = findByObjectName(page, QStringLiteral("contextCard"));
        QVERIFY2(card != nullptr, "context card not found");
        QObject* editItem = findByText(card, QStringLiteral("Editar"));
        QVERIFY2(editItem != nullptr, "edit menu item not found");
        QMetaObject::invokeMethod(editItem, "triggered");
        QObject* editDialog = findByProperty(page, QStringLiteral("editing"), true);
        QTRY_VERIFY(editDialog != nullptr);
        QTRY_COMPARE(editDialog->property("visible").toBool(), true);
        QCOMPARE(editDialog->property("workspaceId").toString(), wsId);

        QObject* colorField = findByProperty(editDialog, QStringLiteral("placeholderText"),
                                             QStringLiteral("Ex.: #3daee9"));
        QVERIFY2(colorField != nullptr, "accent colour field not found");
        colorField->setProperty("text", QStringLiteral("zzz"));
        QObject* save = findByText(editDialog, QStringLiteral("Guardar"));
        QVERIFY2(save != nullptr, "save button not found");
        QMetaObject::invokeMethod(save, "clicked");
        QTRY_VERIFY(!fx.workspaceModel()->errorMessage().isEmpty());
        QTRY_COMPARE(editDialog->property("visible").toBool(), true);
        QCOMPARE(fx.workspaceModel()->rowCount(), 2);
        QObject* errorLabel = findByText(editDialog, fx.workspaceModel()->errorMessage());
        QVERIFY2(errorLabel != nullptr, "dialog error label not found");
        QCOMPARE(errorLabel->property("visible").toBool(), true);

        colorField->setProperty("text", QStringLiteral("#3daee9"));
        QMetaObject::invokeMethod(save, "clicked");
        QTRY_COMPARE(editDialog->property("visible").toBool(), false);
        QCOMPARE(fx.workspaceModel()
                     ->workspaceInfo(wsId)
                     .value(QStringLiteral("accentColor"))
                     .toString(),
                 QStringLiteral("#3daee9"));
    }

  private:
    static QObject* findByObjectName(QObject* root, const QString& objectName) {
        if (root == nullptr)
            return nullptr;
        if (root->objectName() == objectName)
            return root;
        if (auto* item = qobject_cast<QQuickItem*>(root)) {
            for (QQuickItem* child : item->childItems()) {
                if (QObject* found = findByObjectName(child, objectName))
                    return found;
            }
        }
        const auto children = root->children();
        for (QObject* child : children) {
            if (QObject* found = findByObjectName(child, objectName))
                return found;
        }
        return nullptr;
    }

    static QObject* findByText(QObject* root, const QString& text) {
        if (root == nullptr)
            return nullptr;
        const QVariant v = root->property("text");
        if (v.isValid() && v.toString() == text)
            return root;
        const QVariant actionText = root->property("actionText");
        if (actionText.isValid() && actionText.toString() == text)
            return root;
        if (auto* item = qobject_cast<QQuickItem*>(root)) {
            for (QQuickItem* child : item->childItems()) {
                if (QObject* found = findByText(child, text))
                    return found;
            }
        }
        const auto children = root->children();
        for (QObject* child : children) {
            if (QObject* found = findByText(child, text))
                return found;
        }
        return nullptr;
    }

    static QObject* findByProperty(QObject* root, const QString& name, const QVariant& value) {
        if (root == nullptr)
            return nullptr;
        const QVariant v = root->property(name.toUtf8().constData());
        if (v.isValid() && v == value)
            return root;
        if (auto* item = qobject_cast<QQuickItem*>(root)) {
            for (QQuickItem* child : item->childItems()) {
                if (QObject* found = findByProperty(child, name, value))
                    return found;
            }
        }
        const auto children = root->children();
        for (QObject* child : children) {
            if (QObject* found = findByProperty(child, name, value))
                return found;
        }
        return nullptr;
    }
};

QTEST_MAIN(NavigationTest)
#include "tst_navigation.moc"
