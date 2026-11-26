#include "application/activation_service.h"
#include "domain/ports/application_launcher.h"
#include "domain/ports/window_manager_backend.h"
#include "infrastructure/desktop_environment.h"
#include "infrastructure/process_launcher.h"
#include "infrastructure/workspace_repository.h"
#include "infrastructure/xdg_desktop_entry.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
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

    void listWindows(std::function<void(BackendResult)>) override {}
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

    void completeCapture(BackendResult result) {
        if (captureCallback) {
            captureCallback(result);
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
    std::function<void(BackendResult)> captureCallback;
    std::function<void(BackendResult)> restoreCallback;
    WindowLayout restoredLayout;
    int initializeCount = 0;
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

} // namespace

class ActivationServiceTest final : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void previewListsActionsInOrder();
    void previewShowsResolvedCommand();
    void previewStatusDistinguishesEmptyReadyAndError();
    void backendStatusReflectsRealProbe();
    void missingApplicationAndInvalidExec();
    void fieldCodesPreservePathsAndArguments();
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
    backend.m_capabilities = {Capability::EnumerateWindows, Capability::MoveResizeWindows};
    ActivationService service(&repository, &fake, &backend);
    service.setCompositor(Compositor::PlasmaWayland);
    service.refreshBackendStatus();
    backend.complete(CapabilityStatus::Supported);
    QCOMPARE(service.backendStatus(), QStringLiteral("supported"));

    QSignalSpy layoutSpy(&service, &ActivationService::layoutStatusChanged);
    service.captureWorkspaceLayout(created->id);
    QCOMPARE(backend.captureCount, 1);

    WindowInfo info;
    info.id = QStringLiteral("janela-1");
    info.geometry = QRect(10, 20, 800, 600);
    info.desktop = 1;
    info.screen = 0;
    backend.completeCapture({CapabilityStatus::Supported, {}, {info}});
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
    QCOMPARE(backend.restoreCount, 1);
    QCOMPARE(backend.restoredLayout.id, stored->id);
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

QTEST_MAIN(ActivationServiceTest)

#include "tst_activation_service.moc"
