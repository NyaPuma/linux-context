#include "domain/ports/window_manager_backend.h"
#include "infrastructure/kwin/kwin_window_backend.h"
#include "infrastructure/window_protocol.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

using namespace WindowProtocol;

namespace {

Command sampleCommand(CommandKind kind) {
    Command command;
    command.id = QStringLiteral("req-1");
    command.kind = kind;
    command.targets = {WindowTarget{QStringLiteral("{window-1}"), QRect(10, 20, 800, 600), 2, 1}};
    command.desktop = 2;
    command.screen = 1;
    return command;
}

Command restoreCommand(const QString& id) {
    Command command;
    command.id = id;
    command.kind = CommandKind::Restore;
    command.targets = {WindowTarget{QStringLiteral("{late}"), QRect(10, 20, 800, 600), -1, -1}};
    return command;
}

QJsonObject responseFor(const QString& id, CapabilityStatus status,
                        const QStringList& missing = {}) {
    Result result;
    result.id = id;
    result.status = status;
    result.message = status == CapabilityStatus::Supported
                         ? QString{}
                         : QStringLiteral("some windows were not applied");
    result.missingWindows = missing;
    return toJson(result);
}

QJsonObject payloadOf(const QJsonObject& command) {
    return command.value(QStringLiteral("payload")).toObject();
}

QString waitForCommand(WindowProtocolSession& protocol, int timeoutMs = 1000) {
    QElapsedTimer elapsed;
    elapsed.start();
    while (!elapsed.hasExpired(timeoutMs)) {
        const QString command = protocol.nextCommand();
        if (!command.isEmpty()) {
            return command;
        }
        QTest::qWait(10);
    }
    return {};
}

} // namespace

class WindowProtocolTest final : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void commandRoundTrip();
    void resultRoundTrip();
    void versionMismatchIsRejected();
    void missingWindowIsNeverSuccess();
    void unsupportedCapabilityIsExplicit();
    void timeoutFails();
    void malformedPayloadsAreRejected();
    void scriptInstallsWithoutRoot();
    void outgoingCommandsAreValidated();
    void jsTargetShapesAreRejected();
    void lateWindowIsRetriedThenApplied();
    void lateWindowRetryExhaustionFails();
    void scriptInstallRefusesSymlink();
    void liveSessionProbe();
};

void WindowProtocolTest::commandRoundTrip() {
    const QList<CommandKind> kinds{CommandKind::List, CommandKind::Capture, CommandKind::Restore,
                                   CommandKind::Move, CommandKind::SwitchDesktop};
    for (const CommandKind kind : kinds) {
        const Command original = sampleCommand(kind);
        const QJsonObject json = toJson(original);
        QCOMPARE(json.value(QStringLiteral("protocol")).toString(), kName);
        QCOMPARE(json.value(QStringLiteral("version")).toInt(), kVersion);
        QCOMPARE(json.value(QStringLiteral("id")).toString(), original.id);
        QCOMPARE(json.value(QStringLiteral("command")).toString(), commandName(kind));

        QString error;
        const std::optional<Command> decoded = commandFromJson(json, &error);
        QVERIFY2(decoded.has_value(), qPrintable(error));
        QCOMPARE(decoded->id, original.id);
        QCOMPARE(decoded->kind, original.kind);
        QCOMPARE(decoded->desktop, original.desktop);
        QCOMPARE(decoded->screen, original.screen);
        QCOMPARE(decoded->targets.size(), 1);
        QCOMPARE(decoded->targets.first().windowId, QStringLiteral("{window-1}"));
        QCOMPARE(decoded->targets.first().geometry, QRect(10, 20, 800, 600));
        QCOMPARE(decoded->targets.first().desktop, 2);
        QCOMPARE(decoded->targets.first().screen, 1);
    }
    QCOMPARE(commandKindFromString(QStringLiteral("switchDesktop")), CommandKind::SwitchDesktop);
    QVERIFY(!commandKindFromString(QStringLiteral("exec")).has_value());
}

