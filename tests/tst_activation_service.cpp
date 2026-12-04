#include "application/activation_service.h"
#include "application/window_matcher.h"
#include "application/workspace_serializer.h"
#include "domain/ports/application_launcher.h"
#include "domain/ports/window_manager_backend.h"
#include "domain/window_identity.h"
#include "infrastructure/database.h"
#include "infrastructure/desktop_environment.h"
#include "infrastructure/process_launcher.h"
#include "infrastructure/window_protocol.h"
#include "infrastructure/workspace_repository.h"
#include "infrastructure/xdg_desktop_entry.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRect>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>
#include <functional>
#include <optional>

namespace {

class FakeLauncher final : public ApplicationLauncher {
  public:
    void launch(const LaunchEntry& entry, std::function<void(LaunchResult)> callback) override {
        ++launchCount;
        lastEntry = entry;
        if (!scripted.isEmpty()) {
            const LaunchResult result = scripted.takeFirst();
            QTimer::singleShot(0, [callback, result] { callback(result); });
            return;
        }
        pending = std::move(callback);
    }

    void cancel() override {
        if (!pending) {
            return;
        }
        const auto callback = pending;
        pending = {};
        callback({LaunchStatus::Cancelled, QStringLiteral("cancelada")});
    }

    int launchCount = 0;
    LaunchEntry lastEntry;
    QList<LaunchResult> scripted;
    std::function<void(LaunchResult)> pending;
};

class FakeWindowBackend final : public WindowManagerBackend {
  public:
    [[nodiscard]] QString backendId() const override {
        return QStringLiteral("fake-backend");
    }

    [[nodiscard]] QSet<Capability> capabilities() const override {
        return m_capabilities;
    }

    void initialize(std::function<void(CapabilityStatus)> callback) override {
        ++initializeCount;
        m_callback = std::move(callback);
    }

    void listWindows(std::function<void(BackendResult)> callback) override {
        ++listCount;
        listCallback = std::move(callback);
    }
    void listDisplays(std::function<void(BackendResult)> callback) override {
        ++displayListCount;
        displayCallback = std::move(callback);
    }
    void captureLayout(std::function<void(BackendResult)> callback) override {
        ++captureCount;
        captureCallback = std::move(callback);
    }
    void restoreLayout(const WindowLayout& value,
                       std::function<void(BackendResult)> callback) override {
        ++restoreCount;
        restoredLayout = value;
        restoreCallback = std::move(callback);
    }
    void subscribeWindowEvents(std::function<void(WindowInfo, bool)> callback) override {
        eventCallback = std::move(callback);
    }

    void deliverList(const QList<WindowInfo>& windows,
                     CapabilityStatus status = CapabilityStatus::Supported,
                     const QString& message = {}) {
        if (listCallback) {
            listCallback({status, message, windows});
        }
    }
    void emitAdded(const WindowInfo& info) {
        if (eventCallback) {
            eventCallback(info, true);
        }
    }
    void emitRemoved(const QString& id) {
        if (eventCallback) {
            WindowInfo info;
            info.id = id;
            eventCallback(info, false);
        }
    }

    void completeCapture(BackendResult result) {
        if (captureCallback) {
            captureCallback(result);
        }
    }
    void deliverDisplays(const BackendResult& result) {
        if (displayCallback) {
            displayCallback(result);
        }
    }
    void completeRestore(BackendResult result) {
        if (restoreCallback) {
            restoreCallback(result);
        }
    }

    [[nodiscard]] QString lastError() const override {
        return QStringLiteral("motivo de teste");
    }

    void complete(CapabilityStatus status) {
        if (m_callback) {
            m_callback(status);
        }
    }

    QSet<Capability> m_capabilities;
    std::function<void(CapabilityStatus)> m_callback;
    std::function<void(BackendResult)> listCallback;
    std::function<void(BackendResult)> displayCallback;
    std::function<void(BackendResult)> captureCallback;
    std::function<void(BackendResult)> restoreCallback;
    std::function<void(WindowInfo, bool)> eventCallback;
    WindowLayout restoredLayout;
    int initializeCount = 0;
    int listCount = 0;
    int displayListCount = 0;
    int captureCount = 0;
    int restoreCount = 0;
};

// Isola a pesquisa de ficheiros .desktop da máquina do utilizador.
class ScopedXdg final {
  public:
    explicit ScopedXdg(const QTemporaryDir& directory) {
        oldDataHome = qgetenv("XDG_DATA_HOME");
        oldDataDirs = qgetenv("XDG_DATA_DIRS");
        applicationsPath = QDir(directory.path()).filePath(QStringLiteral("data/applications"));
        QVERIFY(QDir().mkpath(applicationsPath));
        qputenv("XDG_DATA_HOME", QDir(directory.path()).filePath(QStringLiteral("data")).toUtf8());
        qputenv("XDG_DATA_DIRS",
                QDir(directory.path()).filePath(QStringLiteral("empty-dirs")).toUtf8());
    }

    ~ScopedXdg() {
        qputenv("XDG_DATA_HOME", oldDataHome);
        qputenv("XDG_DATA_DIRS", oldDataDirs);
    }

    QString writeDesktop(const QString& id, const QByteArray& contents) const {
        const QString path = QDir(applicationsPath).filePath(id);
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly)) {
            return {};
        }
        file.write(contents);
        return path;
    }

  private:
    QString applicationsPath;
    QByteArray oldDataHome;
    QByteArray oldDataDirs;
};

LaunchEntry entry(const QString& id, const QString& desktopId, const QString& type = {},
                  const QString& path = {}) {
    LaunchEntry result;
    result.id = id;
    result.workspaceId = QStringLiteral("ws-1");
    result.desktopId = desktopId;
    result.path = path;
    result.type = type;
    return result;
}

bool seed(WorkspaceRepository& repository, const QList<LaunchEntry>& entries, QString* error) {
    Workspace workspace;
    workspace.id = QStringLiteral("ws-1");
    workspace.name = QStringLiteral("Contexto de teste");
    workspace.createdAt = QDateTime::currentDateTimeUtc();
    workspace.updatedAt = workspace.createdAt;
    return repository.importWorkspaceData(workspace, entries, std::nullopt, {}, error);
}

constexpr QLatin1String kTestApp{"org.kde.kate"};
constexpr QLatin1String kOtherApp{"org.kde.konqueror"};

WindowSelector identitySelector(const QString& app, const QString& role, const QString& title,
                                const QString& legacyId = {}) {
    WindowSelector selector;
    selector.desktopFileName = app;
    selector.resourceClass = app;
    selector.resourceName = app;
    selector.windowRole = role;
    selector.normalizedTitle = normalizeTitle(title);
    selector.titleKey = titleKeyFor(selector.normalizedTitle);
    selector.legacyWindowId = legacyId;
    return selector;
}

WindowInfo liveWindow(const QString& id, const QString& app, const QString& role,
                      const QString& title, const QString& output = {}) {
    WindowInfo info;
    info.id = id;
    info.desktopFileName = app;
    info.resourceClass = app;
    info.resourceName = app;
    info.windowRole = role;
    info.title = title;
    info.geometry = QRect(10, 20, 800, 600);
    info.desktop = 1;
    info.screen = 0;
    info.outputName = output;
    return info;
}

WindowRule ruleFor(const QString& id, const WindowSelector& selector) {
    WindowRule rule;
    rule.windowId = id;
    rule.selector = selector;
    const bool hasStableIdentity =
        !rule.selector.desktopFileName.isEmpty() || !rule.selector.resourceClass.isEmpty() ||
        !rule.selector.resourceName.isEmpty() || !rule.selector.windowRole.isEmpty() ||
        !rule.selector.normalizedTitle.isEmpty() || !rule.selector.titleKey.isEmpty();
    if (hasStableIdentity && rule.selector.outputName.isEmpty() &&
        rule.selector.outputSerial.isEmpty()) {
        rule.selector.outputName = QStringLiteral("eDP-1");
        rule.selector.outputSerial = QStringLiteral("serial-1");
    }
    rule.x = 10;
    rule.y = 20;
    rule.width = 800;
    rule.height = 600;
    rule.desktop = 1;
    rule.screen = 0;
    return rule;
}

DisplayInfo laptopDisplay(int desktopCount = 2) {
    DisplayInfo display;
    display.name = QStringLiteral("eDP-1");
    display.serialNumber = QStringLiteral("serial-1");
    display.width = 1920;
    display.height = 1080;
    display.scale = 1.25;
    display.desktopCount = desktopCount;
    display.logicalOriginX = 0;
    display.logicalOriginY = 0;
    display.hasLogicalOrigin = true;
    return display;
}

DisplayInfo hdmiDisplay(int desktopCount = 2) {
    DisplayInfo display;
    display.name = QStringLiteral("HDMI-A-1");
    display.serialNumber = QStringLiteral("serial-2");
    display.width = 2560;
    display.height = 1440;
    display.scale = 1.0;
    display.desktopCount = desktopCount;
    display.logicalOriginX = 1920;
    display.logicalOriginY = 0;
    display.hasLogicalOrigin = true;
    return display;
}

LayoutProfile profileFor(const QString& id, const QString& serial, const WindowRule& rule,
                         bool isDefault = false) {
    LayoutProfile profile;
    profile.id = id;
    profile.workspaceId = QStringLiteral("ws-1");
    profile.name = id;
    profile.outputKey = QStringLiteral("eDP-1");
    profile.outputSerial = serial;
    profile.width = 1920;
    profile.height = 1080;
    profile.scalePercent = 125;
    profile.isDefault = isDefault;
    profile.rules = {rule};
    return profile;
}

// Banco falso, validado e com timeout curto para os casos de espera.
class RestoreFixture final {
  public:
    RestoreFixture()
        : repository(dir.filePath(QStringLiteral("restore.sqlite3"))),
          service(&repository, &launcher, &backend) {
        QString error;
        QVERIFY2(repository.initialize(&error), qPrintable(error));
        QVERIFY2(seed(repository, {}, &error), qPrintable(error));
        backend.m_capabilities = {Capability::EnumerateWindows, Capability::MoveResizeWindows,
                                  Capability::IdentifyDisplays};
        service.setCompositor(Compositor::PlasmaWayland);
        service.refreshBackendStatus();
        backend.complete(CapabilityStatus::Supported);
        service.setRestoreTimeoutMs(40);
    }

    [[nodiscard]] bool seedLayout(const WindowLayout& layout, QString* error) {
        return repository.saveWindowLayout(workspaceId, layout, error);
    }

    QTemporaryDir dir;
    WorkspaceRepository repository;
    FakeWindowBackend backend;
    FakeLauncher launcher;
    ActivationService service;
    QString workspaceId = QStringLiteral("ws-1");
};

void createV3LayoutDatabase(const QString& path, bool blockRewrite) {
    const QString connection = QStringLiteral("tst-activation-v3");
    {
        QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection);
        database.setDatabaseName(path);
        if (!database.open()) {
            QFAIL(qPrintable(database.lastError().text()));
        }
        QSqlQuery query(database);
        const QStringList statements{
            QStringLiteral("CREATE TABLE workspaces (id TEXT PRIMARY KEY NOT NULL, name TEXT NOT "
                           "NULL, description TEXT NOT NULL DEFAULT '', created_at TEXT NOT NULL, "
                           "icon_name TEXT NOT NULL DEFAULT '', accent_color TEXT NOT NULL DEFAULT "
                           "'', tags TEXT NOT NULL DEFAULT '[]', favorite INTEGER NOT NULL DEFAULT "
                           "0, archived INTEGER NOT NULL DEFAULT 0, sort_order INTEGER NOT NULL "
                           "DEFAULT 0, updated_at TEXT NOT NULL DEFAULT '')"),
            QStringLiteral("CREATE TABLE window_layouts (id TEXT PRIMARY KEY NOT NULL, "
                           "workspace_id TEXT NOT NULL, name TEXT NOT NULL DEFAULT '', windows "
                           "TEXT NOT NULL DEFAULT '[]', FOREIGN KEY (workspace_id) REFERENCES "
                           "workspaces (id) ON DELETE CASCADE)"),
            QStringLiteral("CREATE TABLE schema_migrations (version INTEGER PRIMARY KEY, "
                           "applied_at TEXT)")};
        for (const QString& statement : statements) {
            if (!query.exec(statement)) {
                QFAIL(qPrintable(query.lastError().text()));
            }
        }
        query.prepare(QStringLiteral("INSERT INTO schema_migrations (version, applied_at) VALUES "
                                     "(:version, '2024-01-01T00:00:00.000Z')"));
        for (int version : {1, 2, 3}) {
            query.bindValue(QStringLiteral(":version"), version);
            if (!query.exec()) {
                QFAIL(qPrintable(query.lastError().text()));
            }
        }
        if (!query.exec(QStringLiteral("INSERT INTO workspaces (id, name, created_at) VALUES "
                                       "('legacy-id', 'Legado', '2024-01-02T03:04:05.000Z')"))) {
            QFAIL(qPrintable(query.lastError().text()));
        }
        QJsonObject window;
        window.insert(QStringLiteral("windowId"), QStringLiteral("0xabc"));
        window.insert(QStringLiteral("x"), 10);
        window.insert(QStringLiteral("y"), 20);
        window.insert(QStringLiteral("width"), 800);
        window.insert(QStringLiteral("height"), 600);
        const QString json = QString::fromUtf8(
            QJsonDocument(QJsonArray{QJsonValue(window)}).toJson(QJsonDocument::Compact));
        query.prepare(QStringLiteral("INSERT INTO window_layouts (id, workspace_id, name, windows) "
                                     "VALUES ('legacy-layout', 'legacy-id', 'Antigo', :windows)"));
        query.bindValue(QStringLiteral(":windows"), json);
        if (!query.exec()) {
            QFAIL(qPrintable(query.lastError().text()));
        }
        if (blockRewrite &&
            !query.exec(QStringLiteral(
                "CREATE TRIGGER block_identity_rewrite BEFORE UPDATE ON window_layouts "
                "BEGIN SELECT RAISE(ABORT, 'reescrita bloqueada'); END"))) {
            QFAIL(qPrintable(query.lastError().text()));
        }
        database.close();
    }
    QSqlDatabase::removeDatabase(connection);
}

} // namespace

class ActivationServiceTest final : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void previewListsActionsInOrder();
    void previewShowsResolvedCommand();
    void previewStatusDistinguishesEmptyReadyAndError();
    void backendStatusReflectsRealProbe();
    void swayBackendCapabilitiesNotAnnouncedWithoutA1Evidence();
    void missingApplicationAndInvalidExec();
    void fieldCodesPreservePathsAndArguments();
    void substitutedValuesCannotReintroduceShellOrTraversalAtLaunch();
    void embeddedFieldCodesExpandInToken();
    void shellWrappersAndCommandArgumentRejected();
    void missingFileFailsBeforeLauncher();
    void relaysTimeoutAndCancel();
    void cancelStopsSequence();
    void repositoryErrorIsReportedWithoutCrashing();
    void capturesAndRestoresLayoutThroughValidatedBackend();
    void layoutBackendUnavailableIsNeverReportedAsSuccess();
    void activationRestoresLayoutWithExplicitBackendStatus();
    void flatpakRunAppIdAllowedButWrappersRejected();
    void processLauncherReportsFailedForMissingProgram();

    // Fase 3.1 — 14 casos de aceitação.
    void restoreAfterOriginalWindowClosed();
    void restoreAfterApplicationRelaunched();
    void restoreSeveralWindowsOfSameApp();
    void restoreWithDynamicTitleUsesStableRole();
    void matchingIsDeterministic();
    void globalAssignmentResolvesLocalTieDuringRestore();
    void ambiguousMatchIsRejectedWithoutMovingWindows();
    void missingApplicationIsReportedExplicitly();
    void missingApplicationByResourceClassIsReportedExplicitly();
    void restoreWithResourceClassFallbackIdentity();
    void conflictingDesktopFileNameNeverMovedEvenWithUserRule();
    void missingWindowIsReportedExplicitly();
    void lateWindowStartIsTrackedWithoutBlocking();
    void cancelWhileWaitingClearsReasonAndProgress();
    void missingMonitorIsReportedExplicitly();
    void schema1ImportRestoresViaLegacyIdentity();
    void migration4AddsSelectorsAndRollsBack();
    void originalInstanceKeepsLegacyBehaviour();

    // Regressões da revisão final.
    void reentrantRestoreDoesNotReportPreviousCancellation();
    void weakAndProbableMatchesDoNotMoveWindows();

    // Fase 4 — a etiqueta de regra do utilizador não é confiança por si só.
    void userRuleIdLabelIsNotATrustSignal();
    void legacyExactStillWorksWithUserRuleLabel();

    // Fase 4 — serviços sensíveis ao perfil.
    void captureUpdatesCurrentProfileWithoutDeletingOthers();
    void autoRestoreSelectsCompatibleProfileAndMapsDesktop();
    void incompatibleProfileIsRefusedWithExplicitReasons();
    void ambiguityAndManualProfileRetryAfterEdit();
    void ruleWithMissingMonitorRefusesRestore();
    void desktopCountIsAuthoritativeAtRestore();
    void zeroRuleProfileIsANoOp();
    void userRulesArePassedToMatcher();
    void savedUserRuleIdIsConsumedByMatcher();
    void automaticActivationUsesOnlyAutoSelection();

    // Fase 16 — captura transaccional e recaptura de topologia.
    void captureTwoMonitorsCreatesOneProfileWithAllDisplays();
    void captureIncludesMonitorWithoutWindows();
    void captureFailsWhenWindowCannotBeAssociatedToInventoryMonitor();
    void captureFailsWhenNoNormalWindowsAndPersistsNothing();
    void captureFailsWhenInventoryChangesAndPersistsNothing();
    void recaptureSameTopologyUpdatesMatchingProfileDifferentPreserves();
    void capturePersistenceFailureLeavesNoPartialSuccess();

    // Fase 16 — restauro com remapeamento e selecção segura.
    void restoreRemapsCoordinatesByLogicalOriginDelta();
    void restoreLegacyProfileWithoutOriginKeepsAbsoluteCoordinates();
    void restoreRefusesExtraMissingResolutionScaleOrAmbiguousWithZeroMovements();
    void autoSelectUsesDefaultOnlyWhenMultipleCompatible();
    void autoSelectReportsReasonWhenNoneCompatible();
    void manualRestoreRevalidatesProfile();
    void restoreWithoutNewProfilesUsesLegacyWindowLayouts();
    void restoreRemapsNameOnlyRuleAgainstSerialBearingDisplay();
};

