#include "application/activation_service.h"
#include "domain/ports/application_launcher.h"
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
    void missingApplicationAndInvalidExec();
    void fieldCodesPreservePathsAndArguments();
    void missingFileFailsBeforeLauncher();
    void relaysTimeoutAndCancel();
    void cancelStopsSequence();
    void repositoryErrorIsReportedWithoutCrashing();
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
    QCOMPARE(preview.size(), 3);
    QVERIFY2(preview.at(0).contains(QStringLiteral("Aplicação Falsa")), qPrintable(preview.at(0)));
    QVERIFY2(preview.at(1).contains(QStringLiteral("em falta")), qPrintable(preview.at(1)));
    QVERIFY2(preview.at(2).contains(QStringLiteral("https://example.org")),
             qPrintable(preview.at(2)));

    service.showPreview(QStringLiteral("ws-1"));
    QCOMPARE(service.previewList().size(), 3);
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