void WindowProtocolTest::resultRoundTrip() {
    WindowInfo window;
    window.id = QStringLiteral("{window-1}");
    window.appId = QStringLiteral("org.kde.dolphin");
    window.title = QStringLiteral("Ficheiros");
    window.geometry = QRect(12, 34, 560, 789);
    window.desktop = 1;
    window.screen = 0;

    Result result;
    result.id = QStringLiteral("req-2");
    result.status = CapabilityStatus::PermissionRequired;
    result.message = QStringLiteral("pedir permissão");
    result.windows = {window};
    result.missingWindows = {QStringLiteral("{window-2}")};
    result.immutableWindows = {QStringLiteral("{window-3}")};

    const QJsonObject json = toJson(result);
    QCOMPARE(json.value(QStringLiteral("protocol")).toString(), kName);
    QCOMPARE(json.value(QStringLiteral("status")).toString(),
             QStringLiteral("permission-required"));

    QString error;
    const std::optional<Result> decoded = resultFromJson(json, &error);
    QVERIFY2(decoded.has_value(), qPrintable(error));
    QCOMPARE(decoded->id, result.id);
    QCOMPARE(decoded->status, result.status);
    QCOMPARE(decoded->message, result.message);
    QCOMPARE(decoded->windows.size(), 1);
    QCOMPARE(decoded->windows.first().id, window.id);
    QCOMPARE(decoded->windows.first().geometry, window.geometry);
    QCOMPARE(decoded->missingWindows, result.missingWindows);
    QCOMPARE(decoded->immutableWindows, result.immutableWindows);

    QCOMPARE(statusFromName(QStringLiteral("unsupported")), CapabilityStatus::Unsupported);
    QCOMPARE(statusFromName(QStringLiteral("unavailable")), CapabilityStatus::Unavailable);
    QCOMPARE(statusFromName(QStringLiteral("timeout")), CapabilityStatus::Failed);
    QCOMPARE(statusFromName(QStringLiteral("nonsense")), CapabilityStatus::Failed);
    QCOMPARE(statusName(CapabilityStatus::Supported), QStringLiteral("ok"));
}

void WindowProtocolTest::versionMismatchIsRejected() {
    QJsonObject command = toJson(sampleCommand(CommandKind::List));
    command[QStringLiteral("version")] = kVersion + 1;
    QString error;
    QVERIFY(!commandFromJson(command, &error));
    QVERIFY(error.contains(QStringLiteral("version"), Qt::CaseInsensitive));

    Result result;
    result.id = QStringLiteral("req-1");
    result.status = CapabilityStatus::Supported;
    QJsonObject response = toJson(result);
    response[QStringLiteral("version")] = kVersion + 1;
    QVERIFY(!resultFromJson(response, &error));
    QVERIFY(error.contains(QStringLiteral("version"), Qt::CaseInsensitive));

    response[QStringLiteral("protocol")] = QStringLiteral("org.other.protocol");
    QVERIFY(!resultFromJson(response, &error));

    response[QStringLiteral("protocol")] = kName;
    response[QStringLiteral("version")] = kVersion + 1;

    WindowProtocolSession protocol(200);
    bool done = false;
    BackendResult received;
    protocol.execute(sampleCommand(CommandKind::List), [&done, &received](BackendResult value) {
        done = true;
        received = value;
    });
    QCOMPARE(protocol.pendingCount(), 1);
    protocol.handleMessage(response);
    QVERIFY(done);
    QCOMPARE(received.status, CapabilityStatus::Failed);
    QVERIFY(received.message.contains(QStringLiteral("version"), Qt::CaseInsensitive));
    QCOMPARE(protocol.pendingCount(), 0);
}