void ActivationServiceTest::previewListsActionsInOrder() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    ScopedXdg xdg(temporaryDirectory);
    xdg.writeDesktop(QStringLiteral("fake.desktop"),
                     "[Desktop Entry]\nName=Aplicação Falsa\nExec=myapp\n");

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const QList<LaunchEntry> entries{
        entry(QStringLiteral("a"), QStringLiteral("fake.desktop"), QStringLiteral("application")),
        entry(QStringLiteral("b"), QStringLiteral("file.desktop"), QStringLiteral("file"),
              QStringLiteral("/tmp/em-falta.txt")),
        entry(QStringLiteral("c"), QStringLiteral("url.desktop"), QStringLiteral("url"),
              QStringLiteral("https://example.org"))};
    QVERIFY2(seed(repository, entries, &error), qPrintable(error));

    FakeLauncher fake;
    ActivationService service(&repository, &fake);
    const QStringList preview = service.preview(QStringLiteral("ws-1"));
    QCOMPARE(preview.size(), 6);
    QVERIFY2(preview.at(0).contains(QStringLiteral("Aplicação Falsa")), qPrintable(preview.at(0)));
    QVERIFY2(preview.at(1).contains(QStringLiteral("Executável: myapp")),
             qPrintable(preview.at(1)));
    QVERIFY2(preview.at(4).contains(QStringLiteral("em falta")), qPrintable(preview.at(4)));
    QVERIFY2(preview.at(5).contains(QStringLiteral("https://example.org")),
             qPrintable(preview.at(5)));

    service.showPreview(QStringLiteral("ws-1"));
    QCOMPARE(service.previewList().size(), 6);
}

void ActivationServiceTest::previewShowsResolvedCommand() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    ScopedXdg xdg(temporaryDirectory);
    xdg.writeDesktop(QStringLiteral("preview.desktop"),
                     "[Desktop Entry]\nName=Aplicação Preview\nIcon=utilities-terminal\n"
                     "Exec=myapp --name=%c --file=%f\n");

    const QString document =
        QDir(temporaryDirectory.path()).filePath(QStringLiteral("documento.txt"));
    QFile file(document);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("conteudo");
    file.close();

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    LaunchEntry launch = entry(QStringLiteral("a"), QStringLiteral("preview.desktop"),
                               QStringLiteral("application"), document);
    launch.arguments = {QStringLiteral("--extra")};
    launch.workingDirectory = temporaryDirectory.path();
    QVERIFY2(seed(repository, {launch}, &error), qPrintable(error));

    FakeLauncher fake;
    ActivationService service(&repository, &fake);
    const QStringList lines = service.preview(QStringLiteral("ws-1"));
    const QString joined = lines.join(u'\n');
    QVERIFY2(lines.contains(QStringLiteral("Executável: myapp")), qPrintable(joined));
    QVERIFY2(lines.contains(QStringLiteral("Argumentos: --name=Aplicação Preview --file=") +
                            document + QStringLiteral(" --extra")),
             qPrintable(joined));
    QVERIFY2(lines.contains(QStringLiteral("Directório de trabalho: ") + temporaryDirectory.path()),
             qPrintable(joined));
    QCOMPARE(fake.launchCount, 0);

    service.showPreview(QStringLiteral("ws-1"));
    QCOMPARE(fake.launchCount, 0);
    QCOMPARE(service.previewList(), lines);
}

void ActivationServiceTest::previewStatusDistinguishesEmptyReadyAndError() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const auto created = repository.create(QStringLiteral("Vazio"), QString(), &error);
    QVERIFY2(created.has_value(), qPrintable(error));

    FakeLauncher fake;
    ActivationService service(&repository, &fake);
    QSignalSpy statusSpy(&service, &ActivationService::previewStatusChanged);
    service.showPreview(created->id);
    QCOMPARE(service.previewStatus(), QStringLiteral("empty"));
    QVERIFY(service.previewList().isEmpty());
    QCOMPARE(fake.launchCount, 0);
    QCOMPARE(statusSpy.count(), 1);

    QVERIFY2(seed(repository,
                  {entry(QStringLiteral("a"), QStringLiteral("preview.desktop"),
                         QStringLiteral("url"), QStringLiteral("https://example.org"))},
                  &error),
             qPrintable(error));
    service.showPreview(QStringLiteral("ws-1"));
    QCOMPARE(service.previewStatus(), QStringLiteral("ready"));
    QCOMPARE(service.previewList(), QStringList({QStringLiteral("URL: https://example.org")}));
    QCOMPARE(statusSpy.count(), 2);
    QCOMPARE(fake.launchCount, 0);

    WorkspaceRepository uninitialized(
        temporaryDirectory.filePath(QStringLiteral("uninitialized.sqlite3")));
    ActivationService broken(&uninitialized, &fake);
    broken.showPreview(QStringLiteral("ws-1"));
    QCOMPARE(broken.previewStatus(), QStringLiteral("error"));
    QVERIFY(!broken.previewList().isEmpty());
    QCOMPARE(fake.launchCount, 0);
}

void ActivationServiceTest::backendStatusReflectsRealProbe() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));

    FakeLauncher fake;
    FakeWindowBackend backend;
    backend.m_capabilities = {Capability::EnumerateWindows};
    ActivationService service(&repository, &fake, &backend);
    service.setCompositor(Compositor::PlasmaWayland);
    QSignalSpy spy(&service, &ActivationService::backendStatusChanged);
    service.refreshBackendStatus();
    QCOMPARE(service.backendStatus(), QStringLiteral("checking"));
    QCOMPARE(service.backendId(), QStringLiteral("fake-backend"));
    QVERIFY(service.backendCapabilities().isEmpty());

    backend.complete(CapabilityStatus::Supported);
    QCOMPARE(service.backendStatus(), QStringLiteral("supported"));
    QCOMPARE(service.backendMessage(), QString());
    const QVariantList capabilities = service.backendCapabilities();
    QCOMPARE(capabilities.size(), 5);
    const QVariantMap first = capabilities.constFirst().toMap();
    QCOMPARE(first.value(QStringLiteral("name")).toString(), QStringLiteral("Enumerar janelas"));
    QVERIFY(first.value(QStringLiteral("supported")).toBool());
    const QVariantMap second = capabilities.at(1).toMap();
    QVERIFY(!second.value(QStringLiteral("supported")).toBool());
    QVERIFY(spy.count() >= 1);

    backend.complete(CapabilityStatus::Unavailable);
    QCOMPARE(service.backendStatus(), QStringLiteral("unavailable"));
    QCOMPARE(service.backendMessage(), QStringLiteral("motivo de teste"));
    for (const QVariant& capability : service.backendCapabilities()) {
        QVERIFY(!capability.toMap().value(QStringLiteral("supported")).toBool());
    }

    ActivationService noBackend(&repository, &fake);
    noBackend.setCompositor(Compositor::PlasmaWayland);
    noBackend.refreshBackendStatus();
    QCOMPARE(noBackend.backendStatus(), QStringLiteral("unavailable"));
    QVERIFY(!noBackend.backendMessage().isEmpty());

    // Compositor sem backend validado: nunca sondar janelas e dizer explicitamente "por validar".
    FakeWindowBackend unvalidatedBackend;
    ActivationService unproven(&repository, &fake, &unvalidatedBackend);
    unproven.setCompositor(Compositor::GnomeWayland);
    unproven.refreshBackendStatus();
    QCOMPARE(unproven.backendStatus(), QStringLiteral("unsupported"));
    QCOMPARE(unproven.compositor(), QStringLiteral("GNOME / Wayland"));
    QVERIFY(unproven.backendCapabilities().isEmpty());
    QVERIFY(unproven.backendMessage().contains(QStringLiteral("por validar")));
    QCOMPARE(unvalidatedBackend.initializeCount, 0);
}

void ActivationServiceTest::swayBackendCapabilitiesNotAnnouncedWithoutA1Evidence() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));

    FakeLauncher fake;
    FakeWindowBackend backend;
    backend.m_capabilities = {Capability::EnumerateWindows, Capability::MoveResizeWindows,
                              Capability::SwitchVirtualDesktop,
                              Capability::MoveWindowBetweenDesktops, Capability::IdentifyDisplays};
    ActivationService service(&repository, &fake, &backend);
    service.setCompositor(Compositor::Sway);
    service.refreshBackendStatus();

    // A1: Sway sem POC real validado não anuncia capacidades, mesmo que o backend as reporte.
    QCOMPARE(service.backendStatus(), QStringLiteral("unsupported"));
    QVERIFY(service.backendCapabilities().isEmpty());
    QVERIFY2(service.backendMessage().contains(QStringLiteral("por validar")),
             qPrintable(service.backendMessage()));
    QCOMPARE(backend.initializeCount, 0);

    service.captureWorkspaceLayout(QStringLiteral("ws-1"));
    QVERIFY2(service.layoutStatus().contains(QStringLiteral("Falha ao capturar")),
             qPrintable(service.layoutStatus()));
    QCOMPARE(backend.captureCount, 0);
    service.restoreWorkspaceLayout(QStringLiteral("ws-1"));
    QVERIFY2(service.layoutStatus().contains(QStringLiteral("Falha ao repor janelas")),
             qPrintable(service.layoutStatus()));
    QCOMPARE(backend.restoreCount, 0);
}

void ActivationServiceTest::missingApplicationAndInvalidExec() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    ScopedXdg xdg(temporaryDirectory);
    xdg.writeDesktop(QStringLiteral("shell.desktop"),
                     "[Desktop Entry]\nName=Shell\nExec=sh -c \"echo ola\"\n");
    xdg.writeDesktop(QStringLiteral("unknown.desktop"),
                     "[Desktop Entry]\nName=Unknown\nExec=myapp %Z\n");

    ProcessLauncher launcher;
    bool called = false;
    LaunchResult result;
    const auto capture = [&called, &result](LaunchResult value) {
        result = value;
        called = true;
    };

    launcher.launch(entry(QStringLiteral("a"), QStringLiteral("absent.desktop")), capture);
    QVERIFY(called);
    QCOMPARE(result.status, LaunchStatus::MissingApplication);

    called = false;
    launcher.launch(entry(QStringLiteral("b"), QStringLiteral("shell.desktop")), capture);
    QVERIFY(called);
    QCOMPARE(result.status, LaunchStatus::InvalidEntry);

    called = false;
    launcher.launch(entry(QStringLiteral("c"), QStringLiteral("unknown.desktop")), capture);
    QVERIFY(called);
    QCOMPARE(result.status, LaunchStatus::InvalidEntry);
}

void ActivationServiceTest::fieldCodesPreservePathsAndArguments() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    ScopedXdg xdg(temporaryDirectory);
    const QString location =
        xdg.writeDesktop(QStringLiteral("app.desktop"),
                         "[Desktop Entry]\nName=Aplicação Teste\nIcon=utilities-terminal\n"
                         "Exec=myapp --file=%f \"dois argumentos\" %i %c %k\n");
    QVERIFY(!location.isEmpty());

    const QString document =
        QDir(temporaryDirectory.path()).filePath(QStringLiteral("relatório \"final\".txt"));
    QFile file(document);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("conteudo");
    file.close();

    const auto app = XdgDesktopEntry::find(QStringLiteral("app.desktop"));
    QVERIFY2(app.has_value(), "a entrada .desktop devia ser encontrada");
    QVERIFY2(app->error.isEmpty(), qPrintable(app->error));

    LaunchEntry launch = entry(QStringLiteral("a"), QStringLiteral("app.desktop"),
                               QStringLiteral("application"), document);
    launch.arguments = {QStringLiteral("--workdir"), QStringLiteral("/tmp/com espaços")};
    QString error;
    const auto command = buildLaunchCommand(*app, launch, &error);
    QVERIFY2(command.has_value(), qPrintable(error));
    QCOMPARE(command->program, QStringLiteral("myapp"));
    QCOMPARE(command->arguments,
             QStringList({QStringLiteral("--file=") + document, QStringLiteral("dois argumentos"),
                          QStringLiteral("--icon"), QStringLiteral("utilities-terminal"),
                          QStringLiteral("Aplicação Teste"), location, QStringLiteral("--workdir"),
                          QStringLiteral("/tmp/com espaços")}));

    launch.path = QStringLiteral("/tmp/../etc/passwd");
    QVERIFY(!buildLaunchCommand(*app, launch, &error).has_value());
    QVERIFY(!error.isEmpty());

    launch.path = document;
    xdg.writeDesktop(QStringLiteral("double.desktop"),
                     "[Desktop Entry]\nName=Double\nExec=myapp %f %F\n");
    const auto doubleApp = XdgDesktopEntry::find(QStringLiteral("double.desktop"));
    QVERIFY(doubleApp.has_value());
    QVERIFY(!buildLaunchCommand(*doubleApp, launch, &error).has_value());
    QVERIFY(!error.isEmpty());
}

void ActivationServiceTest::substitutedValuesCannotReintroduceShellOrTraversalAtLaunch() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    ScopedXdg xdg(temporaryDirectory);
    xdg.writeDesktop(QStringLiteral("subst.desktop"),
                     "[Desktop Entry]\nName=Substituição\nExec=myapp --file=%f\n");
    const auto app = XdgDesktopEntry::find(QStringLiteral("subst.desktop"));
    QVERIFY2(app.has_value(), "a entrada .desktop devia ser encontrada");
    QVERIFY2(app->error.isEmpty(), qPrintable(app->error));

    // O valor de ${alvo} é inserido depois da validação da acção: o backend de lançamento
    // continua a recusar traversal e caracteres de shell na string já resolvida.
    const QStringList hostile{QStringLiteral("/tmp/../etc/passwd"),
                              QStringLiteral("/tmp/alvo;rm -rf /"),
                              QStringLiteral("/tmp/alvo`id`")};
    for (const QString& resolved : hostile) {
        LaunchEntry launch = entry(QStringLiteral("a"), QStringLiteral("subst.desktop"),
                                   QStringLiteral("file"), resolved);
        QString error;
        QVERIFY2(!buildLaunchCommand(*app, launch, &error).has_value(), qPrintable(resolved));
        QVERIFY(!error.isEmpty());
    }
}

void ActivationServiceTest::embeddedFieldCodesExpandInToken() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    ScopedXdg xdg(temporaryDirectory);
    const QString location =
        xdg.writeDesktop(QStringLiteral("embedded.desktop"),
                         "[Desktop Entry]\nName=Aplicação Teste\nIcon=utilities-terminal\n"
                         "Exec=myapp --name=%c --icon=%i --where=%k --file=%f\n");
    QVERIFY(!location.isEmpty());

    const QString document =
        QDir(temporaryDirectory.path()).filePath(QStringLiteral("documento.txt"));
    QFile file(document);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("conteudo");
    file.close();

    const auto app = XdgDesktopEntry::find(QStringLiteral("embedded.desktop"));
    QVERIFY2(app.has_value(), "a entrada .desktop devia ser encontrada");
    QVERIFY2(app->error.isEmpty(), qPrintable(app->error));

    QString error;
    const auto command =
        buildLaunchCommand(*app,
                           entry(QStringLiteral("a"), QStringLiteral("embedded.desktop"),
                                 QStringLiteral("application"), document),
                           &error);
    QVERIFY2(command.has_value(), qPrintable(error));
    QCOMPARE(command->arguments, QStringList({QStringLiteral("--name=Aplicação Teste"),
                                              QStringLiteral("--icon=utilities-terminal"),
                                              QStringLiteral("--where=") + location,
                                              QStringLiteral("--file=") + document}));
}