void WindowProtocolTest::missingWindowIsNeverSuccess() {
    WindowInfo window;
    window.id = QStringLiteral("{present}");
    window.geometry = QRect(0, 0, 100, 100);

    Result result;
    result.id = QStringLiteral("req-3");
    result.status = CapabilityStatus::Supported;
    result.windows = {window};
    result.missingWindows = {QStringLiteral("{gone}")};

    const BackendResult backend = toBackendResult(result);
    QCOMPARE(backend.status, CapabilityStatus::Failed);
    QVERIFY(backend.message.contains(QStringLiteral("{gone}")));
    QCOMPARE(backend.windows.size(), 1);

    result.missingWindows.clear();
    result.immutableWindows = {QStringLiteral("{fixed-panel}")};
    QCOMPARE(toBackendResult(result).status, CapabilityStatus::Failed);
    QVERIFY(toBackendResult(result).message.contains(QStringLiteral("{fixed-panel}")));

    result.immutableWindows.clear();
    QCOMPARE(toBackendResult(result).status, CapabilityStatus::Supported);
}

void WindowProtocolTest::unsupportedCapabilityIsExplicit() {
    const QByteArray oldDesktop = qgetenv("XDG_CURRENT_DESKTOP");
    const QByteArray oldSession = qgetenv("XDG_SESSION_TYPE");
    qputenv("XDG_CURRENT_DESKTOP", "GNOME");
    qputenv("XDG_SESSION_TYPE", "wayland");

    KWinWindowBackend backend;
    QVERIFY(backend.capabilities().isEmpty());

    bool done = false;
    BackendResult result;
    backend.listWindows([&done, &result](BackendResult value) {
        done = true;
        result = value;
    });
    QVERIFY(done);
    QCOMPARE(result.status, CapabilityStatus::Unsupported);

    qputenv("XDG_CURRENT_DESKTOP", oldDesktop);
    qputenv("XDG_SESSION_TYPE", oldSession);
}

void WindowProtocolTest::timeoutFails() {
    WindowProtocolSession protocol(10);
    bool done = false;
    BackendResult result;
    protocol.execute(sampleCommand(CommandKind::Capture), [&done, &result](BackendResult value) {
        done = true;
        result = value;
    });
    QCOMPARE(protocol.pendingCount(), 1);
    QTRY_VERIFY_WITH_TIMEOUT(done, 2000);
    QCOMPARE(result.status, CapabilityStatus::Failed);
    QVERIFY(result.message.contains(QStringLiteral("timeout"), Qt::CaseInsensitive));
    QCOMPARE(protocol.pendingCount(), 0);
    QVERIFY(!protocol.nextCommand().isEmpty());
}

void WindowProtocolTest::malformedPayloadsAreRejected() {
    QString error;
    QJsonObject command = toJson(sampleCommand(CommandKind::Restore));
    QJsonArray targets = command.value(QStringLiteral("payload"))
                             .toObject()
                             .value(QStringLiteral("targets"))
                             .toArray();
    QVERIFY(!targets.isEmpty());

    command[QStringLiteral("id")] = QString();
    QVERIFY(!commandFromJson(command, &error));

    command = toJson(sampleCommand(CommandKind::Restore));
    command[QStringLiteral("command")] = QStringLiteral("exec");
    QVERIFY(!commandFromJson(command, &error));

    command = toJson(sampleCommand(CommandKind::Move));
    QJsonObject payload = command.value(QStringLiteral("payload")).toObject();
    QJsonObject badTarget = payload.value(QStringLiteral("targets")).toArray().at(0).toObject();
    badTarget[QStringLiteral("width")] = -1;
    QJsonArray badTargets{badTarget};
    payload[QStringLiteral("targets")] = badTargets;
    command[QStringLiteral("payload")] = payload;
    QVERIFY(!commandFromJson(command, &error));

    Result result;
    result.id = QStringLiteral("req-4");
    result.status = CapabilityStatus::Supported;
    QJsonObject response = toJson(result);
    response[QStringLiteral("status")] = QStringLiteral("win");
    QVERIFY(!resultFromJson(response, &error));
}