void ActivationServiceTest::shellWrappersAndCommandArgumentRejected() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    ScopedXdg xdg(temporaryDirectory);
    xdg.writeDesktop(QStringLiteral("wrapped.desktop"),
                     "[Desktop Entry]\nName=Wrapped\nExec=env sh -c \"echo ola\"\n");
    xdg.writeDesktop(QStringLiteral("dashc.desktop"),
                     "[Desktop Entry]\nName=DashC\nExec=myapp -c \"echo ola\"\n");
    xdg.writeDesktop(QStringLiteral("pkexec.desktop"),
                     "[Desktop Entry]\nName=Privileged\nExec=pkexec myapp\n");

    ProcessLauncher launcher;
    for (const QString& id : {QStringLiteral("wrapped.desktop"), QStringLiteral("dashc.desktop")}) {
        bool called = false;
        LaunchStatus status = LaunchStatus::Launched;
        launcher.launch(entry(QStringLiteral("a"), id), [&called, &status](LaunchResult result) {
            status = result.status;
            called = true;
        });
        QVERIFY(called);
        QCOMPARE(status, LaunchStatus::InvalidEntry);
    }

    const auto privileged = XdgDesktopEntry::find(QStringLiteral("pkexec.desktop"));
    QVERIFY(privileged.has_value());
    QVERIFY(!privileged->error.isEmpty());
}

void ActivationServiceTest::missingFileFailsBeforeLauncher() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    QVERIFY2(seed(repository,
                  {entry(QStringLiteral("a"), QStringLiteral("file.desktop"),
                         QStringLiteral("file"), QStringLiteral("/tmp/nao-existe-activation.txt"))},
                  &error),
             qPrintable(error));

    FakeLauncher fake;
    ActivationService service(&repository, &fake);
    QList<LaunchStatus> statuses;
    service.activate(QStringLiteral("ws-1"),
                     [&statuses](LaunchResult result, int) { statuses.append(result.status); });
    QCOMPARE(statuses.size(), 1);
    QCOMPARE(statuses.first(), LaunchStatus::Failed);
    QCOMPARE(fake.launchCount, 0);
}

void ActivationServiceTest::relaysTimeoutAndCancel() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    QVERIFY2(seed(repository,
                  {entry(QStringLiteral("a"), QStringLiteral("one.desktop"),
                         QStringLiteral("application")),
                   entry(QStringLiteral("b"), QStringLiteral("two.desktop"),
                         QStringLiteral("application"))},
                  &error),
             qPrintable(error));

    FakeLauncher fake;
    fake.scripted = {{LaunchStatus::TimedOut, QStringLiteral("demorou mais de 30 s")},
                     {LaunchStatus::InvalidEntry, QStringLiteral("Exec inseguro")}};
    ActivationService service(&repository, &fake);
    QList<QPair<LaunchStatus, int>> results;
    service.activate(QStringLiteral("ws-1"), [&results](LaunchResult result, int index) {
        results.append({result.status, index});
    });
    QTRY_COMPARE(results.size(), 2);
    QCOMPARE(results.at(0).first, LaunchStatus::TimedOut);
    QCOMPARE(results.at(0).second, 0);
    QCOMPARE(results.at(1).first, LaunchStatus::InvalidEntry);
    QCOMPARE(results.at(1).second, 1);
    QVERIFY(!service.active());
}

void ActivationServiceTest::cancelStopsSequence() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    QVERIFY2(seed(repository,
                  {entry(QStringLiteral("a"), QStringLiteral("one.desktop"),
                         QStringLiteral("application")),
                   entry(QStringLiteral("b"), QStringLiteral("two.desktop"),
                         QStringLiteral("application"))},
                  &error),
             qPrintable(error));

    FakeLauncher fake;
    ActivationService service(&repository, &fake);
    QList<QPair<LaunchStatus, int>> results;
    service.activate(QStringLiteral("ws-1"), [&results](LaunchResult result, int index) {
        results.append({result.status, index});
    });
    QCOMPARE(fake.launchCount, 1);
    QVERIFY(service.active());

    service.cancelActivation();
    QCOMPARE(results.size(), 1);
    QCOMPARE(results.first().first, LaunchStatus::Cancelled);
    QCOMPARE(fake.launchCount, 1);
    QVERIFY(!service.active());
}

void ActivationServiceTest::repositoryErrorIsReportedWithoutCrashing() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(
        temporaryDirectory.filePath(QStringLiteral("uninitialized.sqlite3")));
    FakeLauncher fake;
    ActivationService service(&repository, &fake);

    bool called = false;
    LaunchStatus status = LaunchStatus::Launched;
    service.activate(QStringLiteral("ws-1"), [&called, &status](LaunchResult result, int) {
        called = true;
        status = result.status;
    });
    QVERIFY(called);
    QCOMPARE(status, LaunchStatus::Failed);

    service.activateWorkspace(QStringLiteral("ws-1")); // Sem callback: não deve rebentar.
    QVERIFY(!service.active());
}

void ActivationServiceTest::capturesAndRestoresLayoutThroughValidatedBackend() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const auto created = repository.create(QStringLiteral("Janelas"), QString(), &error);
    QVERIFY2(created.has_value(), qPrintable(error));

    FakeLauncher fake;
    FakeWindowBackend backend;
    backend.m_capabilities = {Capability::EnumerateWindows, Capability::MoveResizeWindows,
                              Capability::IdentifyDisplays};
    ActivationService service(&repository, &fake, &backend);
    service.setCompositor(Compositor::PlasmaWayland);
    service.refreshBackendStatus();
    backend.complete(CapabilityStatus::Supported);
    QCOMPARE(service.backendStatus(), QStringLiteral("supported"));

    QSignalSpy layoutSpy(&service, &ActivationService::layoutStatusChanged);
    service.captureWorkspaceLayout(created->id);
    QCOMPARE(backend.displayListCount, 1);
    backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay()}});

    QCOMPARE(backend.captureCount, 1);
    WindowInfo info;
    info.id = QStringLiteral("janela-1");
    info.desktopFileName = kTestApp;
    info.resourceClass = kTestApp;
    info.resourceName = kTestApp;
    info.windowRole = QStringLiteral("mainWindow");
    info.title = QStringLiteral("Untitled — Kate");
    info.geometry = QRect(10, 20, 800, 600);
    info.desktop = 1;
    info.screen = 0;
    info.outputName = QStringLiteral("eDP-1");
    info.outputSerial = QStringLiteral("serial-1");
    backend.completeCapture({CapabilityStatus::Supported, {}, {info}});
    QCOMPARE(backend.displayListCount, 2);
    backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay()}});

    QVERIFY2(service.layoutStatus().startsWith(QStringLiteral("Disposição guardada")),
             qPrintable(service.layoutStatus()));
    QVERIFY(service.layoutStatus().contains(QStringLiteral("backend: supported")));
    QVERIFY(layoutSpy.count() >= 1);

    const auto stored = repository.windowLayout(created->id, &error);
    QVERIFY2(stored.has_value(), qPrintable(error));
    QCOMPARE(stored->windows.size(), 1);
    QCOMPARE(stored->windows.first().x, 10);
    QCOMPARE(stored->windows.first().desktop, 1);

    service.restoreWorkspaceLayout(created->id);
    QCOMPARE(backend.displayListCount, 3);
    backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay()}});
    QCOMPARE(backend.listCount, 1);
    backend.deliverList(
        {liveWindow(QStringLiteral("janela-nova"), kTestApp, QStringLiteral("mainWindow"),
                    QStringLiteral("Untitled — Kate"), QStringLiteral("eDP-1"))});
    QCOMPARE(backend.restoreCount, 1);
    QCOMPARE(backend.restoredLayout.windows.first().windowId, QStringLiteral("janela-nova"));
    backend.completeRestore({CapabilityStatus::Supported, {}, {}});
    QVERIFY2(service.layoutStatus().startsWith(QStringLiteral("Disposição reposta")),
             qPrintable(service.layoutStatus()));
    QVERIFY(service.layoutStatus().contains(QStringLiteral("backend: supported")));
}

void ActivationServiceTest::layoutBackendUnavailableIsNeverReportedAsSuccess() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    const auto created = repository.create(QStringLiteral("Sem backend"), QString(), &error);
    QVERIFY2(created.has_value(), qPrintable(error));

    FakeLauncher fake;
    ActivationService service(&repository, &fake);
    service.captureWorkspaceLayout(created->id);
    QVERIFY(service.layoutStatus().startsWith(QStringLiteral("Falha ao capturar")));
    QVERIFY(service.layoutStatus().contains(QStringLiteral("backend de janelas indisponível")));

    FakeWindowBackend unvalidated;
    ActivationService other(&repository, &fake, &unvalidated);
    other.setCompositor(Compositor::GnomeWayland);
    other.refreshBackendStatus();
    other.captureWorkspaceLayout(created->id);
    QVERIFY(other.layoutStatus().contains(QStringLiteral("backend em estado 'unsupported'")));
    QCOMPARE(unvalidated.captureCount, 0);
    other.restoreWorkspaceLayout(created->id);
    QVERIFY(other.layoutStatus().contains(QStringLiteral("Falha ao repor janelas")));
    QCOMPARE(unvalidated.restoreCount, 0);
    QVERIFY(!repository.windowLayout(created->id, &error).has_value());
}

void ActivationServiceTest::activationRestoresLayoutWithExplicitBackendStatus() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    WorkspaceRepository repository(temporaryDirectory.filePath(QStringLiteral("test.sqlite3")));
    QString error;
    QVERIFY2(repository.initialize(&error), qPrintable(error));
    WindowRule rule;
    rule.windowId = QStringLiteral("janela-tardia");
    rule.x = 10;
    WindowLayout layout;
    layout.id = QStringLiteral("layout-1");
    layout.windows = {rule};
    Workspace workspace;
    workspace.id = QStringLiteral("ws-1");
    workspace.name = QStringLiteral("Contexto de teste");
    workspace.createdAt = QDateTime::currentDateTimeUtc();
    workspace.updatedAt = workspace.createdAt;
    QVERIFY2(
        repository.importWorkspaceData(workspace,
                                       {entry(QStringLiteral("a"), QStringLiteral("one.desktop"),
                                              QStringLiteral("application"))},
                                       layout, {}, &error),
        qPrintable(error));

    FakeLauncher fake;
    fake.scripted = {{LaunchStatus::Launched, QStringLiteral("iniciado")}};
    FakeWindowBackend backend;
    backend.m_capabilities = {Capability::EnumerateWindows, Capability::MoveResizeWindows};
    ActivationService service(&repository, &fake, &backend);
    service.setCompositor(Compositor::PlasmaWayland);
    service.refreshBackendStatus();
    backend.complete(CapabilityStatus::Supported);

    service.activateWorkspace(QStringLiteral("ws-1"));
    QCOMPARE(fake.launchCount, 1);
    QTRY_COMPARE(backend.restoreCount, 1);
    QCOMPARE(backend.restoredLayout.id, layout.id);
    backend.completeRestore({CapabilityStatus::Failed, QStringLiteral("janela não movedora"), {}});
    QTRY_VERIFY2(service.resultList().join(u'\n').contains(
                     QStringLiteral("Falha ao repor janelas [backend: failed]")),
                 qPrintable(service.resultList().join(u'\n')));
    QVERIFY(service.layoutStatus().contains(QStringLiteral("janela não movedora")));
}

void ActivationServiceTest::flatpakRunAppIdAllowedButWrappersRejected() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    ScopedXdg xdg(temporaryDirectory);
    xdg.writeDesktop(QStringLiteral("flatpak-ok.desktop"),
                     "[Desktop Entry]\nName=Flatpak App\nExec=flatpak run org.kde.kate\n");
    xdg.writeDesktop(QStringLiteral("flatpak-bad-id.desktop"),
                     "[Desktop Entry]\nName=Flatpak Bad\nExec=flatpak run ../evil\n");
    xdg.writeDesktop(QStringLiteral("flatpak-no-run.desktop"),
                     "[Desktop Entry]\nName=Flatpak No Run\nExec=flatpak --user install foo\n");
    xdg.writeDesktop(QStringLiteral("flatpak-shell.desktop"),
                     "[Desktop Entry]\nName=Flatpak Shell\nExec=flatpak run org.kde.kate -c id\n");

    const auto valid = XdgDesktopEntry::find(QStringLiteral("flatpak-ok.desktop"));
    QVERIFY2(valid.has_value(), "a entrada flatpak devia ser encontrada");
    QVERIFY2(valid->error.isEmpty(), qPrintable(valid->error));
    QString error;
    const auto command = buildLaunchCommand(
        *valid, entry(QStringLiteral("a"), QStringLiteral("flatpak-ok.desktop")), &error);
    QVERIFY2(command.has_value(), qPrintable(error));
    QCOMPARE(command->program, QStringLiteral("flatpak"));
    QVERIFY(command->arguments.contains(QStringLiteral("org.kde.kate")));

    for (const QString& id :
         {QStringLiteral("flatpak-bad-id.desktop"), QStringLiteral("flatpak-no-run.desktop"),
          QStringLiteral("flatpak-shell.desktop")}) {
        const auto invalid = XdgDesktopEntry::find(id);
        QVERIFY(invalid.has_value());
        QVERIFY2(!invalid->error.isEmpty(), qPrintable(id));
    }
}

void ActivationServiceTest::processLauncherReportsFailedForMissingProgram() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    ScopedXdg xdg(temporaryDirectory);
    xdg.writeDesktop(QStringLiteral("broken.desktop"),
                     "[Desktop Entry]\nName=Broken\nExec=/nao/existe/activation-app\n");

    ProcessLauncher launcher;
    bool called = false;
    LaunchStatus status = LaunchStatus::Launched;
    launcher.launch(entry(QStringLiteral("a"), QStringLiteral("broken.desktop")),
                    [&called, &status](LaunchResult result) {
                        status = result.status;
                        called = true;
                    });
    QTRY_VERIFY(called);
    QCOMPARE(status, LaunchStatus::Failed);
}

void ActivationServiceTest::restoreAfterOriginalWindowClosed() {
    RestoreFixture fixture;
    QString error;

    fixture.service.captureWorkspaceLayout(fixture.workspaceId);
    QCOMPARE(fixture.backend.displayListCount, 1);
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay()}});
    WindowInfo captured =
        liveWindow(QStringLiteral("old-id"), kTestApp, QStringLiteral("mainWindow"),
                   QStringLiteral("Untitled — Kate"), QStringLiteral("eDP-1"));
    captured.outputSerial = QStringLiteral("serial-1");
    QCOMPARE(fixture.backend.captureCount, 1);
    fixture.backend.completeCapture({CapabilityStatus::Supported, {}, {captured}});
    QCOMPARE(fixture.backend.displayListCount, 2);
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay()}});
    const auto stored = fixture.repository.windowLayout(fixture.workspaceId, &error);
    QVERIFY2(stored.has_value(), qPrintable(error));
    const WindowSelector& capturedSelector = stored->windows.first().selector;
    QCOMPARE(capturedSelector.desktopFileName, kTestApp);
    QCOMPARE(capturedSelector.resourceClass, kTestApp);
    QCOMPARE(capturedSelector.windowRole, QStringLiteral("mainWindow"));
    QCOMPARE(capturedSelector.normalizedTitle, normalizeTitle(QStringLiteral("Untitled — Kate")));
    QCOMPARE(capturedSelector.titleKey,
             titleKeyFor(normalizeTitle(QStringLiteral("Untitled — Kate"))));
    QCOMPARE(capturedSelector.outputName, QStringLiteral("eDP-1"));
    QCOMPARE(capturedSelector.outputSerial, QStringLiteral("serial-1"));
    // ID de sessão não é persistido como identidade estável quando existem sinais estáveis.
    QVERIFY(capturedSelector.legacyWindowId.isEmpty());
    QVERIFY(stored->windows.first().windowId.isEmpty());
    QCOMPARE(capturedSelector.ordinal, 0);

    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    QCOMPARE(fixture.backend.displayListCount, 3);
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay()}});
    QCOMPARE(fixture.backend.listCount, 1);
    fixture.backend.deliverList(
        {liveWindow(QStringLiteral("new-id"), kTestApp, QStringLiteral("mainWindow"),
                    QStringLiteral("Untitled — Kate"))});

    QCOMPARE(fixture.backend.restoreCount, 1);
    QCOMPARE(fixture.backend.restoredLayout.windows.first().windowId, QStringLiteral("new-id"));
    QCOMPARE(fixture.backend.restoredLayout.windows.first().x, 10);
    fixture.backend.completeRestore({CapabilityStatus::Supported, {}, {}});
    QVERIFY2(fixture.service.layoutStatus().startsWith(QStringLiteral("Disposição reposta")),
             qPrintable(fixture.service.layoutStatus()));
}

void ActivationServiceTest::restoreAfterApplicationRelaunched() {
    RestoreFixture fixture;
    QString error;
    const WindowSelector selector =
        identitySelector(kTestApp, QStringLiteral("mainWindow"), QStringLiteral("Untitled — Kate"),
                         QStringLiteral("pid-antigo"));
    WindowLayout layout;
    layout.id = QStringLiteral("layout-relaunch");
    layout.windows = {ruleFor(QStringLiteral("pid-antigo"), selector)};
    QVERIFY2(fixture.seedLayout(layout, &error), qPrintable(error));

    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    WindowInfo relaunched =
        liveWindow(QStringLiteral("pid-novo"), kTestApp, QStringLiteral("mainWindow"),
                   QStringLiteral("Untitled — Kate"));
    relaunched.pid = 4242; // PID nunca é chave de correspondência.
    fixture.backend.deliverList({relaunched});

    QCOMPARE(fixture.backend.restoreCount, 1);
    QCOMPARE(fixture.backend.restoredLayout.windows.first().windowId, QStringLiteral("pid-novo"));
    fixture.backend.completeRestore({CapabilityStatus::Supported, {}, {}});
    QVERIFY2(fixture.service.layoutStatus().startsWith(QStringLiteral("Disposição reposta")),
             qPrintable(fixture.service.layoutStatus()));
}

void ActivationServiceTest::restoreSeveralWindowsOfSameApp() {
    RestoreFixture fixture;
    QString error;
    WindowRule mainRule =
        ruleFor(QStringLiteral("old-main"),
                identitySelector(kTestApp, QStringLiteral("mainWindow"),
                                 QStringLiteral("One — Kate"), QStringLiteral("old-main")));
    WindowRule documentRule =
        ruleFor(QStringLiteral("old-doc"),
                identitySelector(kTestApp, QStringLiteral("document"), QStringLiteral("Two — Kate"),
                                 QStringLiteral("old-doc")));
    documentRule.x = 100;
    WindowLayout layout;
    layout.id = QStringLiteral("layout-many");
    layout.windows = {mainRule, documentRule};
    QVERIFY2(fixture.seedLayout(layout, &error), qPrintable(error));

    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverList({
        liveWindow(QStringLiteral("new-doc"), kTestApp, QStringLiteral("document"),
                   QStringLiteral("Two — Kate")),
        liveWindow(QStringLiteral("new-main"), kTestApp, QStringLiteral("mainWindow"),
                   QStringLiteral("One — Kate")),
    });

    QCOMPARE(fixture.backend.restoreCount, 1);
    QCOMPARE(fixture.backend.restoredLayout.windows.size(), 2);
    QCOMPARE(fixture.backend.restoredLayout.windows.at(0).windowId, QStringLiteral("new-main"));
    QCOMPARE(fixture.backend.restoredLayout.windows.at(1).windowId, QStringLiteral("new-doc"));
    QCOMPARE(fixture.backend.restoredLayout.windows.at(1).x, 100);
    fixture.backend.completeRestore({CapabilityStatus::Supported, {}, {}});
    QVERIFY(fixture.service.layoutStatus().contains(QStringLiteral("2 janela(s)")));
}

void ActivationServiceTest::restoreWithDynamicTitleUsesStableRole() {
    RestoreFixture fixture;
    QString error;
    WindowLayout layout;
    layout.id = QStringLiteral("layout-dynamic");
    layout.windows = {
        ruleFor(QStringLiteral("old-id"),
                identitySelector(kTestApp, QStringLiteral("mainWindow"),
                                 QStringLiteral("Untitled — Kate"), QStringLiteral("old-id")))};
    QVERIFY2(fixture.seedLayout(layout, &error), qPrintable(error));

    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverList(
        {liveWindow(QStringLiteral("new-id"), kTestApp, QStringLiteral("mainWindow"),
                    QStringLiteral("Untitled (2) — Kate"))});

    QCOMPARE(fixture.backend.restoreCount, 1);
    QCOMPARE(fixture.backend.restoredLayout.windows.first().windowId, QStringLiteral("new-id"));
    fixture.backend.completeRestore({CapabilityStatus::Supported, {}, {}});
    QVERIFY2(fixture.service.layoutStatus().startsWith(QStringLiteral("Disposição reposta")),
             qPrintable(fixture.service.layoutStatus()));
}

void ActivationServiceTest::matchingIsDeterministic() {
    RestoreFixture fixture;
    QString error;
    WindowLayout layout;
    layout.id = QStringLiteral("layout-deterministic");
    layout.windows = {
        ruleFor(QStringLiteral("old-alpha"), identitySelector(kTestApp, {}, QStringLiteral("Alpha"),
                                                              QStringLiteral("old-alpha"))),
        ruleFor(QStringLiteral("old-beta"), identitySelector(kTestApp, {}, QStringLiteral("Beta"),
                                                             QStringLiteral("old-beta")))};
    QVERIFY2(fixture.seedLayout(layout, &error), qPrintable(error));

    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverList({
        liveWindow(QStringLiteral("w-beta"), kTestApp, {}, QStringLiteral("Beta")),
        liveWindow(QStringLiteral("w-alpha"), kTestApp, {}, QStringLiteral("Alpha")),
    });

    QCOMPARE(fixture.backend.restoreCount, 1);
    QCOMPARE(fixture.backend.restoredLayout.windows.at(0).windowId, QStringLiteral("w-alpha"));
    QCOMPARE(fixture.backend.restoredLayout.windows.at(1).windowId, QStringLiteral("w-beta"));
    fixture.backend.completeRestore({CapabilityStatus::Supported, {}, {}});
    QVERIFY(fixture.service.layoutStatus().startsWith(QStringLiteral("Disposição reposta")));
}

void ActivationServiceTest::globalAssignmentResolvesLocalTieDuringRestore() {
    RestoreFixture fixture;
    QString error;
    WindowSelector titleSelector;
    titleSelector.desktopFileName = kTestApp;
    titleSelector.normalizedTitle = normalizeTitle(QStringLiteral("Untitled — Kate"));
    titleSelector.titleKey = titleKeyFor(titleSelector.normalizedTitle);
    titleSelector.legacyWindowId = QStringLiteral("old-title");
    WindowSelector roleSelector =
        identitySelector(kTestApp, QStringLiteral("mainWindow"), QStringLiteral("Other — Kate"),
                         QStringLiteral("old-role"));
    WindowLayout layout;
    layout.id = QStringLiteral("layout-global-tie");
    layout.windows = {ruleFor(QStringLiteral("old-title"), titleSelector),
                      ruleFor(QStringLiteral("old-role"), roleSelector)};
    QVERIFY2(fixture.seedLayout(layout, &error), qPrintable(error));

    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverList({
        liveWindow(QStringLiteral("w-1"), kTestApp, QStringLiteral("mainWindow"),
                   QStringLiteral("Untitled — Kate")),
        liveWindow(QStringLiteral("w-2"), kTestApp, QStringLiteral("document"),
                   QStringLiteral("Untitled — Kate")),
    });

    QCOMPARE(fixture.backend.restoreCount, 1);
    QCOMPARE(fixture.backend.restoredLayout.windows.at(0).windowId, QStringLiteral("w-2"));
    QCOMPARE(fixture.backend.restoredLayout.windows.at(1).windowId, QStringLiteral("w-1"));
    fixture.backend.completeRestore({CapabilityStatus::Supported, {}, {}});
    QVERIFY2(fixture.service.layoutStatus().startsWith(QStringLiteral("Disposição reposta")),
             qPrintable(fixture.service.layoutStatus()));
}

void ActivationServiceTest::ambiguousMatchIsRejectedWithoutMovingWindows() {
    RestoreFixture fixture;
    QString error;
    WindowLayout layout;
    layout.id = QStringLiteral("layout-ambiguous");
    layout.windows = {
        ruleFor(QStringLiteral("old-id"),
                identitySelector(kTestApp, QStringLiteral("mainWindow"),
                                 QStringLiteral("One — Kate"), QStringLiteral("old-id")))};
    QVERIFY2(fixture.seedLayout(layout, &error), qPrintable(error));

    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverList({
        liveWindow(QStringLiteral("w-1"), kTestApp, QStringLiteral("mainWindow"),
                   QStringLiteral("One — Kate")),
        liveWindow(QStringLiteral("w-2"), kTestApp, QStringLiteral("mainWindow"),
                   QStringLiteral("Two — Kate")),
    });

    QTRY_VERIFY_WITH_TIMEOUT(fixture.service.layoutStatus().contains(QStringLiteral("ambígu")),
                             1000);
    QCOMPARE(fixture.backend.restoreCount, 0);
    QCOMPARE(fixture.service.layoutProgress(), QString());
}

void ActivationServiceTest::missingApplicationIsReportedExplicitly() {
    RestoreFixture fixture;
    QString error;
    WindowLayout layout;
    layout.id = QStringLiteral("layout-no-app");
    layout.windows = {
        ruleFor(QStringLiteral("old-id"),
                identitySelector(kTestApp, QStringLiteral("mainWindow"),
                                 QStringLiteral("Untitled — Kate"), QStringLiteral("old-id")))};
    QVERIFY2(fixture.seedLayout(layout, &error), qPrintable(error));

    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverList(
        {liveWindow(QStringLiteral("w-other"), kOtherApp, QStringLiteral("mainWindow"),
                    QStringLiteral("Untitled — Kate"))});

    QTRY_VERIFY_WITH_TIMEOUT(
        fixture.service.layoutStatus().contains(QStringLiteral("Aplicação em falta")), 1000);
    QVERIFY2(fixture.service.layoutStatus().contains(kTestApp),
             qPrintable(fixture.service.layoutStatus()));
    QCOMPARE(fixture.backend.restoreCount, 0);
}

void ActivationServiceTest::missingApplicationByResourceClassIsReportedExplicitly() {
    RestoreFixture fixture;
    QString error;
    WindowLayout layout;
    layout.id = QStringLiteral("layout-no-app-class");
    WindowSelector selector;
    selector.resourceClass = QStringLiteral("org.gnome.Calculator");
    selector.windowRole = QStringLiteral("main-window");
    selector.resourceName = QStringLiteral("gnome-calculator");
    layout.windows = {ruleFor(QStringLiteral("old-id"), selector)};
    QVERIFY2(fixture.seedLayout(layout, &error), qPrintable(error));

    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    WindowInfo other;
    other.id = QStringLiteral("w-other");
    other.resourceClass = QStringLiteral("org.gnome.Characters");
    other.windowRole = QStringLiteral("main-window");
    other.resourceName = QStringLiteral("gnome-characters");
    other.title = QStringLiteral("Characters");
    fixture.backend.deliverList({other});

    QTRY_VERIFY_WITH_TIMEOUT(
        fixture.service.layoutStatus().contains(QStringLiteral("Aplicação em falta")), 1000);
    QVERIFY2(fixture.service.layoutStatus().contains(QStringLiteral("org.gnome.Calculator")),
             qPrintable(fixture.service.layoutStatus()));
    QCOMPARE(fixture.backend.restoreCount, 0);
}

void ActivationServiceTest::restoreWithResourceClassFallbackIdentity() {
    RestoreFixture fixture;
    QString error;
    WindowSelector selector;
    selector.resourceClass = QStringLiteral("org.kde.kate");
    selector.windowRole = QStringLiteral("mainWindow");
    selector.normalizedTitle = normalizeTitle(QStringLiteral("Untitled — Kate"));
    selector.titleKey = titleKeyFor(selector.normalizedTitle);

    WindowLayout layout;
    layout.id = QStringLiteral("layout-class-fallback");
    layout.windows = {ruleFor(QStringLiteral("old-id"), selector)};
    QVERIFY2(fixture.seedLayout(layout, &error), qPrintable(error));

    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay()}});

    WindowInfo relaunched;
    relaunched.id = QStringLiteral("new-id");
    relaunched.pid = 9999;
    relaunched.resourceClass = QStringLiteral("org.kde.kate");
    relaunched.windowRole = QStringLiteral("mainWindow");
    relaunched.title = QStringLiteral("Untitled — Kate");
    relaunched.geometry = QRect(10, 20, 800, 600);
    relaunched.desktop = 1;
    relaunched.screen = 0;
    relaunched.normalWindow = true;
    relaunched.transient = false;
    fixture.backend.deliverList({relaunched});

    QCOMPARE(fixture.backend.restoreCount, 1);
    QCOMPARE(fixture.backend.restoredLayout.windows.first().windowId, QStringLiteral("new-id"));
    fixture.backend.completeRestore({CapabilityStatus::Supported, {}, {}});
    QVERIFY2(fixture.service.layoutStatus().startsWith(QStringLiteral("Disposição reposta")),
             qPrintable(fixture.service.layoutStatus()));
}

void ActivationServiceTest::conflictingDesktopFileNameNeverMovedEvenWithUserRule() {
    RestoreFixture fixture;
    QString error;
    WindowSelector selector;
    selector.desktopFileName = QStringLiteral("org.kde.kate");
    selector.resourceClass = QStringLiteral("shared-class");
    selector.windowRole = QStringLiteral("mainwindow");
    selector.userRuleId = QStringLiteral("rule-1");

    WindowLayout layout;
    layout.id = QStringLiteral("layout-conflict-rule");
    layout.windows = {ruleFor(QStringLiteral("old-id"), selector)};
    QVERIFY2(fixture.seedLayout(layout, &error), qPrintable(error));

    UserMatchRule rule;
    rule.id = QStringLiteral("rule-1");
    rule.workspaceId = fixture.workspaceId;
    rule.resourceClass = QStringLiteral("shared-class");
    rule.windowRole = QStringLiteral("mainwindow");
    rule.enabled = true;
    QVERIFY2(fixture.repository.saveUserRule(rule, &error), qPrintable(error));

    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay()}});

    WindowInfo conflicting =
        liveWindow(QStringLiteral("new-id"), QStringLiteral("org.gnome.gedit"),
                   QStringLiteral("mainwindow"), QStringLiteral("Conflicting"));
    conflicting.resourceClass = QStringLiteral("shared-class");
    fixture.backend.deliverList({conflicting});

    QTRY_VERIFY_WITH_TIMEOUT(!fixture.service.layoutStatus().isEmpty(), 1000);
    QCOMPARE(fixture.backend.restoreCount, 0);
    QVERIFY2(!fixture.service.layoutStatus().startsWith(QStringLiteral("Disposição reposta")),
             qPrintable(fixture.service.layoutStatus()));
}

void ActivationServiceTest::missingWindowIsReportedExplicitly() {
    RestoreFixture fixture;
    QString error;
    WindowLayout layout;
    layout.id = QStringLiteral("layout-no-window");
    layout.windows = {
        ruleFor(QStringLiteral("old-id"),
                identitySelector(kTestApp, QStringLiteral("mainWindow"),
                                 QStringLiteral("Untitled — Kate"), QStringLiteral("old-id")))};
    QVERIFY2(fixture.seedLayout(layout, &error), qPrintable(error));

    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverList(
        {liveWindow(QStringLiteral("w-dialog"), kTestApp, QStringLiteral("dialog"),
                    QStringLiteral("Outro documento — Kate"))});

    QTRY_VERIFY_WITH_TIMEOUT(
        fixture.service.layoutStatus().contains(QStringLiteral("Janela em falta")), 1000);
    QVERIFY(
        fixture.service.layoutStatus().contains(normalizeTitle(QStringLiteral("Untitled — Kate"))));
    QVERIFY(!fixture.service.layoutStatus().contains(QStringLiteral("old-id")));
    QCOMPARE(fixture.backend.restoreCount, 0);
}

void ActivationServiceTest::lateWindowStartIsTrackedWithoutBlocking() {
    RestoreFixture fixture;
    QString error;
    WindowLayout layout;
    layout.id = QStringLiteral("layout-late");
    layout.windows = {
        ruleFor(QStringLiteral("old-id"),
                identitySelector(kTestApp, QStringLiteral("mainWindow"),
                                 QStringLiteral("Late — Kate"), QStringLiteral("old-id")))};
    QVERIFY2(fixture.seedLayout(layout, &error), qPrintable(error));

    QSignalSpy progressSpy(&fixture.service, &ActivationService::layoutProgressChanged);
    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverList({});
    QCOMPARE(fixture.service.layoutProgress(), QStringLiteral("Janelas: 0/1"));
    QCOMPARE(fixture.backend.restoreCount, 0);

    fixture.backend.emitAdded(liveWindow(QStringLiteral("w-late"), kTestApp,
                                         QStringLiteral("mainWindow"),
                                         QStringLiteral("Late — Kate")));

    QCOMPARE(fixture.service.layoutProgress(), QString());
    QVERIFY(progressSpy.count() >= 2);
    QCOMPARE(fixture.backend.restoreCount, 1);
    QCOMPARE(fixture.backend.restoredLayout.windows.first().windowId, QStringLiteral("w-late"));
    fixture.backend.completeRestore({CapabilityStatus::Supported, {}, {}});
    QVERIFY(fixture.service.layoutStatus().startsWith(QStringLiteral("Disposição reposta")));
}