void WindowProtocolTest::scriptInstallsWithoutRoot() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QByteArray oldDataHome = qgetenv("XDG_DATA_HOME");
    qputenv("XDG_DATA_HOME", directory.path().toUtf8());

    KWinWindowBackend backend;
    QString error;
    QVERIFY2(backend.installScript(&error), qPrintable(error));
    const QString base =
        QDir(directory.path()).filePath(QStringLiteral("kwin/scripts/linux-context"));
    QVERIFY(QFile::exists(QDir(base).filePath(QStringLiteral("metadata.json"))));
    QVERIFY(QFile::exists(QDir(base).filePath(QStringLiteral("contents/code/main.js"))));

    QFile metadata(QDir(base).filePath(QStringLiteral("metadata.json")));
    QVERIFY(metadata.open(QIODevice::ReadOnly));
    QVERIFY(metadata.readAll().contains("KWin/Script"));

    QFile script(QDir(base).filePath(QStringLiteral("contents/code/main.js")));
    QVERIFY(script.open(QIODevice::ReadOnly));
    const QByteArray source = script.readAll();
    QVERIFY(source.contains("org.linuxcontext.kwin.v1"));
    QVERIFY(source.contains("callDBus"));
    QVERIFY(source.contains("workspace.stackingOrder"));

    qputenv("XDG_DATA_HOME", oldDataHome);
}

void WindowProtocolTest::outgoingCommandsAreValidated() {
    bool done = false;
    BackendResult result;
    WindowProtocolSession protocol(1000);

    Command invalid = restoreCommand(QStringLiteral("req-invalid"));
    invalid.targets.first().geometry = QRect(10, 20, 0, 0); // WindowRule default width/height
    protocol.execute(invalid, [&done, &result](BackendResult value) {
        done = true;
        result = value;
    });
    QVERIFY(done);
    QCOMPARE(result.status, CapabilityStatus::Failed);
    QVERIFY(result.message.contains(QStringLiteral("comando inválido")));
    QVERIFY(result.message.contains(QStringLiteral("geometry")));
    QCOMPARE(protocol.pendingCount(), 0);
    QVERIFY(protocol.nextCommand().isEmpty());

    Command oversized = restoreCommand(QStringLiteral("req-oversized"));
    while (oversized.targets.size() <= 256) {
        oversized.targets.append(oversized.targets.first());
    }
    done = false;
    protocol.execute(oversized, [&done, &result](BackendResult value) {
        done = true;
        result = value;
    });
    QVERIFY(done);
    QCOMPARE(result.status, CapabilityStatus::Failed);
    QVERIFY(result.message.contains(QStringLiteral("256")));
    QVERIFY(protocol.nextCommand().isEmpty());

    done = false;
    protocol.execute(restoreCommand(QStringLiteral("req-valid")),
                     [&done](BackendResult) { done = true; });
    QVERIFY(!done);
    QCOMPARE(protocol.pendingCount(), 1);
    QVERIFY(!protocol.nextCommand().isEmpty());
}

void WindowProtocolTest::jsTargetShapesAreRejected() {
    QString error;
    QJsonObject command = toJson(restoreCommand(QStringLiteral("req-shape")));
    QJsonObject payload = payloadOf(command);

    payload[QStringLiteral("targets")] = QJsonObject();
    command[QStringLiteral("payload")] = payload;
    QVERIFY(!commandFromJson(command, &error));
    QVERIFY(error.contains(QStringLiteral("array")));

    command = toJson(restoreCommand(QStringLiteral("req-shape")));
    payload = payloadOf(command);
    QJsonArray targets = payload.value(QStringLiteral("targets")).toArray();
    QJsonObject target = targets.at(0).toObject();
    target[QStringLiteral("x")] = QStringLiteral("NaN");
    QJsonArray badCoordinate{target};
    payload[QStringLiteral("targets")] = badCoordinate;
    command[QStringLiteral("payload")] = payload;
    QVERIFY(!commandFromJson(command, &error));
    QVERIFY(error.contains(QStringLiteral("geometry")));

    command = toJson(restoreCommand(QStringLiteral("req-shape")));
    payload = payloadOf(command);
    target = payload.value(QStringLiteral("targets")).toArray().at(0).toObject();
    target[QStringLiteral("desktop")] = -2;
    payload[QStringLiteral("targets")] = QJsonArray{target};
    command[QStringLiteral("payload")] = payload;
    QVERIFY(!commandFromJson(command, &error));

    command = toJson(restoreCommand(QStringLiteral("req-shape")));
    command[QStringLiteral("command")] = QStringLiteral("move");
    payload = payloadOf(command);
    target = payload.value(QStringLiteral("targets")).toArray().at(0).toObject();
    payload[QStringLiteral("targets")] = QJsonArray{target, target};
    command[QStringLiteral("payload")] = payload;
    QVERIFY(!commandFromJson(command, &error));
    QVERIFY(error.contains(QStringLiteral("exactly one")));
}