void ActivationServiceTest::cancelWhileWaitingClearsReasonAndProgress() {
    RestoreFixture fixture;
    QString error;
    WindowLayout layout;
    layout.id = QStringLiteral("layout-cancel");
    layout.windows = {
        ruleFor(QStringLiteral("old-id"),
                identitySelector(kTestApp, QStringLiteral("mainWindow"),
                                 QStringLiteral("Late — Kate"), QStringLiteral("old-id")))};
    QVERIFY2(fixture.seedLayout(layout, &error), qPrintable(error));

    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverList({});
    QCOMPARE(fixture.service.layoutProgress(), QStringLiteral("Janelas: 0/1"));
    fixture.service.cancelActivation();

    QCOMPARE(fixture.service.layoutProgress(), QString());
    QVERIFY2(fixture.service.layoutStatus().contains(QStringLiteral("cancelado")),
             qPrintable(fixture.service.layoutStatus()));
    fixture.backend.emitAdded(liveWindow(QStringLiteral("w-late"), kTestApp,
                                         QStringLiteral("mainWindow"),
                                         QStringLiteral("Late — Kate")));
    QTest::qWait(80); // O timeout cancelado não pode reaparecer.
    QCOMPARE(fixture.backend.restoreCount, 0);
    QVERIFY(fixture.service.layoutStatus().contains(QStringLiteral("cancelado")));
}

void ActivationServiceTest::missingMonitorIsReportedExplicitly() {
    RestoreFixture fixture;
    QString error;
    WindowSelector selector =
        identitySelector(kTestApp, QStringLiteral("mainWindow"), QStringLiteral("Monitor — Kate"),
                         QStringLiteral("old-id"));
    selector.outputName = QStringLiteral("DP-2");
    selector.outputSerial = QStringLiteral("serial-2");
    WindowLayout layout;
    layout.id = QStringLiteral("layout-monitor");
    layout.windows = {ruleFor(QStringLiteral("old-id"), selector)};
    QVERIFY2(fixture.seedLayout(layout, &error), qPrintable(error));

    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverList(
        {liveWindow(QStringLiteral("w-1"), kTestApp, QStringLiteral("mainWindow"),
                    QStringLiteral("Monitor — Kate"))});
    QCOMPARE(fixture.backend.restoreCount, 1);
    const WindowProtocol::WindowTarget target =
        WindowProtocol::targetFromRule(fixture.backend.restoredLayout.windows.first());
    QCOMPARE(target.outputName, QStringLiteral("DP-2"));
    QCOMPARE(target.outputSerial, QStringLiteral("serial-2"));

    // Consome a resposta real do script (status "unavailable" + identificador estruturado).
    WindowProtocol::Result scriptResult;
    scriptResult.id = QStringLiteral("req-monitor");
    scriptResult.status = CapabilityStatus::Unavailable;
    scriptResult.unavailableMonitors = {QStringLiteral("serial-2")};
    const QJsonObject response = WindowProtocol::toJson(scriptResult);
    QCOMPARE(response.value(QStringLiteral("status")).toString(), QStringLiteral("unavailable"));
    const std::optional<WindowProtocol::Result> parsed =
        WindowProtocol::resultFromJson(response, &error);
    QVERIFY2(parsed.has_value(), qPrintable(error));
    const BackendResult backendResult = WindowProtocol::toBackendResult(*parsed);
    QCOMPARE(backendResult.status, CapabilityStatus::Unavailable);
    fixture.backend.completeRestore(backendResult);

    QVERIFY2(fixture.service.layoutStatus().contains(QStringLiteral("unavailable")),
             qPrintable(fixture.service.layoutStatus()));
    QVERIFY(fixture.service.layoutStatus().contains(QStringLiteral("monitor alvo não existe")));
    QVERIFY(fixture.service.layoutStatus().contains(QStringLiteral("serial-2")));
    QVERIFY(!fixture.service.layoutStatus().startsWith(QStringLiteral("Disposição reposta")));
}

void ActivationServiceTest::reentrantRestoreDoesNotReportPreviousCancellation() {
    RestoreFixture fixture;
    QString error;
    WindowLayout layout;
    layout.id = QStringLiteral("layout-reentrant");
    layout.windows = {
        ruleFor(QStringLiteral("old-id"),
                identitySelector(kTestApp, QStringLiteral("mainWindow"),
                                 QStringLiteral("Primeira — Kate"), QStringLiteral("old-id")))};
    QVERIFY2(fixture.seedLayout(layout, &error), qPrintable(error));

    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverList({});
    QCOMPARE(fixture.service.layoutProgress(), QStringLiteral("Janelas: 0/1"));

    // O 'finished(false, "cancelado")' do tracker anterior não pode chegar ao novo pedido.
    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    QVERIFY2(!fixture.service.layoutStatus().contains(QStringLiteral("cancelado")),
             qPrintable(fixture.service.layoutStatus()));
    QVERIFY2(!fixture.service.layoutStatus().contains(QStringLiteral("Falha ao repor")),
             qPrintable(fixture.service.layoutStatus()));
    QCOMPARE(fixture.backend.restoreCount, 0);
    QCOMPARE(fixture.backend.listCount, 2);

    fixture.backend.deliverList(
        {liveWindow(QStringLiteral("w-new"), kTestApp, QStringLiteral("mainWindow"),
                    QStringLiteral("Primeira — Kate"))});
    QCOMPARE(fixture.backend.restoreCount, 1);
    fixture.backend.completeRestore({CapabilityStatus::Supported, {}, {}});
    QVERIFY2(fixture.service.layoutStatus().startsWith(QStringLiteral("Disposição reposta")),
             qPrintable(fixture.service.layoutStatus()));
}

void ActivationServiceTest::weakAndProbableMatchesDoNotMoveWindows() {
    RestoreFixture fixture;
    QString error;
    WindowSelector probableSelector;
    probableSelector.desktopFileName = kTestApp;
    probableSelector.windowRole = QStringLiteral("mainWindow");
    probableSelector.ordinal = 0;
    WindowSelector weakSelector;
    weakSelector.normalizedTitle = normalizeTitle(QStringLiteral("Weak title"));
    weakSelector.titleKey = titleKeyFor(weakSelector.normalizedTitle);

    WindowLayout layout;
    layout.id = QStringLiteral("layout-weak-probable");
    layout.windows = {ruleFor(QStringLiteral("old-probable"), probableSelector),
                      ruleFor(QStringLiteral("old-weak"), weakSelector)};
    QVERIFY2(fixture.seedLayout(layout, &error), qPrintable(error));

    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverList({
        liveWindow(QStringLiteral("w-probable"), kTestApp, QStringLiteral("mainWindow"),
                   QStringLiteral("Outro documento — Kate")),
        liveWindow(QStringLiteral("w-weak"), kOtherApp, QStringLiteral("dialog"),
                   QStringLiteral("Weak title")),
    });

    QTRY_VERIFY_WITH_TIMEOUT(
        fixture.service.layoutStatus().contains(QStringLiteral("Janela em falta")), 1000);
    QVERIFY2(fixture.service.layoutStatus().contains(QStringLiteral("mainWindow")),
             qPrintable(fixture.service.layoutStatus()));
    QVERIFY2(fixture.service.layoutStatus().contains(normalizeTitle(QStringLiteral("Weak title"))),
             qPrintable(fixture.service.layoutStatus()));
    QCOMPARE(fixture.backend.restoreCount, 0);
    QCOMPARE(fixture.service.layoutProgress(), QString());
}

void ActivationServiceTest::schema1ImportRestoresViaLegacyIdentity() {
    RestoreFixture fixture;
    const QString importedId = QStringLiteral("ws-imported");
    Workspace workspace;
    workspace.id = importedId;
    workspace.name = QStringLiteral("Importado");
    workspace.createdAt =
        QDateTime::fromString(QStringLiteral("2026-01-02T03:04:05.000Z"), Qt::ISODateWithMs);
    workspace.updatedAt = workspace.createdAt;
    WindowLayout layout;
    layout.id = QStringLiteral("layout-import");
    layout.windows = {ruleFor(QStringLiteral("old-id"), {})};
    QJsonObject root = WorkspaceSerializer::exportWorkspace(workspace, {}, layout, {}, {}, {});
    root.insert(QStringLiteral("schemaVersion"), 1);
    QJsonObject importedWorkspace = root.value(QStringLiteral("workspace")).toObject();
    importedWorkspace.remove(QStringLiteral("profiles"));
    importedWorkspace.remove(QStringLiteral("matchRules"));
    QJsonObject importedLayout = importedWorkspace.value(QStringLiteral("windowLayout")).toObject();
    QJsonArray windows = importedLayout.value(QStringLiteral("windows")).toArray();
    QJsonObject window = windows.at(0).toObject();
    window.remove(QStringLiteral("selector"));
    windows.replace(0, window);
    importedLayout.insert(QStringLiteral("windows"), windows);
    importedWorkspace.insert(QStringLiteral("windowLayout"), importedLayout);
    root.insert(QStringLiteral("workspace"), importedWorkspace);
    const QByteArray data = QJsonDocument(root).toJson(QJsonDocument::Compact);

    QString error;
    QVERIFY2(WorkspaceSerializer::validate(data, &error), qPrintable(error));
    QVERIFY2(WorkspaceSerializer::importWorkspace(data, &fixture.repository, &error).has_value(),
             qPrintable(error));
    const auto stored = fixture.repository.windowLayout(importedId, &error);
    QVERIFY2(stored.has_value(), qPrintable(error));
    QCOMPARE(stored->windows.first().selector.legacyWindowId, QStringLiteral("old-id"));

    fixture.service.restoreWorkspaceLayout(importedId);
    fixture.backend.deliverList(
        {liveWindow(QStringLiteral("old-id"), kTestApp, QStringLiteral("mainWindow"),
                    QStringLiteral("Qualquer título"))});
    QCOMPARE(fixture.backend.restoreCount, 1);
    QCOMPARE(fixture.backend.restoredLayout.windows.first().windowId, QStringLiteral("old-id"));
}

void ActivationServiceTest::migration4AddsSelectorsAndRollsBack() {
    QTemporaryDir migratedDirectory;
    const QString migratedPath = migratedDirectory.filePath(QStringLiteral("migrated.sqlite3"));
    createV3LayoutDatabase(migratedPath, false);
    {
        QString error;
        Database database(migratedPath);
        WorkspaceRepository repository(&database);
        QVERIFY2(repository.initialize(&error), qPrintable(error));
        const auto layout = repository.windowLayout(QStringLiteral("legacy-id"), &error);
        QVERIFY2(layout.has_value(), qPrintable(error));
        QCOMPARE(layout->windows.first().selector.legacyWindowId, QStringLiteral("0xabc"));
        QCOMPARE(layout->windows.first().x, 10);
        QSqlQuery query(database.database());
        QVERIFY(query.exec(QStringLiteral("SELECT identity_version FROM window_layouts "
                                          "WHERE id = 'legacy-layout'")));
        QVERIFY(query.next());
        QCOMPARE(query.value(0).toInt(), 1);
    }

    QTemporaryDir blockedDirectory;
    const QString blockedPath = blockedDirectory.filePath(QStringLiteral("blocked.sqlite3"));
    createV3LayoutDatabase(blockedPath, true);
    {
        QString error;
        Database database(blockedPath);
        QVERIFY(!database.initialize(&error));
        QVERIFY2(error.contains(QStringLiteral("reescrita bloqueada")), qPrintable(error));
        QSqlQuery query(database.database());
        QVERIFY(query.exec(QStringLiteral("SELECT COUNT(*) FROM schema_migrations")));
        QVERIFY(query.next());
        QCOMPARE(query.value(0).toInt(), 3); // A migração 4 foi revertida.
    }
}

void ActivationServiceTest::originalInstanceKeepsLegacyBehaviour() {
    RestoreFixture fixture;
    QString error;
    WindowLayout layout;
    layout.id = QStringLiteral("layout-legacy");
    layout.windows = {ruleFor(QStringLiteral("janela-viva"), {})};
    QVERIFY2(fixture.seedLayout(layout, &error), qPrintable(error));

    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);

    // Layouts sem identidade estável mantêm o caminho directo por windowId.
    QCOMPARE(fixture.backend.listCount, 0);
    QCOMPARE(fixture.backend.restoreCount, 1);
    QCOMPARE(fixture.backend.restoredLayout.windows.first().windowId,
             QStringLiteral("janela-viva"));
    fixture.backend.completeRestore({CapabilityStatus::Supported, {}, {}});
    QVERIFY(fixture.service.layoutStatus().startsWith(QStringLiteral("Disposição reposta")));
}

void ActivationServiceTest::userRuleIdLabelIsNotATrustSignal() {
    RestoreFixture fixture;
    QString error;
    WindowSelector selector;
    selector.desktopFileName = kTestApp;
    selector.normalizedTitle = normalizeTitle(QStringLiteral("Esperada — Kate"));
    selector.userRuleId = QStringLiteral("regra-1"); // apenas etiqueta, sem regras fornecidas
    WindowLayout layout;
    layout.id = QStringLiteral("layout-label-only");
    layout.windows = {ruleFor(QStringLiteral("old-id"), selector)};
    QVERIFY2(fixture.seedLayout(layout, &error), qPrintable(error));

    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverList(
        {liveWindow(QStringLiteral("w-1"), kTestApp, QStringLiteral("mainWindow"),
                    QStringLiteral("Qualquer título"))});

    QTRY_VERIFY_WITH_TIMEOUT(
        fixture.service.layoutStatus().contains(QStringLiteral("Janela em falta")), 1000);
    QCOMPARE(fixture.backend.restoreCount, 0);
}

void ActivationServiceTest::legacyExactStillWorksWithUserRuleLabel() {
    RestoreFixture fixture;
    QString error;
    WindowSelector selector =
        identitySelector(kTestApp, QStringLiteral("mainWindow"), QStringLiteral("Untitled — Kate"),
                         QStringLiteral("old-id"));
    selector.userRuleId = QStringLiteral("regra-1"); // etiqueta sem regra correspondente
    WindowLayout layout;
    layout.id = QStringLiteral("layout-label-legacy");
    layout.windows = {ruleFor(QStringLiteral("old-id"), selector)};
    QVERIFY2(fixture.seedLayout(layout, &error), qPrintable(error));

    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverList(
        {liveWindow(QStringLiteral("new-id"), kTestApp, QStringLiteral("mainWindow"),
                    QStringLiteral("Outro título"))});

    QCOMPARE(fixture.backend.restoreCount, 1);
    QCOMPARE(fixture.backend.restoredLayout.windows.first().windowId, QStringLiteral("new-id"));
    fixture.backend.completeRestore({CapabilityStatus::Supported, {}, {}});
    QVERIFY(fixture.service.layoutStatus().startsWith(QStringLiteral("Disposição reposta")));
}

void ActivationServiceTest::captureUpdatesCurrentProfileWithoutDeletingOthers() {
    RestoreFixture fixture;
    QString error;
    LayoutProfile other =
        profileFor(QStringLiteral("outro"), QStringLiteral("serial-9"),
                   ruleFor(QStringLiteral("old-other"), identitySelector(kOtherApp, {}, {}, {})));
    other.outputKey = QStringLiteral("HDMI-1");
    QVERIFY2(fixture.repository.saveProfile(other, &error), qPrintable(error));

    fixture.service.captureWorkspaceLayout(fixture.workspaceId);
    QCOMPARE(fixture.backend.displayListCount, 1);
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay()}});
    WindowInfo captured =
        liveWindow(QStringLiteral("old-id"), kTestApp, QStringLiteral("mainWindow"),
                   QStringLiteral("One — Kate"), QStringLiteral("eDP-1"));
    captured.outputSerial = QStringLiteral("serial-1");
    captured.geometry = QRect(30, 40, 900, 700);
    captured.desktop = 2;
    QCOMPARE(fixture.backend.captureCount, 1);
    fixture.backend.completeCapture({CapabilityStatus::Supported, {}, {captured}});
    QCOMPARE(fixture.backend.displayListCount, 2);
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay()}});
    QVERIFY2(fixture.service.layoutStatus().startsWith(QStringLiteral("Disposição guardada")),
             qPrintable(fixture.service.layoutStatus()));

    QList<LayoutProfile> profiles = fixture.repository.profiles(fixture.workspaceId, &error);
    QCOMPARE(profiles.size(), 2);
    LayoutProfile updated;
    for (const LayoutProfile& profile : profiles) {
        if (profile.id == other.id) {
            QCOMPARE(profile.outputSerial, QStringLiteral("serial-9"));
        } else {
            updated = profile;
        }
    }
    QVERIFY(!updated.id.isEmpty());
    QVERIFY(updated.id != other.id);
    QVERIFY(updated.isDefault);
    QCOMPARE(updated.outputKey, QStringLiteral("eDP-1"));
    QCOMPARE(updated.outputSerial, QStringLiteral("serial-1"));
    QCOMPARE(updated.width, 1920);
    QCOMPARE(updated.height, 1080);
    QCOMPARE(updated.scalePercent, 125);
    QCOMPARE(updated.rules.size(), 1);
    QCOMPARE(updated.rules.first().x, 30);
    QCOMPARE(updated.rules.first().desktop, 2);

    // Uma recaptura da mesma topologia actualiza o perfil existente, sem criar outro.
    fixture.service.captureWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay()}});
    captured.geometry = QRect(50, 60, 1000, 720);
    fixture.backend.completeCapture({CapabilityStatus::Supported, {}, {captured}});
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay()}});
    QVERIFY2(fixture.service.layoutStatus().contains(QStringLiteral("substituídas pela recaptura")),
             qPrintable(fixture.service.layoutStatus()));

    profiles = fixture.repository.profiles(fixture.workspaceId, &error);
    QCOMPARE(profiles.size(), 2);
    for (const LayoutProfile& profile : profiles) {
        if (profile.id == updated.id) {
            QCOMPARE(profile.rules.size(), 1);
            QCOMPARE(profile.rules.first().x, 50);
            QCOMPARE(profile.rules.first().y, 60);
        }
    }
}

void ActivationServiceTest::autoRestoreSelectsCompatibleProfileAndMapsDesktop() {
    RestoreFixture fixture;
    QString error;
    WindowRule rule =
        ruleFor(QStringLiteral("old-id"),
                identitySelector(kTestApp, QStringLiteral("mainWindow"),
                                 QStringLiteral("One — Kate"), QStringLiteral("old-id")));
    rule.desktop = 2;
    LayoutProfile compatible =
        profileFor(QStringLiteral("compat"), QStringLiteral("serial-1"), rule);
    LayoutProfile incompatible =
        profileFor(QStringLiteral("wrong"), QStringLiteral("serial-2"), rule, true);
    incompatible.width = 1280;
    QVERIFY2(fixture.repository.saveProfile(compatible, &error), qPrintable(error));
    QVERIFY2(fixture.repository.saveProfile(incompatible, &error), qPrintable(error));

    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    QCOMPARE(fixture.backend.displayListCount, 1);
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay(3)}});
    QCOMPARE(fixture.backend.listCount, 1);
    fixture.backend.deliverList(
        {liveWindow(QStringLiteral("new-id"), kTestApp, QStringLiteral("mainWindow"),
                    QStringLiteral("One — Kate"), QStringLiteral("eDP-1"))});

    QCOMPARE(fixture.backend.restoreCount, 1);
    QCOMPARE(fixture.backend.restoredLayout.id, QStringLiteral("compat"));
    QCOMPARE(fixture.backend.restoredLayout.windows.size(), 1);
    QCOMPARE(fixture.backend.restoredLayout.windows.first().windowId, QStringLiteral("new-id"));
    QCOMPARE(fixture.backend.restoredLayout.windows.first().desktop, 2);
    fixture.backend.completeRestore({CapabilityStatus::Supported, {}, {}});
    QVERIFY(fixture.service.layoutStatus().startsWith(QStringLiteral("Disposição reposta")));
}

void ActivationServiceTest::incompatibleProfileIsRefusedWithExplicitReasons() {
    RestoreFixture fixture;
    QString error;
    WindowRule rule =
        ruleFor(QStringLiteral("old-id"),
                identitySelector(kTestApp, QStringLiteral("mainWindow"),
                                 QStringLiteral("One — Kate"), QStringLiteral("old-id")));
    rule.desktop = 7;
    LayoutProfile profile =
        profileFor(QStringLiteral("bad"), QStringLiteral("serial-1"), rule, true);
    profile.width = 1280;
    QVERIFY2(fixture.repository.saveProfile(profile, &error), qPrintable(error));

    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay()}});

    QCOMPARE(fixture.backend.restoreCount, 0);
    QCOMPARE(fixture.backend.listCount, 0);
    QCOMPARE(fixture.service.layoutProgress(), QString());
    const QString status = fixture.service.layoutStatus();
    QVERIFY2(status.contains(QStringLiteral("resolução")), qPrintable(status));
    QVERIFY2(status.contains(QStringLiteral("desktop")), qPrintable(status));
}

void ActivationServiceTest::ambiguityAndManualProfileRetryAfterEdit() {
    RestoreFixture fixture;
    QString error;
    WindowRule firstRule =
        ruleFor(QStringLiteral("old-a"),
                identitySelector(kTestApp, QStringLiteral("mainWindow"),
                                 QStringLiteral("One — Kate"), QStringLiteral("old-a")));
    WindowRule secondRule =
        ruleFor(QStringLiteral("old-b"),
                identitySelector(kTestApp, QStringLiteral("mainWindow"),
                                 QStringLiteral("Two — Kate"), QStringLiteral("old-b")));
    LayoutProfile first =
        profileFor(QStringLiteral("first"), QStringLiteral("serial-1"), firstRule);
    LayoutProfile second =
        profileFor(QStringLiteral("second"), QStringLiteral("serial-1"), secondRule);
    first.width = 1280;
    second.width = 1280;
    QVERIFY2(fixture.repository.saveProfile(first, &error), qPrintable(error));
    QVERIFY2(fixture.repository.saveProfile(second, &error), qPrintable(error));

    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay()}});
    QCOMPARE(fixture.backend.restoreCount, 0);
    QVERIFY(fixture.service.layoutStatus().contains(QStringLiteral("resolução")));

    first.width = 1920;
    second.width = 1920;
    QVERIFY2(fixture.repository.saveProfile(first, &error), qPrintable(error));
    QVERIFY2(fixture.repository.saveProfile(second, &error), qPrintable(error));

    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay()}});
    QCOMPARE(fixture.backend.restoreCount, 0);
    QVERIFY2(fixture.service.layoutStatus().contains(QStringLiteral("ambígua")),
             qPrintable(fixture.service.layoutStatus()));

    fixture.service.restoreWorkspaceLayoutForProfile(fixture.workspaceId, QStringLiteral("second"));
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay()}});
    fixture.backend.deliverList(
        {liveWindow(QStringLiteral("new-b"), kTestApp, QStringLiteral("mainWindow"),
                    QStringLiteral("Two — Kate"), QStringLiteral("eDP-1"))});
    QCOMPARE(fixture.backend.restoreCount, 1);
    QCOMPARE(fixture.backend.restoredLayout.id, QStringLiteral("second"));
    QCOMPARE(fixture.backend.restoredLayout.windows.first().windowId, QStringLiteral("new-b"));

    fixture.service.restoreWorkspaceLayoutForProfile(fixture.workspaceId,
                                                     QStringLiteral("inexistente"));
    QVERIFY2(fixture.service.layoutStatus().contains(QStringLiteral("não existe")),
             qPrintable(fixture.service.layoutStatus()));
    QCOMPARE(fixture.backend.restoreCount, 1);
}

void ActivationServiceTest::ruleWithMissingMonitorRefusesRestore() {
    RestoreFixture fixture;
    QString error;
    WindowSelector selector =
        identitySelector(kTestApp, QStringLiteral("mainWindow"), QStringLiteral("One — Kate"),
                         QStringLiteral("old-id"));
    selector.outputName = QStringLiteral("HDMI-9");
    selector.outputSerial = QStringLiteral("serial-ausente");
    LayoutProfile profile = profileFor(QStringLiteral("monitor"), QStringLiteral("serial-1"),
                                       ruleFor(QStringLiteral("old-id"), selector), true);
    QVERIFY2(fixture.repository.saveProfile(profile, &error), qPrintable(error));

    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay()}});
    QCOMPARE(fixture.backend.restoreCount, 0);
    const QString status = fixture.service.layoutStatus();
    QVERIFY2(status.contains(QStringLiteral("serial-ausente")), qPrintable(status));
    QVERIFY2(status.contains(QStringLiteral("ausente")), qPrintable(status));
}

void ActivationServiceTest::desktopCountIsAuthoritativeAtRestore() {
    RestoreFixture fixture;
    QString error;
    WindowRule rule =
        ruleFor(QStringLiteral("old-id"),
                identitySelector(kTestApp, QStringLiteral("mainWindow"),
                                 QStringLiteral("One — Kate"), QStringLiteral("old-id")));
    rule.desktop = 2;
    QVERIFY2(
        fixture.repository.saveProfile(
            profileFor(QStringLiteral("desktops"), QStringLiteral("serial-1"), rule, true), &error),
        qPrintable(error));

    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay(3)}});
    fixture.backend.deliverList(
        {liveWindow(QStringLiteral("new-id"), kTestApp, QStringLiteral("mainWindow"),
                    QStringLiteral("One — Kate"), QStringLiteral("eDP-1"))});
    QCOMPARE(fixture.backend.restoreCount, 1);
    QCOMPARE(fixture.backend.restoredLayout.windows.first().desktop, 2);

    // O valor corrente do compositor, não a cópia guardada no perfil, decide a compatibilidade.
    DisplayInfo reduced = laptopDisplay(1);
    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {reduced}});
    QCOMPARE(fixture.backend.restoreCount, 1);
    QVERIFY2(fixture.service.layoutStatus().contains(QStringLiteral("desktop")),
             qPrintable(fixture.service.layoutStatus()));
}

void ActivationServiceTest::zeroRuleProfileIsANoOp() {
    RestoreFixture fixture;
    QString error;
    LayoutProfile profile =
        profileFor(QStringLiteral("vazio"), QStringLiteral("serial-1"), {}, true);
    profile.rules.clear();
    QVERIFY2(fixture.repository.saveProfile(profile, &error), qPrintable(error));

    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay()}});
    QCOMPARE(fixture.backend.restoreCount, 0);
    QCOMPARE(fixture.backend.listCount, 0);
    QVERIFY2(fixture.service.layoutStatus().contains(QStringLiteral("sem regras")),
             qPrintable(fixture.service.layoutStatus()));
}

void ActivationServiceTest::userRulesArePassedToMatcher() {
    RestoreFixture fixture;
    QString error;
    WindowSelector selector;
    selector.resourceClass = kTestApp;
    selector.userRuleId = QStringLiteral("regra-1");
    selector.outputName = QStringLiteral("eDP-1");
    selector.outputSerial = QStringLiteral("serial-1");
    QVERIFY2(fixture.repository.saveProfile(
                 profileFor(QStringLiteral("regras"), QStringLiteral("serial-1"),
                            ruleFor(QStringLiteral("old-id"), selector), true),
                 &error),
             qPrintable(error));
    const WindowInfo live =
        liveWindow(QStringLiteral("w-1"), kTestApp, QStringLiteral("mainWindow"),
                   QStringLiteral("Esperada — Kate"), QStringLiteral("eDP-1"));

    // Sem a regra do utilizador a janela não é uma correspondência segura.
    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay()}});
    fixture.backend.deliverList({live});
    QCOMPARE(fixture.backend.restoreCount, 0);

    UserMatchRule userRule;
    userRule.id = QStringLiteral("regra-1");
    userRule.workspaceId = fixture.workspaceId;
    userRule.desktopFileName = kTestApp;
    userRule.normalizedTitle = normalizeTitle(QStringLiteral("Esperada — Kate"));
    QVERIFY2(fixture.repository.saveUserRule(userRule, &error), qPrintable(error));

    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay()}});
    fixture.backend.deliverList({live});
    QCOMPARE(fixture.backend.restoreCount, 1);
    QCOMPARE(fixture.backend.restoredLayout.windows.first().windowId, QStringLiteral("w-1"));
}

void ActivationServiceTest::savedUserRuleIdIsConsumedByMatcher() {
    RestoreFixture fixture;
    QString error;
    WindowSelector selector;
    selector.desktopFileName = kTestApp;
    selector.userRuleId = QStringLiteral("regra-1");
    QVERIFY2(fixture.repository.saveProfile(
                 profileFor(QStringLiteral("ligacao"), QStringLiteral("serial-1"),
                            ruleFor(QStringLiteral("old-id"), selector), true),
                 &error),
             qPrintable(error));
    UserMatchRule userRule;
    userRule.id = QStringLiteral("regra-1");
    userRule.workspaceId = fixture.workspaceId;
    userRule.desktopFileName = kTestApp;
    userRule.resourceClass = kTestApp;
    userRule.windowRole = QStringLiteral("mainWindow");
    QVERIFY2(fixture.repository.saveUserRule(userRule, &error), qPrintable(error));

    const QList<LayoutProfile> stored = fixture.repository.profiles(fixture.workspaceId, &error);
    QCOMPARE(stored.size(), 1);
    QCOMPARE(stored.constFirst().rules.constFirst().selector.userRuleId, QStringLiteral("regra-1"));
    const QList<UserMatchRule> rules = fixture.repository.userRules(fixture.workspaceId, &error);

    const WindowInfo window =
        liveWindow(QStringLiteral("w-1"), kTestApp, QStringLiteral("mainWindow"),
                   QStringLiteral("One — Kate"), QStringLiteral("eDP-1"));
    const QList<WindowMatch> matches =
        WindowMatcher::match({stored.constFirst().rules.constFirst().selector}, {window}, rules);
    QCOMPARE(matches.size(), 1);
    QCOMPARE(matches.constFirst().confidence, MatchConfidence::High);
    QCOMPARE(matches.constFirst().matchedWindowId, QStringLiteral("w-1"));
    QCOMPARE(matches.constFirst().reason, QStringLiteral("user-rule:regra-1"));
}

void ActivationServiceTest::automaticActivationUsesOnlyAutoSelection() {
    RestoreFixture fixture;
    QString error;
    WindowRule rule =
        ruleFor(QStringLiteral("old-id"),
                identitySelector(kTestApp, QStringLiteral("mainWindow"),
                                 QStringLiteral("One — Kate"), QStringLiteral("old-id")));
    QVERIFY2(
        fixture.repository.saveProfile(
            profileFor(QStringLiteral("auto"), QStringLiteral("serial-1"), rule, true), &error),
        qPrintable(error));
    QVERIFY2(
        fixture.repository.addLaunchEntry(fixture.workspaceId,
                                          entry(QStringLiteral("a"), QStringLiteral("one.desktop"),
                                                QStringLiteral("application")),
                                          &error),
        qPrintable(error));
    fixture.launcher.scripted = {{LaunchStatus::Launched, QStringLiteral("iniciado")}};

    fixture.service.activateWorkspace(fixture.workspaceId);
    QCOMPARE(fixture.launcher.launchCount, 1);
    QTRY_COMPARE(fixture.backend.displayListCount, 1);
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay()}});
    QTRY_COMPARE(fixture.backend.listCount, 1);
    fixture.backend.deliverList(
        {liveWindow(QStringLiteral("new-id"), kTestApp, QStringLiteral("mainWindow"),
                    QStringLiteral("One — Kate"), QStringLiteral("eDP-1"))});
    QTRY_COMPARE(fixture.backend.restoreCount, 1);
    fixture.backend.completeRestore({CapabilityStatus::Supported, {}, {}});
    QTRY_VERIFY2(
        fixture.service.resultList().join(u'\n').contains(QStringLiteral("Disposição reposta")),
        qPrintable(fixture.service.resultList().join(u'\n')));
}