void WindowProtocolTest::lateWindowIsRetriedThenApplied() {
    bool done = false;
    BackendResult result;
    WindowProtocolSession protocol(3000);
    const Command command = restoreCommand(QStringLiteral("req-late"));
    protocol.execute(command, [&done, &result](BackendResult value) {
        done = true;
        result = value;
    });
    QVERIFY(!protocol.nextCommand().isEmpty());

    protocol.handleMessage(
        responseFor(command.id, CapabilityStatus::Failed, {QStringLiteral("{late}")}));
    QVERIFY(!done);
    QCOMPARE(protocol.pendingCount(), 1);
    QVERIFY(!waitForCommand(protocol).isEmpty());

    protocol.handleMessage(responseFor(command.id, CapabilityStatus::Supported));
    QVERIFY(done);
    QCOMPARE(result.status, CapabilityStatus::Supported);
    QCOMPARE(protocol.pendingCount(), 0);
}

void WindowProtocolTest::lateWindowRetryExhaustionFails() {
    bool done = false;
    BackendResult result;
    WindowProtocolSession protocol(3000);
    const Command command = restoreCommand(QStringLiteral("req-exhaust"));
    protocol.execute(command, [&done, &result](BackendResult value) {
        done = true;
        result = value;
    });
    QVERIFY(!protocol.nextCommand().isEmpty());

    for (int attempt = 0; attempt <= kMaxRestoreRetries && !done; ++attempt) {
        protocol.handleMessage(
            responseFor(command.id, CapabilityStatus::Failed, {QStringLiteral("{late}")}));
        if (done) {
            break;
        }
        QVERIFY(!waitForCommand(protocol).isEmpty());
    }
    QVERIFY(done);
    QCOMPARE(result.status, CapabilityStatus::Failed);
    QVERIFY(result.message.contains(QStringLiteral("{late}")));
    QVERIFY(result.message.contains(QStringLiteral("tentativas")));
    QCOMPARE(protocol.pendingCount(), 0);
}

void WindowProtocolTest::scriptInstallRefusesSymlink() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QByteArray oldDataHome = qgetenv("XDG_DATA_HOME");
    qputenv("XDG_DATA_HOME", directory.path().toUtf8());

    KWinWindowBackend backend;
    QString error;
    QVERIFY2(backend.installScript(&error), qPrintable(error));
    const QString base =
        QDir(directory.path()).filePath(QStringLiteral("kwin/scripts/linux-context"));

    const QString sentinel = QDir(directory.path()).filePath(QStringLiteral("sentinel.txt"));
    QFile protectedFile(sentinel);
    QVERIFY(protectedFile.open(QIODevice::WriteOnly));
    QCOMPARE(protectedFile.write("keep"), qint64(4));
    protectedFile.close();

    const QString linkPath = QDir(base).filePath(QStringLiteral("metadata.json"));
    QVERIFY(QFile::remove(linkPath));
    QVERIFY(QFile::link(sentinel, linkPath));
    error.clear();
    QVERIFY(!backend.installScript(&error));
    QVERIFY(error.contains(QStringLiteral("ligação")));
    QVERIFY(protectedFile.open(QIODevice::ReadOnly));
    QCOMPARE(protectedFile.readAll(), QByteArray("keep"));

    qputenv("XDG_DATA_HOME", oldDataHome);
}