void ActivationServiceTest::captureTwoMonitorsCreatesOneProfileWithAllDisplays() {
    RestoreFixture fixture;
    QString error;

    fixture.service.captureWorkspaceLayout(fixture.workspaceId);
    QCOMPARE(fixture.backend.displayListCount, 1);
    QList<DisplayInfo> displays{laptopDisplay(), hdmiDisplay()};
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, displays});

    WindowInfo first = liveWindow(QStringLiteral("w-1"), kTestApp, QStringLiteral("mainWindow"),
                                  QStringLiteral("One — Kate"), QStringLiteral("eDP-1"));
    first.outputSerial = QStringLiteral("serial-1");
    WindowInfo second = liveWindow(QStringLiteral("w-2"), kOtherApp, QStringLiteral("mainWindow"),
                                   QStringLiteral("Two — Konqueror"), QStringLiteral("HDMI-A-1"));
    second.outputSerial = QStringLiteral("serial-2");
    second.geometry = QRect(1930, 10, 1200, 800);
    second.desktop = 2;
    QCOMPARE(fixture.backend.captureCount, 1);
    fixture.backend.completeCapture({CapabilityStatus::Supported, {}, {first, second}});
    QCOMPARE(fixture.backend.displayListCount, 2);
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, displays});

    QVERIFY2(fixture.service.layoutStatus().startsWith(QStringLiteral("Disposição guardada")),
             qPrintable(fixture.service.layoutStatus()));
    QVERIFY2(fixture.service.layoutStatus().contains(QStringLiteral("2 monitor(es)")),
             qPrintable(fixture.service.layoutStatus()));

    const auto storedLayout = fixture.repository.windowLayout(fixture.workspaceId, &error);
    QVERIFY2(storedLayout.has_value(), qPrintable(error));
    QCOMPARE(storedLayout->windows.size(), 2);

    const QList<LayoutProfile> profiles = fixture.repository.profiles(fixture.workspaceId, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(profiles.size(), 1);
    const LayoutProfile profile = profiles.constFirst();
    QCOMPARE(profile.displays.size(), 2);
    QCOMPARE(profile.rules.size(), 2);

    bool sawLaptop = false;
    bool sawHdmi = false;
    for (const DisplaySnapshot& display : profile.displays) {
        if (display.serialNumber == QStringLiteral("serial-1")) {
            sawLaptop = true;
            QCOMPARE(display.name, QStringLiteral("eDP-1"));
            QCOMPARE(display.width, 1920);
            QCOMPARE(display.height, 1080);
            QCOMPARE(display.scalePercent, 125);
            QCOMPARE(display.logicalOriginX, 0);
            QCOMPARE(display.logicalOriginY, 0);
            QVERIFY(display.hasLogicalOrigin);
        } else if (display.serialNumber == QStringLiteral("serial-2")) {
            sawHdmi = true;
            QCOMPARE(display.name, QStringLiteral("HDMI-A-1"));
            QCOMPARE(display.width, 2560);
            QCOMPARE(display.height, 1440);
            QCOMPARE(display.scalePercent, 100);
            QCOMPARE(display.logicalOriginX, 1920);
            QCOMPARE(display.logicalOriginY, 0);
            QVERIFY(display.hasLogicalOrigin);
        }
    }
    QVERIFY(sawLaptop);
    QVERIFY(sawHdmi);

    bool ruleOnLaptop = false;
    bool ruleOnHdmi = false;
    for (const WindowRule& rule : profile.rules) {
        if (rule.selector.outputSerial == QStringLiteral("serial-1")) {
            ruleOnLaptop = true;
        }
        if (rule.selector.outputSerial == QStringLiteral("serial-2")) {
            ruleOnHdmi = true;
        }
    }
    QVERIFY(ruleOnLaptop);
    QVERIFY(ruleOnHdmi);
}

void ActivationServiceTest::captureIncludesMonitorWithoutWindows() {
    RestoreFixture fixture;
    QString error;

    fixture.service.captureWorkspaceLayout(fixture.workspaceId);
    const QList<DisplayInfo> displays{laptopDisplay(), hdmiDisplay()};
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, displays});
    WindowInfo onlyLaptop =
        liveWindow(QStringLiteral("w-1"), kTestApp, QStringLiteral("mainWindow"),
                   QStringLiteral("One — Kate"), QStringLiteral("eDP-1"));
    onlyLaptop.outputSerial = QStringLiteral("serial-1");
    fixture.backend.completeCapture({CapabilityStatus::Supported, {}, {onlyLaptop}});
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, displays});

    QVERIFY2(fixture.service.layoutStatus().startsWith(QStringLiteral("Disposição guardada")),
             qPrintable(fixture.service.layoutStatus()));
    const QList<LayoutProfile> profiles = fixture.repository.profiles(fixture.workspaceId, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(profiles.size(), 1);
    QCOMPARE(profiles.constFirst().displays.size(), 2);
    QCOMPARE(profiles.constFirst().rules.size(), 1);
}

void ActivationServiceTest::captureFailsWhenWindowCannotBeAssociatedToInventoryMonitor() {
    RestoreFixture fixture;
    QString error;

    fixture.service.captureWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay()}});
    WindowInfo unknownOutput =
        liveWindow(QStringLiteral("w-1"), kTestApp, QStringLiteral("mainWindow"),
                   QStringLiteral("One — Kate"), QStringLiteral("DP-9"));
    unknownOutput.outputSerial = QStringLiteral("serial-missing");
    fixture.backend.completeCapture({CapabilityStatus::Supported, {}, {unknownOutput}});
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay()}});

    QVERIFY2(fixture.service.layoutStatus().contains(QStringLiteral("Falha ao capturar janelas")),
             qPrintable(fixture.service.layoutStatus()));
    QVERIFY2(fixture.service.layoutStatus().contains(QStringLiteral("nada foi persistido")),
             qPrintable(fixture.service.layoutStatus()));
    QVERIFY(!fixture.repository.windowLayout(fixture.workspaceId, &error).has_value());
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(fixture.repository.profiles(fixture.workspaceId, &error).isEmpty());
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void ActivationServiceTest::captureFailsWhenNoNormalWindowsAndPersistsNothing() {
    RestoreFixture fixture;
    QString error;

    WindowLayout existingLayout;
    existingLayout.id = QStringLiteral("existing-layout");
    existingLayout.workspaceId = fixture.workspaceId;
    existingLayout.name = QStringLiteral("Existente");
    existingLayout.windows = {
        ruleFor(QStringLiteral("old"), identitySelector(kTestApp, {}, {}, {}))};
    QVERIFY2(fixture.repository.saveWindowLayout(fixture.workspaceId, existingLayout, &error),
             qPrintable(error));

    fixture.service.captureWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay()}});
    WindowInfo transient;
    transient.id = QStringLiteral("transient-1");
    transient.desktopFileName = kTestApp;
    transient.resourceClass = kTestApp;
    transient.outputName = QStringLiteral("eDP-1");
    transient.outputSerial = QStringLiteral("serial-1");
    transient.geometry = QRect(10, 20, 200, 100);
    transient.normalWindow = false;
    transient.transient = true;
    fixture.backend.completeCapture({CapabilityStatus::Supported, {}, {transient}});
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay()}});

    QVERIFY2(
        fixture.service.layoutStatus().contains(QStringLiteral("nenhuma janela normal observada")),
        qPrintable(fixture.service.layoutStatus()));
    QVERIFY2(fixture.service.layoutStatus().contains(QStringLiteral("nada foi persistido")),
             qPrintable(fixture.service.layoutStatus()));
    QVERIFY2(fixture.service.layoutStatus().contains(QStringLiteral("Falha ao capturar janelas")),
             qPrintable(fixture.service.layoutStatus()));

    const auto storedLayout = fixture.repository.windowLayout(fixture.workspaceId, &error);
    QVERIFY2(storedLayout.has_value(), qPrintable(error));
    QCOMPARE(storedLayout->id, QStringLiteral("existing-layout"));
    QVERIFY(fixture.repository.profiles(fixture.workspaceId, &error).isEmpty());
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void ActivationServiceTest::captureFailsWhenInventoryChangesAndPersistsNothing() {
    RestoreFixture fixture;
    QString error;

    // Semeia estado anterior para garantir que a falha não o substitui.
    WindowLayout existingLayout;
    existingLayout.id = QStringLiteral("existing-layout");
    existingLayout.workspaceId = fixture.workspaceId;
    existingLayout.name = QStringLiteral("Existente");
    existingLayout.windows = {
        ruleFor(QStringLiteral("old"), identitySelector(kTestApp, {}, {}, {}))};
    QVERIFY2(fixture.repository.saveWindowLayout(fixture.workspaceId, existingLayout, &error),
             qPrintable(error));
    LayoutProfile existingProfile =
        profileFor(QStringLiteral("existing-profile"), QStringLiteral("serial-1"),
                   ruleFor(QStringLiteral("old"), identitySelector(kTestApp, {}, {}, {})), true);
    DisplaySnapshot existingDisplay;
    existingDisplay.name = QStringLiteral("eDP-1");
    existingDisplay.serialNumber = QStringLiteral("serial-1");
    existingDisplay.width = 1920;
    existingDisplay.height = 1080;
    existingDisplay.scalePercent = 125;
    existingDisplay.logicalOriginX = 0;
    existingDisplay.logicalOriginY = 0;
    existingDisplay.hasLogicalOrigin = true;
    existingProfile.displays = {existingDisplay};
    QVERIFY2(fixture.repository.saveProfile(existingProfile, &error), qPrintable(error));

    fixture.service.captureWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay()}});
    WindowInfo captured = liveWindow(QStringLiteral("w-1"), kTestApp, QStringLiteral("mainWindow"),
                                     QStringLiteral("One — Kate"), QStringLiteral("eDP-1"));
    captured.outputSerial = QStringLiteral("serial-1");
    fixture.backend.completeCapture({CapabilityStatus::Supported, {}, {captured}});
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {hdmiDisplay()}});

    QVERIFY2(
        fixture.service.layoutStatus().contains(QStringLiteral("inventário de ecrãs alterado")),
        qPrintable(fixture.service.layoutStatus()));
    QVERIFY2(fixture.service.layoutStatus().contains(QStringLiteral("nada foi persistido")),
             qPrintable(fixture.service.layoutStatus()));

    const auto storedLayout = fixture.repository.windowLayout(fixture.workspaceId, &error);
    QVERIFY2(storedLayout.has_value(), qPrintable(error));
    QCOMPARE(storedLayout->id, QStringLiteral("existing-layout"));
    const QList<LayoutProfile> profiles = fixture.repository.profiles(fixture.workspaceId, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(profiles.size(), 1);
    QCOMPARE(profiles.constFirst().id, QStringLiteral("existing-profile"));
}

void ActivationServiceTest::recaptureSameTopologyUpdatesMatchingProfileDifferentPreserves() {
    RestoreFixture fixture;
    QString error;
    const QList<DisplayInfo> topoAB{laptopDisplay(), hdmiDisplay()};
    const QList<DisplayInfo> topoBA{hdmiDisplay(), laptopDisplay()};

    // Captura inicial com topologia A+B.
    fixture.service.captureWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, topoAB});
    WindowInfo onLaptop = liveWindow(QStringLiteral("w-1"), kTestApp, QStringLiteral("mainWindow"),
                                     QStringLiteral("One — Kate"), QStringLiteral("eDP-1"));
    onLaptop.outputSerial = QStringLiteral("serial-1");
    fixture.backend.completeCapture({CapabilityStatus::Supported, {}, {onLaptop}});
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, topoAB});
    QVERIFY2(fixture.service.layoutStatus().startsWith(QStringLiteral("Disposição guardada")),
             qPrintable(fixture.service.layoutStatus()));

    QList<LayoutProfile> profiles = fixture.repository.profiles(fixture.workspaceId, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(profiles.size(), 1);
    const QString profileABId = profiles.constFirst().id;
    QCOMPARE(profiles.constFirst().displays.size(), 2);

    // Recaptura com mesma topologia em ordem diferente: actualiza o mesmo perfil.
    fixture.service.captureWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, topoBA});
    onLaptop.geometry = QRect(55, 66, 901, 701);
    fixture.backend.completeCapture({CapabilityStatus::Supported, {}, {onLaptop}});
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, topoBA});
    QVERIFY2(fixture.service.layoutStatus().contains(QStringLiteral("substituídas pela recaptura")),
             qPrintable(fixture.service.layoutStatus()));

    profiles = fixture.repository.profiles(fixture.workspaceId, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(profiles.size(), 1);
    QCOMPARE(profiles.constFirst().id, profileABId);
    QCOMPARE(profiles.constFirst().rules.size(), 1);
    QCOMPARE(profiles.constFirst().rules.constFirst().x, 55);

    // Topologia diferente: preserva o perfil anterior e cria/actualiza o da nova topologia.
    fixture.service.captureWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay()}});
    fixture.backend.completeCapture({CapabilityStatus::Supported, {}, {onLaptop}});
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay()}});
    QVERIFY2(fixture.service.layoutStatus().startsWith(QStringLiteral("Disposição guardada")),
             qPrintable(fixture.service.layoutStatus()));

    profiles = fixture.repository.profiles(fixture.workspaceId, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(profiles.size(), 2);
    bool keptAB = false;
    bool gotSingle = false;
    for (const LayoutProfile& profile : profiles) {
        if (profile.id == profileABId) {
            keptAB = true;
            QCOMPARE(profile.displays.size(), 2);
        } else {
            gotSingle = true;
            QCOMPARE(profile.displays.size(), 1);
        }
    }
    QVERIFY(keptAB);
    QVERIFY(gotSingle);
}

void ActivationServiceTest::capturePersistenceFailureLeavesNoPartialSuccess() {
    RestoreFixture fixture;
    QString error;

    WindowLayout existingLayout;
    existingLayout.id = QStringLiteral("existing-layout");
    existingLayout.workspaceId = fixture.workspaceId;
    existingLayout.name = QStringLiteral("Existente");
    existingLayout.windows = {
        ruleFor(QStringLiteral("old"), identitySelector(kTestApp, {}, {}, {}))};
    QVERIFY2(fixture.repository.saveWindowLayout(fixture.workspaceId, existingLayout, &error),
             qPrintable(error));
    LayoutProfile existingProfile =
        profileFor(QStringLiteral("existing-profile"), QStringLiteral("serial-1"),
                   ruleFor(QStringLiteral("old"), identitySelector(kTestApp, {}, {}, {})), true);
    DisplaySnapshot manualSnap;
    manualSnap.name = QStringLiteral("eDP-1");
    manualSnap.serialNumber = QStringLiteral("serial-1");
    manualSnap.width = 1920;
    manualSnap.height = 1080;
    manualSnap.scalePercent = 125;
    manualSnap.logicalOriginX = 0;
    manualSnap.logicalOriginY = 0;
    manualSnap.hasLogicalOrigin = true;
    existingProfile.displays = {manualSnap};
    QVERIFY2(fixture.repository.saveProfile(existingProfile, &error), qPrintable(error));

    const QString connectionName =
        QStringLiteral("inject-%1").arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
    QSqlDatabase injector = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
    injector.setDatabaseName(fixture.dir.filePath(QStringLiteral("restore.sqlite3")));
    QVERIFY2(injector.open(), qPrintable(injector.lastError().text()));
    QSqlQuery injectorQuery(injector);
    QVERIFY2(injectorQuery.exec(QStringLiteral(
                 "CREATE TRIGGER fail_profile_insert BEFORE INSERT ON layout_profiles "
                 "BEGIN SELECT RAISE(ABORT, 'inject'); END")),
             qPrintable(injectorQuery.lastError().text()));

    fixture.service.captureWorkspaceLayout(fixture.workspaceId);
    const QList<DisplayInfo> displays{laptopDisplay(), hdmiDisplay()};
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, displays});
    WindowInfo captured = liveWindow(QStringLiteral("w-1"), kTestApp, QStringLiteral("mainWindow"),
                                     QStringLiteral("One — Kate"), QStringLiteral("eDP-1"));
    captured.outputSerial = QStringLiteral("serial-1");
    fixture.backend.completeCapture({CapabilityStatus::Supported, {}, {captured}});
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, displays});

    QVERIFY2(
        fixture.service.layoutStatus().contains(QStringLiteral("Falha ao guardar a disposição")),
        qPrintable(fixture.service.layoutStatus()));

    error.clear();
    const auto storedLayout = fixture.repository.windowLayout(fixture.workspaceId, &error);
    QVERIFY2(storedLayout.has_value(), qPrintable(error));
    QCOMPARE(storedLayout->id, QStringLiteral("existing-layout"));
    const QList<LayoutProfile> profiles = fixture.repository.profiles(fixture.workspaceId, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(profiles.size(), 1);
    QCOMPARE(profiles.constFirst().id, QStringLiteral("existing-profile"));

    QVERIFY2(injectorQuery.exec(QStringLiteral("DROP TRIGGER fail_profile_insert")),
             qPrintable(injectorQuery.lastError().text()));
    injectorQuery.clear();
    injector.close();
    injector = QSqlDatabase();
    QSqlDatabase::removeDatabase(connectionName);
}

void ActivationServiceTest::restoreRemapsCoordinatesByLogicalOriginDelta() {
    RestoreFixture fixture;
    QString error;

    LayoutProfile profile;
    profile.id = QStringLiteral("p-remap");
    profile.workspaceId = fixture.workspaceId;
    profile.name = QStringLiteral("Remap");
    profile.isDefault = true;

    DisplaySnapshot laptop;
    laptop.name = QStringLiteral("eDP-1");
    laptop.serialNumber = QStringLiteral("serial-1");
    laptop.width = 1920;
    laptop.height = 1080;
    laptop.scalePercent = 125;
    laptop.logicalOriginX = 0;
    laptop.logicalOriginY = 0;
    laptop.hasLogicalOrigin = true;

    DisplaySnapshot hdmi;
    hdmi.name = QStringLiteral("HDMI-A-1");
    hdmi.serialNumber = QStringLiteral("serial-2");
    hdmi.width = 2560;
    hdmi.height = 1440;
    hdmi.scalePercent = 100;
    hdmi.logicalOriginX = 1920;
    hdmi.logicalOriginY = 0;
    hdmi.hasLogicalOrigin = true;
    profile.displays = {laptop, hdmi};

    WindowSelector selector =
        identitySelector(kTestApp, QStringLiteral("mainWindow"), QStringLiteral("One — Kate"),
                         QStringLiteral("old-id"));
    selector.outputName = QStringLiteral("HDMI-A-1");
    selector.outputSerial = QStringLiteral("serial-2");
    WindowRule rule = ruleFor(QStringLiteral("old-id"), selector);
    rule.x = 2000;
    rule.y = 100;
    rule.width = 800;
    rule.height = 600;
    rule.screen = 1;
    profile.rules = {rule};
    QVERIFY2(fixture.repository.saveProfile(profile, &error), qPrintable(error));

    // Inventário actual: posições relativas trocadas e ordem diferente.
    DisplayInfo actualHdmi = hdmiDisplay();
    actualHdmi.logicalOriginX = 0;
    actualHdmi.logicalOriginY = 0;
    DisplayInfo actualLaptop = laptopDisplay();
    actualLaptop.logicalOriginX = 2560;
    actualLaptop.logicalOriginY = 0;
    const QList<DisplayInfo> displays{actualHdmi, actualLaptop}; // ordem diferente

    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, displays});
    fixture.backend.deliverList(
        {liveWindow(QStringLiteral("new-id"), kTestApp, QStringLiteral("mainWindow"),
                    QStringLiteral("One — Kate"), QStringLiteral("HDMI-A-1"))});

    QCOMPARE(fixture.backend.restoreCount, 1);
    QCOMPARE(fixture.backend.restoredLayout.windows.size(), 1);
    const WindowRule restored = fixture.backend.restoredLayout.windows.first();
    QCOMPARE(restored.x, 80);     // 2000 + (0 - 1920)
    QCOMPARE(restored.y, 100);    // 100 + (0 - 0)
    QCOMPARE(restored.screen, 0); // HDMI é índice 0 no inventário actual
    QCOMPARE(restored.selector.outputSerial, QStringLiteral("serial-2"));
    QCOMPARE(restored.selector.outputName, QStringLiteral("HDMI-A-1"));
}

void ActivationServiceTest::restoreLegacyProfileWithoutOriginKeepsAbsoluteCoordinates() {
    RestoreFixture fixture;
    QString error;

    LayoutProfile profile;
    profile.id = QStringLiteral("p-legacy-no-origin");
    profile.workspaceId = fixture.workspaceId;
    profile.name = QStringLiteral("Legado");
    profile.isDefault = true;

    DisplaySnapshot display;
    display.name = QStringLiteral("eDP-1");
    display.serialNumber = QStringLiteral("serial-1");
    display.width = 1920;
    display.height = 1080;
    display.scalePercent = 125;
    display.hasLogicalOrigin = false; // legado sem origem
    profile.displays = {display};

    WindowRule rule =
        ruleFor(QStringLiteral("old-id"),
                identitySelector(kTestApp, QStringLiteral("mainWindow"),
                                 QStringLiteral("One — Kate"), QStringLiteral("old-id")));
    rule.x = 123;
    rule.y = 456;
    profile.rules = {rule};
    QVERIFY2(fixture.repository.saveProfile(profile, &error), qPrintable(error));

    DisplayInfo actual = laptopDisplay();
    actual.logicalOriginX = 500;
    actual.logicalOriginY = 300;
    actual.hasLogicalOrigin = true;

    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {actual}});
    fixture.backend.deliverList(
        {liveWindow(QStringLiteral("new-id"), kTestApp, QStringLiteral("mainWindow"),
                    QStringLiteral("One — Kate"), QStringLiteral("eDP-1"))});

    QCOMPARE(fixture.backend.restoreCount, 1);
    const WindowRule restored = fixture.backend.restoredLayout.windows.first();
    QCOMPARE(restored.x, 123);
    QCOMPARE(restored.y, 456);
}

void ActivationServiceTest::
    restoreRefusesExtraMissingResolutionScaleOrAmbiguousWithZeroMovements() {
    RestoreFixture fixture;
    QString error;

    auto seedSingleProfile = [&](LayoutProfile profile) -> QString {
        Workspace ws;
        ws.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        ws.name = QStringLiteral("Subcaso");
        ws.createdAt = QDateTime::currentDateTimeUtc();
        ws.updatedAt = ws.createdAt;
        QString e;
        if (!fixture.repository.importWorkspaceData(ws, {}, std::nullopt, {}, &e)) {
            QTest::qFail(qPrintable(e), __FILE__, __LINE__);
            return {};
        }
        profile.workspaceId = ws.id;
        if (!fixture.repository.saveProfile(profile, &e)) {
            QTest::qFail(qPrintable(e), __FILE__, __LINE__);
            return {};
        }
        return ws.id;
    };

    DisplaySnapshot baseDisplay;
    baseDisplay.name = QStringLiteral("eDP-1");
    baseDisplay.serialNumber = QStringLiteral("serial-1");
    baseDisplay.width = 1920;
    baseDisplay.height = 1080;
    baseDisplay.scalePercent = 125;
    baseDisplay.logicalOriginX = 0;
    baseDisplay.logicalOriginY = 0;
    baseDisplay.hasLogicalOrigin = true;

    WindowRule baseRule =
        ruleFor(QStringLiteral("old-id"),
                identitySelector(kTestApp, QStringLiteral("mainWindow"),
                                 QStringLiteral("One — Kate"), QStringLiteral("old-id")));
    baseRule.selector.outputName = QStringLiteral("eDP-1");
    baseRule.selector.outputSerial = QStringLiteral("serial-1");

    // Extra output
    {
        LayoutProfile p;
        p.id = QStringLiteral("extra");
        p.name = QStringLiteral("extra");
        p.isDefault = true;
        p.displays = {baseDisplay};
        p.rules = {baseRule};
        const QString wsId = seedSingleProfile(p);
        const int before = fixture.backend.restoreCount;
        fixture.service.restoreWorkspaceLayout(wsId);
        fixture.backend.deliverDisplays(
            {CapabilityStatus::Supported, {}, {}, {laptopDisplay(), hdmiDisplay()}});
        QCOMPARE(fixture.backend.restoreCount, before);
        QVERIFY2(
            fixture.service.layoutStatus().contains(QStringLiteral("extra"), Qt::CaseInsensitive),
            qPrintable(fixture.service.layoutStatus()));
    }

    // Missing output
    {
        DisplaySnapshot hdmiSnap;
        hdmiSnap.name = QStringLiteral("HDMI-A-1");
        hdmiSnap.serialNumber = QStringLiteral("serial-2");
        hdmiSnap.width = 2560;
        hdmiSnap.height = 1440;
        hdmiSnap.scalePercent = 100;
        hdmiSnap.logicalOriginX = 1920;
        hdmiSnap.logicalOriginY = 0;
        hdmiSnap.hasLogicalOrigin = true;
        LayoutProfile p;
        p.id = QStringLiteral("missing");
        p.name = QStringLiteral("missing");
        p.isDefault = true;
        p.displays = {baseDisplay, hdmiSnap};
        WindowRule r2 = baseRule;
        p.rules = {baseRule, r2};
        p.rules[1].selector.outputName = QStringLiteral("HDMI-A-1");
        p.rules[1].selector.outputSerial = QStringLiteral("serial-2");
        const QString wsId = seedSingleProfile(p);
        const int before = fixture.backend.restoreCount;
        fixture.service.restoreWorkspaceLayout(wsId);
        fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay()}});
        QCOMPARE(fixture.backend.restoreCount, before);
        QVERIFY2(
            fixture.service.layoutStatus().contains(QStringLiteral("ausente"), Qt::CaseInsensitive),
            qPrintable(fixture.service.layoutStatus()));
    }

    // Resolution mismatch
    {
        LayoutProfile p;
        p.id = QStringLiteral("res");
        p.name = QStringLiteral("res");
        p.isDefault = true;
        p.displays = {baseDisplay};
        p.rules = {baseRule};
        const QString wsId = seedSingleProfile(p);
        DisplayInfo different = laptopDisplay();
        different.width = 1280;
        different.height = 720;
        const int before = fixture.backend.restoreCount;
        fixture.service.restoreWorkspaceLayout(wsId);
        fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {different}});
        QCOMPARE(fixture.backend.restoreCount, before);
        QVERIFY2(fixture.service.layoutStatus().contains(QStringLiteral("resolução"),
                                                         Qt::CaseInsensitive),
                 qPrintable(fixture.service.layoutStatus()));
    }

    // Scale mismatch
    {
        LayoutProfile p;
        p.id = QStringLiteral("scale");
        p.name = QStringLiteral("scale");
        p.isDefault = true;
        p.displays = {baseDisplay};
        p.rules = {baseRule};
        const QString wsId = seedSingleProfile(p);
        DisplayInfo different = laptopDisplay();
        different.scale = 1.0;
        const int before = fixture.backend.restoreCount;
        fixture.service.restoreWorkspaceLayout(wsId);
        fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {different}});
        QCOMPARE(fixture.backend.restoreCount, before);
        QVERIFY2(
            fixture.service.layoutStatus().contains(QStringLiteral("escala"), Qt::CaseInsensitive),
            qPrintable(fixture.service.layoutStatus()));
    }

    // Ambiguous identity in inventory (same serial twice)
    {
        LayoutProfile p;
        p.id = QStringLiteral("amb");
        p.name = QStringLiteral("amb");
        p.isDefault = true;
        p.displays = {baseDisplay};
        p.rules = {baseRule};
        const QString wsId = seedSingleProfile(p);
        DisplayInfo d1 = laptopDisplay();
        DisplayInfo d2 = laptopDisplay();
        d2.name = QStringLiteral("eDP-2");
        const int before = fixture.backend.restoreCount;
        fixture.service.restoreWorkspaceLayout(wsId);
        fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {d1, d2}});
        QCOMPARE(fixture.backend.restoreCount, before);
        QVERIFY2(
            fixture.service.layoutStatus().contains(QStringLiteral("amb"), Qt::CaseInsensitive),
            qPrintable(fixture.service.layoutStatus()));
    }
}

void ActivationServiceTest::autoSelectUsesDefaultOnlyWhenMultipleCompatible() {
    RestoreFixture fixture;
    QString error;

    WindowRule rule =
        ruleFor(QStringLiteral("old-id"),
                identitySelector(kTestApp, QStringLiteral("mainWindow"),
                                 QStringLiteral("One — Kate"), QStringLiteral("old-id")));
    LayoutProfile first = profileFor(QStringLiteral("p1"), QStringLiteral("serial-1"), rule, false);
    LayoutProfile second = profileFor(QStringLiteral("p2"), QStringLiteral("serial-1"), rule, true);
    // tornar ambos compatíveis com laptopDisplay
    QVERIFY2(fixture.repository.saveProfile(first, &error), qPrintable(error));
    QVERIFY2(fixture.repository.saveProfile(second, &error), qPrintable(error));

    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay()}});
    fixture.backend.deliverList(
        {liveWindow(QStringLiteral("new-id"), kTestApp, QStringLiteral("mainWindow"),
                    QStringLiteral("One — Kate"), QStringLiteral("eDP-1"))});
    QCOMPARE(fixture.backend.restoreCount, 1);
    QCOMPARE(fixture.backend.restoredLayout.id, QStringLiteral("p2"));
}

void ActivationServiceTest::autoSelectReportsReasonWhenNoneCompatible() {
    RestoreFixture fixture;
    QString error;

    WindowRule rule =
        ruleFor(QStringLiteral("old-id"),
                identitySelector(kTestApp, QStringLiteral("mainWindow"),
                                 QStringLiteral("One — Kate"), QStringLiteral("old-id")));
    LayoutProfile p = profileFor(QStringLiteral("bad"), QStringLiteral("serial-9"), rule, true);
    QVERIFY2(fixture.repository.saveProfile(p, &error), qPrintable(error));

    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay()}});
    QCOMPARE(fixture.backend.restoreCount, 0);
    QVERIFY2(fixture.service.layoutStatus().contains(QStringLiteral("nenhum perfil compatível"),
                                                     Qt::CaseInsensitive),
             qPrintable(fixture.service.layoutStatus()));
}

void ActivationServiceTest::manualRestoreRevalidatesProfile() {
    RestoreFixture fixture;
    QString error;

    WindowRule rule =
        ruleFor(QStringLiteral("old-id"),
                identitySelector(kTestApp, QStringLiteral("mainWindow"),
                                 QStringLiteral("One — Kate"), QStringLiteral("old-id")));
    LayoutProfile p =
        profileFor(QStringLiteral("p-manual"), QStringLiteral("serial-1"), rule, true);
    p.width = 1280; // incompatível com laptopDisplay 1920x1080
    p.height = 720;
    QVERIFY2(fixture.repository.saveProfile(p, &error), qPrintable(error));

    fixture.service.restoreWorkspaceLayoutForProfile(fixture.workspaceId,
                                                     QStringLiteral("p-manual"));
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {laptopDisplay()}});
    QCOMPARE(fixture.backend.restoreCount, 0);
    QVERIFY2(fixture.service.layoutStatus().contains(QStringLiteral("incompatível"),
                                                     Qt::CaseInsensitive),
             qPrintable(fixture.service.layoutStatus()));
}

void ActivationServiceTest::restoreWithoutNewProfilesUsesLegacyWindowLayouts() {
    RestoreFixture fixture;
    QString error;

    // Sem perfis, mas com window_layout legado - deve usar caminho legado.
    WindowLayout layout;
    layout.id = QStringLiteral("legacy-layout");
    layout.workspaceId = fixture.workspaceId;
    layout.name = QStringLiteral("Legado");
    WindowRule rule =
        ruleFor(QStringLiteral("old-id"),
                identitySelector(kTestApp, QStringLiteral("mainWindow"),
                                 QStringLiteral("One — Kate"), QStringLiteral("old-id")));
    layout.windows = {rule};
    QVERIFY2(fixture.repository.saveWindowLayout(fixture.workspaceId, layout, &error),
             qPrintable(error));

    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    // Caminho legado não pede listDisplays para seleção de perfil; vai direto para
    // applyLayoutRestore. applyLayoutRestore pode listar janelas para matching.
    QCOMPARE(fixture.backend.displayListCount, 0);
    QCOMPARE(fixture.backend.listCount, 1);
    fixture.backend.deliverList(
        {liveWindow(QStringLiteral("new-id"), kTestApp, QStringLiteral("mainWindow"),
                    QStringLiteral("One — Kate"), QStringLiteral("eDP-1"))});
    QCOMPARE(fixture.backend.restoreCount, 1);
    QCOMPARE(fixture.backend.restoredLayout.id, QStringLiteral("legacy-layout"));
}

void ActivationServiceTest::restoreRemapsNameOnlyRuleAgainstSerialBearingDisplay() {
    RestoreFixture fixture;
    QString error;

    LayoutProfile profile;
    profile.id = QStringLiteral("p-name-only-rule");
    profile.workspaceId = fixture.workspaceId;
    profile.name = QStringLiteral("Nome apenas");
    profile.isDefault = true;

    DisplaySnapshot display;
    display.name = QStringLiteral("eDP-1");
    display.serialNumber = QStringLiteral("serial-1");
    display.width = 1920;
    display.height = 1080;
    display.scalePercent = 125;
    display.logicalOriginX = 0;
    display.logicalOriginY = 0;
    display.hasLogicalOrigin = true;
    profile.displays = {display};

    WindowRule rule =
        ruleFor(QStringLiteral("old-id"),
                identitySelector(kTestApp, QStringLiteral("mainWindow"),
                                 QStringLiteral("One — Kate"), QStringLiteral("old-id")));
    rule.selector.outputSerial.clear(); // regra só por nome
    rule.selector.outputName = QStringLiteral("eDP-1");
    rule.x = 100;
    rule.y = 120;
    profile.rules = {rule};
    QVERIFY2(fixture.repository.saveProfile(profile, &error), qPrintable(error));

    DisplayInfo actual = laptopDisplay();
    actual.logicalOriginX = 200;
    actual.logicalOriginY = 50;

    fixture.service.restoreWorkspaceLayout(fixture.workspaceId);
    fixture.backend.deliverDisplays({CapabilityStatus::Supported, {}, {}, {actual}});
    fixture.backend.deliverList(
        {liveWindow(QStringLiteral("new-id"), kTestApp, QStringLiteral("mainWindow"),
                    QStringLiteral("One — Kate"), QStringLiteral("eDP-1"))});

    QCOMPARE(fixture.backend.restoreCount, 1);
    QCOMPARE(fixture.backend.restoredLayout.windows.size(), 1);
    const WindowRule restored = fixture.backend.restoredLayout.windows.first();
    QCOMPARE(restored.x, 300); // 100 + (200 - 0)
    QCOMPARE(restored.y, 170); // 120 + (50 - 0)
    QCOMPARE(restored.selector.outputSerial, QStringLiteral("serial-1"));
    QCOMPARE(restored.selector.outputName, QStringLiteral("eDP-1"));
}

QTEST_MAIN(ActivationServiceTest)

#include "tst_activation_service.moc"