void WindowProtocolTest::liveSessionProbe() {
    if (qgetenv("LINUXCONTEXT_LIVE_KWIN") != "1") {
        QSKIP("live KWin session probe disabled");
    }

    KWinWindowBackend backend;
    bool initialized = false;
    CapabilityStatus status = CapabilityStatus::Failed;
    backend.initialize([&initialized, &status](CapabilityStatus value) {
        initialized = true;
        status = value;
    });
    QTRY_VERIFY_WITH_TIMEOUT(initialized, 8000);
    qInfo() << "live KWin initialize:" << static_cast<int>(status) << backend.lastError();
    if (status != CapabilityStatus::Supported) {
        QSKIP("KWin backend not available in this session");
    }
    QCOMPARE(backend.capabilities().size(), 5);

    bool listed = false;
    BackendResult windows;
    backend.listWindows([&listed, &windows](BackendResult value) {
        listed = true;
        windows = value;
    });
    QTRY_VERIFY_WITH_TIMEOUT(listed, 8000);
    qInfo() << "live KWin windows:" << static_cast<int>(windows.status) << windows.windows.size()
            << windows.message;
    QCOMPARE(windows.status, CapabilityStatus::Supported);
    QVERIFY(!windows.windows.isEmpty());
    for (const WindowInfo& window : windows.windows) {
        qInfo() << "window" << window.id << window.appId << window.title << window.geometry
                << "desktop" << window.desktop << "screen" << window.screen;
        QVERIFY(!window.id.isEmpty());
        QVERIFY(window.geometry.width() > 0 && window.geometry.height() > 0);
    }

    WindowLayout layout;
    layout.id = QStringLiteral("live-missing");
    WindowRule missing;
    missing.windowId = QStringLiteral("{linux-context-no-such-window}");
    missing.width = 100;
    missing.height = 100;
    layout.windows = {missing};
    bool restored = false;
    BackendResult restoreResult;
    backend.restoreLayout(layout, [&restored, &restoreResult](BackendResult value) {
        restored = true;
        restoreResult = value;
    });
    QTRY_VERIFY_WITH_TIMEOUT(restored, 8000);
    qInfo() << "live KWin restore(missing):" << static_cast<int>(restoreResult.status)
            << restoreResult.message;
    QCOMPARE(restoreResult.status, CapabilityStatus::Failed);
    QVERIFY(restoreResult.message.contains(QStringLiteral("{linux-context-no-such-window}")));

    if (qgetenv("LINUXCONTEXT_LIVE_MOVE") == "1") {
        for (const WindowInfo& window : windows.windows) {
            if (!window.geometry.isValid() || window.geometry.isEmpty()) {
                continue;
            }
            WindowProtocol::WindowTarget target;
            target.windowId = window.id;
            target.geometry = window.geometry;
            bool moved = false;
            BackendResult moveResult;
            backend.moveWindow(target, -1, -1, [&moved, &moveResult](BackendResult value) {
                moved = true;
                moveResult = value;
            });
            QTRY_VERIFY_WITH_TIMEOUT(moved, 8000);
            qInfo() << "live KWin move (same geometry):" << static_cast<int>(moveResult.status)
                    << moveResult.message;
            QCOMPARE(moveResult.status, CapabilityStatus::Supported);
            break;
        }
    }

    bool switched = false;
    BackendResult switchResult;
    backend.switchDesktop(0, 0, [&switched, &switchResult](BackendResult value) {
        switched = true;
        switchResult = value;
    });
    QTRY_VERIFY_WITH_TIMEOUT(switched, 8000);
    qInfo() << "live KWin switchDesktop(0, current screen):"
            << static_cast<int>(switchResult.status) << switchResult.message;
    QCOMPARE(switchResult.status, CapabilityStatus::Supported);

    const QByteArray hold = qgetenv("LINUXCONTEXT_LIVE_HOLD_MS");
    if (!hold.isEmpty()) {
        QTest::qWait(hold.toInt());
    }
}

QTEST_MAIN(WindowProtocolTest)

#include "tst_window_protocol.moc"
