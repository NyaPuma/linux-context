#include "domain/ports/window_manager_backend.h"
#include "infrastructure/kwin/kwin_window_backend.h"
#include "infrastructure/window_protocol.h"

#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusContext>
#include <QDBusMessage>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QTemporaryDir>
#include <QTimer>
#include <QUuid>
#include <QtTest>
#include <unistd.h>
#include <utility>

using namespace WindowProtocol;

namespace {

constexpr qsizetype kMaxPayloadBytes = 64 * 1024;

Command sampleCommand(CommandKind kind) {
    Command command;
    command.id = QStringLiteral("req-1");
    command.kind = kind;
    command.targets = {WindowTarget{.windowId = QStringLiteral("{window-1}"),
                                    .geometry = QRect(10, 20, 800, 600),
                                    .desktop = 2,
                                    .screen = 1,
                                    .outputName = {},
                                    .outputSerial = {}}};
    command.desktop = 2;
    command.screen = 1;
    return command;
}

Command restoreCommand(const QString& id) {
    Command command;
    command.id = id;
    command.kind = CommandKind::Restore;
    command.targets = {WindowTarget{.windowId = QStringLiteral("{late}"),
                                    .geometry = QRect(10, 20, 800, 600),
                                    .desktop = -1,
                                    .screen = -1,
                                    .outputName = {},
                                    .outputSerial = {}}};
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

WindowInfo richWindow() {
    WindowInfo window;
    window.id = QStringLiteral("{window-1}");
    window.appId = QStringLiteral("org.kde.dolphin");
    window.title = QStringLiteral("Files");
    window.desktopFileName = QStringLiteral("org.kde.dolphin.desktop");
    window.resourceClass = QStringLiteral("dolphin");
    window.resourceName = QStringLiteral("dolphin");
    window.windowRole = QStringLiteral("mainwindow");
    window.geometry = QRect(12, 34, 560, 789);
    window.desktop = 1;
    window.screen = 0;
    window.normalWindow = true;
    window.transient = false;
    window.pid = 4242;
    window.outputName = QStringLiteral("eDP-1");
    window.outputSerial = QStringLiteral("serial-1");
    return window;
}

QJsonObject windowJson(const WindowInfo& window) {
    Result result;
    result.windows = {window};
    return toJson(result).value(QStringLiteral("windows")).toArray().at(0).toObject();
}

QJsonObject stateEvent(const QString& id, const QString& kind, const WindowInfo& window) {
    QJsonObject event;
    event.insert(QStringLiteral("protocol"), kName);
    event.insert(QStringLiteral("version"), kVersion);
    event.insert(QStringLiteral("id"), id);
    event.insert(QStringLiteral("kind"), kind);
    event.insert(QStringLiteral("window"), windowJson(window));
    return event;
}

QString paddedJson(const QByteArray& json, qsizetype size) {
    const QString base = QString::fromUtf8(json);
    return base + QString(qMax<qsizetype>(0, size - base.size()), QLatin1Char(' '));
}

QList<WindowInfo> twoOutputs() {
    WindowInfo first;
    first.outputName = QStringLiteral("eDP-1");
    first.outputSerial = QStringLiteral("serial-1");
    first.screen = 0;
    WindowInfo second;
    second.outputName = QStringLiteral("HDMI-1");
    second.outputSerial = QStringLiteral("serial-2");
    second.screen = 1;
    return {first, second};
}

class FakeScriptingAdaptor final : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.kwin.Scripting")

  public:
    explicit FakeScriptingAdaptor(QObject* parent) : QDBusAbstractAdaptor(parent) {}

    void markLoaded(const QString& pluginName) {
        m_pluginName = pluginName;
        m_loaded = true;
    }
    [[nodiscard]] QString lastUnloaded() const {
        return m_lastUnloaded;
    }
    [[nodiscard]] int loadedQueries() const {
        return m_loadedQueries;
    }
    [[nodiscard]] bool loaded() const {
        return m_loaded;
    }

  public Q_SLOTS:
    bool unloadScript(const QString& pluginName) {
        m_lastUnloaded = pluginName;
        m_loaded = false;
        return true;
    }
    bool isScriptLoaded(const QString& pluginName) {
        ++m_loadedQueries;
        return m_loaded && pluginName == m_pluginName;
    }

  private:
    QString m_pluginName;
    QString m_lastUnloaded;
    bool m_loaded = false;
    int m_loadedQueries = 0;
};

class AgentOwner final : public QObject, public QDBusContext {
    Q_OBJECT

  public:
    explicit AgentOwner(QObject* parent = nullptr) : QObject(parent) {}
};

class StubBackend final : public WindowManagerBackend {
  public:
    [[nodiscard]] QString backendId() const override {
        return QStringLiteral("stub");
    }
    [[nodiscard]] QSet<Capability> capabilities() const override {
        return {};
    }
    void listWindows(std::function<void(BackendResult)> callback) override {
        callback({CapabilityStatus::Unavailable, {}, {}});
    }
    void captureLayout(std::function<void(BackendResult)> callback) override {
        callback({CapabilityStatus::Unavailable, {}, {}});
    }
    void restoreLayout(const WindowLayout&, std::function<void(BackendResult)> callback) override {
        callback({CapabilityStatus::Unavailable, {}, {}});
    }
};

DisplayInfo sampleDisplay() {
    return DisplayInfo{.name = QStringLiteral("eDP-1"),
                       .serialNumber = QStringLiteral("serial-1"),
                       .width = 1920,
                       .height = 1080,
                       .scale = 1.25,
                       .desktopCount = 2,
                       .logicalOriginX = 0,
                       .logicalOriginY = 0,
                       .hasLogicalOrigin = true};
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
    void v2EnvelopeIsUsed();
    void v1EnvelopeIsRejected();
    void targetOutputFieldsRoundTrip();
    void windowIdentityFieldsRoundTrip();
    void pushStateEmitsWindowEventWithoutCompleting();
    void pushStateRejectsMalformedEvents();
    void oversizedPushPayloadsAreRejected();
    void dbusPushFromOwnUidIsAccepted();
    void peerUidIsComparedWithProcessUid();
    void nextCommandChecksPeerUid();
    void outputResolutionPrefersIdentityThenIndex();
    void restoreTargetsCarryOutputIdentity();
    void unavailableMonitorIsNeverSuccess();
    void allUnavailableMonitorsAreReported();
    void unloadUsesLoadedScriptPath();
    void listDisplaysCommandRoundTrip();
    void displayPayloadsAreValidated();
    void displayOriginRoundTripAndValidation();
    void staleScriptNeverInventsDisplays();
    void listDisplaysDefaultIsUnavailable();
    void scriptUsesDocumentedDisplayApi();
    void liveListDisplaysReturnsNonInventedInventory();
    void displayInventoryRejectsPartialEntries();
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
    window.title = QStringLiteral("Files");
    window.geometry = QRect(12, 34, 560, 789);
    window.desktop = 1;
    window.screen = 0;

    Result result;
    result.id = QStringLiteral("req-2");
    result.status = CapabilityStatus::PermissionRequired;
    result.message = QStringLiteral("ask permission");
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

    done = false;
    result = {};
    backend.listDisplays([&done, &result](BackendResult value) {
        done = true;
        result = value;
    });
    QVERIFY(done);
    QCOMPARE(result.status, CapabilityStatus::Unsupported);
    QVERIFY(result.displays.isEmpty());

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
    QVERIFY(source.contains("org.linuxcontext.kwin.v3"));
    QVERIFY(source.contains("callDBus"));
    QVERIFY(source.contains("workspace.stackingOrder"));
    QVERIFY(source.contains("workspace.windowAdded"));
    QVERIFY(source.contains("workspace.windowRemoved"));
    QVERIFY(source.contains("PushState"));
    QVERIFY(source.contains("serialNumber"));
    QVERIFY(source.contains("desktopFileName"));
    QVERIFY(source.contains("resourceClass"));
    QVERIFY(source.contains("resourceName"));
    QVERIFY(source.contains("windowRole"));
    QVERIFY(source.contains("normalWindow"));
    QVERIFY(source.contains("transient"));
    QVERIFY(source.contains("pid"));
    QVERIFY(source.contains("unavailable"));
    QVERIFY(source.contains("unavailableDisplays"));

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
    QVERIFY(result.message.contains(QStringLiteral("invalid command")));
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
    QVERIFY(error.contains(QStringLiteral("symbolic link")));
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

void WindowProtocolTest::v2EnvelopeIsUsed() {
    QCOMPARE(kVersion, 3);
    QCOMPARE(kName, QStringLiteral("org.linuxcontext.kwin.v3"));

    const QJsonObject command = toJson(sampleCommand(CommandKind::List));
    QCOMPARE(command.value(QStringLiteral("protocol")).toString(), kName);
    QCOMPARE(command.value(QStringLiteral("version")).toInt(), 3);
    Result result;
    result.id = QStringLiteral("req-v3");
    const QJsonObject response = toJson(result);
    QCOMPARE(response.value(QStringLiteral("protocol")).toString(), kName);
    QCOMPARE(response.value(QStringLiteral("version")).toInt(), 3);
}

void WindowProtocolTest::v1EnvelopeIsRejected() {
    QString error;
    QJsonObject command = toJson(sampleCommand(CommandKind::List));
    command[QStringLiteral("protocol")] = QStringLiteral("org.linuxcontext.kwin.v1");
    command[QStringLiteral("version")] = 1;
    QVERIFY(!commandFromJson(command, &error));
    QVERIFY(error.contains(QStringLiteral("protocol"), Qt::CaseInsensitive));

    command = toJson(sampleCommand(CommandKind::List));
    command[QStringLiteral("protocol")] = QStringLiteral("org.linuxcontext.kwin.v2");
    command[QStringLiteral("version")] = 2;
    QVERIFY(!commandFromJson(command, &error));

    Result result;
    result.id = QStringLiteral("req-v1");
    QJsonObject response = toJson(result);
    response[QStringLiteral("protocol")] = QStringLiteral("org.linuxcontext.kwin.v1");
    response[QStringLiteral("version")] = 1;
    QVERIFY(!resultFromJson(response, &error));

    response = toJson(result);
    response[QStringLiteral("protocol")] = QStringLiteral("org.linuxcontext.kwin.v2");
    response[QStringLiteral("version")] = 2;
    QVERIFY(!resultFromJson(response, &error));
}

void WindowProtocolTest::targetOutputFieldsRoundTrip() {
    Command command = sampleCommand(CommandKind::Restore);
    command.targets.first().outputName = QStringLiteral("HDMI-1");
    command.targets.first().outputSerial = QStringLiteral("serial-2");
    const QJsonObject json = toJson(command);
    const QJsonObject targetJson =
        payloadOf(json).value(QStringLiteral("targets")).toArray().at(0).toObject();
    QCOMPARE(targetJson.value(QStringLiteral("outputName")).toString(), QStringLiteral("HDMI-1"));
    QCOMPARE(targetJson.value(QStringLiteral("outputSerial")).toString(),
             QStringLiteral("serial-2"));

    QString error;
    const std::optional<Command> decoded = commandFromJson(json, &error);
    QVERIFY2(decoded.has_value(), qPrintable(error));
    QCOMPARE(decoded->targets.first().outputName, command.targets.first().outputName);
    QCOMPARE(decoded->targets.first().outputSerial, command.targets.first().outputSerial);

    QJsonObject wrongType = json;
    QJsonObject typedTarget = targetJson;
    typedTarget[QStringLiteral("outputSerial")] = 42;
    QJsonObject typedPayload = payloadOf(wrongType);
    typedPayload[QStringLiteral("targets")] = QJsonArray{typedTarget};
    wrongType[QStringLiteral("payload")] = typedPayload;
    QVERIFY(!commandFromJson(wrongType, &error));

    QJsonObject oversized = json;
    QJsonObject badTarget = targetJson;
    badTarget[QStringLiteral("outputSerial")] = QString(257, QLatin1Char('x'));
    QJsonObject payload = payloadOf(oversized);
    payload[QStringLiteral("targets")] = QJsonArray{badTarget};
    oversized[QStringLiteral("payload")] = payload;
    QVERIFY(!commandFromJson(oversized, &error));
}

void WindowProtocolTest::windowIdentityFieldsRoundTrip() {
    WindowInfo window = richWindow();
    Result result;
    result.id = QStringLiteral("req-rich");
    result.status = CapabilityStatus::Supported;
    result.windows = {window};

    const QJsonObject json = windowJson(window);
    QCOMPARE(json.value(QStringLiteral("desktopFileName")).toString(), window.desktopFileName);
    QCOMPARE(json.value(QStringLiteral("resourceClass")).toString(), window.resourceClass);
    QCOMPARE(json.value(QStringLiteral("resourceName")).toString(), window.resourceName);
    QCOMPARE(json.value(QStringLiteral("windowRole")).toString(), window.windowRole);
    QCOMPARE(json.value(QStringLiteral("normalWindow")).toBool(), window.normalWindow);
    QCOMPARE(json.value(QStringLiteral("transient")).toBool(), window.transient);
    QCOMPARE(json.value(QStringLiteral("pid")).toInt(-1), window.pid);
    QCOMPARE(json.value(QStringLiteral("outputName")).toString(), window.outputName);
    QCOMPARE(json.value(QStringLiteral("outputSerial")).toString(), window.outputSerial);

    QString error;
    const std::optional<Result> decoded = resultFromJson(toJson(result), &error);
    QVERIFY2(decoded.has_value(), qPrintable(error));
    const WindowInfo& got = decoded->windows.first();
    QCOMPARE(got.desktopFileName, window.desktopFileName);
    QCOMPARE(got.resourceClass, window.resourceClass);
    QCOMPARE(got.resourceName, window.resourceName);
    QCOMPARE(got.windowRole, window.windowRole);
    QCOMPARE(got.normalWindow, window.normalWindow);
    QCOMPARE(got.transient, window.transient);
    QCOMPARE(got.pid, window.pid);
    QCOMPARE(got.outputName, window.outputName);
    QCOMPARE(got.outputSerial, window.outputSerial);

    WindowInfo flags = richWindow();
    flags.normalWindow = false;
    flags.transient = true;
    flags.pid = -1;
    flags.windowRole = QString(300, QLatin1Char('r'));
    result.windows = {flags};
    const std::optional<Result> flagsDecoded = resultFromJson(toJson(result), &error);
    QVERIFY2(flagsDecoded.has_value(), qPrintable(error));
    QVERIFY(!flagsDecoded->windows.first().normalWindow);
    QVERIFY(flagsDecoded->windows.first().transient);
    QCOMPARE(flagsDecoded->windows.first().pid, -1);
    QCOMPARE(flagsDecoded->windows.first().windowRole.size(), 256);
}

void WindowProtocolTest::pushStateEmitsWindowEventWithoutCompleting() {
    WindowProtocolSession protocol(3000);
    bool completed = false;
    protocol.execute(sampleCommand(CommandKind::List),
                     [&completed](BackendResult) { completed = true; });
    QCOMPARE(protocol.pendingCount(), 1);

    QList<QPair<WindowInfo, bool>> events;
    QObject::connect(
        &protocol, &WindowProtocolSession::windowEvents, &protocol,
        [&events](const WindowInfo& info, bool added) { events.append(qMakePair(info, added)); });

    KWinAgentAdaptor adaptor(&protocol, nullptr);
    const WindowInfo window = richWindow();
    const QString addedId = QStringLiteral("event-added");
    const QByteArray addedJson =
        QJsonDocument(stateEvent(addedId, QStringLiteral("windowAdded"), window))
            .toJson(QJsonDocument::Compact);
    adaptor.PushState(addedId, QString::fromUtf8(addedJson));
    QCOMPARE(events.size(), 1);
    QVERIFY(events.first().second);
    QCOMPARE(events.first().first.id, window.id);
    QCOMPARE(events.first().first.outputName, window.outputName);
    QCOMPARE(events.first().first.outputSerial, window.outputSerial);
    QCOMPARE(events.first().first.desktopFileName, window.desktopFileName);
    QVERIFY(!completed);
    QCOMPARE(protocol.pendingCount(), 1);

    const QString removedId = QStringLiteral("event-removed");
    const QByteArray removedJson =
        QJsonDocument(stateEvent(removedId, QStringLiteral("windowRemoved"), window))
            .toJson(QJsonDocument::Compact);
    adaptor.PushState(removedId, QString::fromUtf8(removedJson));
    QCOMPARE(events.size(), 2);
    QVERIFY(!events.at(1).second);
    QVERIFY(!completed);
    QCOMPARE(protocol.pendingCount(), 1);

    protocol.handleMessage(responseFor(QStringLiteral("req-1"), CapabilityStatus::Supported));
    QVERIFY(completed);
    QCOMPARE(protocol.pendingCount(), 0);
}

void WindowProtocolTest::pushStateRejectsMalformedEvents() {
    WindowProtocolSession protocol(3000);
    int events = 0;
    QObject::connect(&protocol, &WindowProtocolSession::windowEvents, &protocol,
                     [&events](const WindowInfo&, bool) { ++events; });

    const WindowInfo window = richWindow();
    QJsonObject bad = stateEvent(QStringLiteral("bad"), QStringLiteral("windowAdded"), window);
    bad[QStringLiteral("version")] = 1;
    protocol.handleStateMessage(bad);
    QCOMPARE(events, 0);

    bad = stateEvent(QStringLiteral("bad"), QStringLiteral("explode"), window);
    protocol.handleStateMessage(bad);
    QCOMPARE(events, 0);

    bad = stateEvent(QStringLiteral("bad"), QStringLiteral("windowAdded"), window);
    bad[QStringLiteral("window")] = QJsonObject();
    protocol.handleStateMessage(bad);
    QCOMPARE(events, 0);
}

void WindowProtocolTest::oversizedPushPayloadsAreRejected() {
    WindowProtocolSession protocol(3000);
    bool completed = false;
    BackendResult result;
    protocol.execute(sampleCommand(CommandKind::List), [&completed, &result](BackendResult value) {
        completed = true;
        result = value;
    });
    QList<QPair<WindowInfo, bool>> events;
    QObject::connect(
        &protocol, &WindowProtocolSession::windowEvents, &protocol,
        [&events](const WindowInfo& info, bool added) { events.append(qMakePair(info, added)); });

    KWinAgentAdaptor adaptor(&protocol, nullptr);
    const QByteArray response =
        QJsonDocument(responseFor(QStringLiteral("req-1"), CapabilityStatus::Supported))
            .toJson(QJsonDocument::Compact);
    const QString oversized = paddedJson(response, kMaxPayloadBytes + 1);
    QCOMPARE(oversized.toUtf8().size(), kMaxPayloadBytes + 1);
    adaptor.PushResult(QStringLiteral("req-1"), oversized);
    QVERIFY(!completed);
    QCOMPARE(protocol.pendingCount(), 1);

    const WindowInfo window = richWindow();
    const QByteArray event =
        QJsonDocument(stateEvent(QStringLiteral("event-1"), QStringLiteral("windowAdded"), window))
            .toJson(QJsonDocument::Compact);
    adaptor.PushState(QStringLiteral("event-1"), paddedJson(event, kMaxPayloadBytes + 1));
    QCOMPARE(events.size(), 0);

    // Exact limit: the payload is still accepted and processed.
    adaptor.PushResult(QStringLiteral("req-1"), paddedJson(response, kMaxPayloadBytes));
    QVERIFY(completed);
    QCOMPARE(result.status, CapabilityStatus::Supported);
    adaptor.PushState(QStringLiteral("event-1"), QString::fromUtf8(event));
    QCOMPARE(events.size(), 1);
    QVERIFY(events.first().second);
    QCOMPARE(events.first().first.id, window.id);
}

void WindowProtocolTest::dbusPushFromOwnUidIsAccepted() {
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        QSKIP("session bus unavailable");
    }

    // D-Bus elements cannot start with a digit: prefix the UUID with a letter.
    const QString suffix = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString service = QStringLiteral("org.linuxcontext.test.Agent.a") + suffix;
    const QString path = QStringLiteral("/linuxcontext/test");
    WindowProtocolSession protocol(3000);
    bool completed = false;
    BackendResult result;
    protocol.execute(sampleCommand(CommandKind::List), [&completed, &result](BackendResult value) {
        completed = true;
        result = value;
    });
    AgentOwner owner;
    new KWinAgentAdaptor(&protocol, &owner);
    QVERIFY(bus.registerObject(path, &owner));
    QVERIFY(bus.registerService(service));

    const QByteArray payload =
        QJsonDocument(responseFor(QStringLiteral("req-1"), CapabilityStatus::Supported))
            .toJson(QJsonDocument::Compact);
    QDBusMessage call = QDBusMessage::createMethodCall(
        service, path, QStringLiteral("org.linuxcontext.Agent1"), QStringLiteral("PushResult"));

    call.setArguments({QStringLiteral("req-1"), paddedJson(payload, kMaxPayloadBytes + 1)});
    const QDBusMessage oversized = bus.call(call, QDBus::Block, 3000);
    QCOMPARE(oversized.type(), QDBusMessage::ErrorMessage);
    QCOMPARE(oversized.errorName(), QStringLiteral("org.freedesktop.DBus.Error.InvalidArgs"));
    QVERIFY(!completed);

    call.setArguments({QStringLiteral("req-1"), QString::fromUtf8(payload)});
    const QDBusMessage reply = bus.call(call, QDBus::Block, 3000);
    QVERIFY2(reply.type() != QDBusMessage::ErrorMessage, qPrintable(reply.errorMessage()));
    QVERIFY(completed);
    QCOMPARE(result.status, CapabilityStatus::Supported);

    bus.unregisterService(service);
    bus.unregisterObject(path);
}

void WindowProtocolTest::peerUidIsComparedWithProcessUid() {
    const auto ownUid = static_cast<uint>(::getuid());
    QVERIFY(KWinAgentAdaptor::uidIsAllowed(ownUid));
    QVERIFY(!KWinAgentAdaptor::uidIsAllowed(ownUid + 1));
}

void WindowProtocolTest::nextCommandChecksPeerUid() {
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        QSKIP("session bus unavailable");
    }

    const QString suffix = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString service = QStringLiteral("org.linuxcontext.test.Next.a") + suffix;
    const QString path = QStringLiteral("/linuxcontext/next");
    WindowProtocolSession protocol(3000);
    protocol.execute(sampleCommand(CommandKind::List), [](BackendResult) {});

    // Expected UID differs from real UID: the D-Bus call must be rejected without draining the queue.
    AgentOwner owner;
    new KWinAgentAdaptor(&protocol, &owner, static_cast<uint>(::getuid()) + 1);
    QVERIFY(bus.registerObject(path, &owner));
    QVERIFY(bus.registerService(service));

    QDBusMessage call = QDBusMessage::createMethodCall(
        service, path, QStringLiteral("org.linuxcontext.Agent1"), QStringLiteral("NextCommand"));
    const QDBusMessage reply = bus.call(call, QDBus::Block, 3000);
    QCOMPARE(reply.type(), QDBusMessage::ErrorMessage);
    QCOMPARE(reply.errorName(), QStringLiteral("org.freedesktop.DBus.Error.AccessDenied"));

    // Direct in-process: without D-Bus context, the queue is consumed normally.
    KWinAgentAdaptor direct(&protocol, nullptr);
    QVERIFY(!direct.NextCommand().isEmpty());
    QVERIFY(direct.NextCommand().isEmpty());

    bus.unregisterService(service);
    bus.unregisterObject(path);
}

void WindowProtocolTest::outputResolutionPrefersIdentityThenIndex() {
    const QList<WindowInfo> outputs = twoOutputs();
    WindowTarget target;
    QCOMPARE(resolveOutputIndex(outputs, target), -1);

    target.screen = 0;
    QCOMPARE(resolveOutputIndex(outputs, target), 0);
    target.screen = 99;
    QCOMPARE(resolveOutputIndex(outputs, target), -1);

    target.outputSerial = QStringLiteral("serial-2");
    QCOMPARE(resolveOutputIndex(outputs, target), 1); // identity beats fallback index
    target.outputSerial = QStringLiteral("missing-serial");
    QCOMPARE(resolveOutputIndex(outputs, target), -1); // no silent fallback

    target.outputSerial.clear();
    target.outputName = QStringLiteral("eDP-1");
    target.screen = 1;
    QCOMPARE(resolveOutputIndex(outputs, target), 0); // name beats fallback index
    target.outputName = QStringLiteral("missing-name");
    QCOMPARE(resolveOutputIndex(outputs, target), -1);
}

void WindowProtocolTest::restoreTargetsCarryOutputIdentity() {
    WindowRule rule;
    rule.windowId = QStringLiteral("{window-monitor}");
    rule.x = 10;
    rule.y = 20;
    rule.width = 800;
    rule.height = 600;
    rule.desktop = 1;
    rule.screen = 2;
    rule.selector.outputName = QStringLiteral("HDMI-1");
    rule.selector.outputSerial = QStringLiteral("serial-2");

    const WindowTarget target = targetFromRule(rule);
    QCOMPARE(target.windowId, rule.windowId);
    QCOMPARE(target.geometry, QRect(10, 20, 800, 600));
    QCOMPARE(target.desktop, 1);
    QCOMPARE(target.screen, 2);
    QCOMPARE(target.outputName, QStringLiteral("HDMI-1"));
    QCOMPARE(target.outputSerial, QStringLiteral("serial-2"));

    Command command;
    command.id = QStringLiteral("req-target");
    command.kind = CommandKind::Restore;
    command.targets = {target};
    QString error;
    const std::optional<Command> decoded = commandFromJson(toJson(command), &error);
    QVERIFY2(decoded.has_value(), qPrintable(error));
    QCOMPARE(decoded->targets.first().outputName, rule.selector.outputName);
    QCOMPARE(decoded->targets.first().outputSerial, rule.selector.outputSerial);
}

void WindowProtocolTest::unavailableMonitorIsNeverSuccess() {
    Command command = restoreCommand(QStringLiteral("req-monitor"));
    command.targets.first().outputName = QStringLiteral("HDMI-1");
    command.targets.first().outputSerial = QStringLiteral("serial-2");

    // The script responds with status "unavailable" and the structured identifier of the missing monitor.
    Result scriptResult;
    scriptResult.id = command.id;
    scriptResult.status = CapabilityStatus::Unavailable;
    scriptResult.unavailableMonitors = {QStringLiteral("serial-2")};
    const QJsonObject response = toJson(scriptResult);
    QCOMPARE(response.value(QStringLiteral("status")).toString(), QStringLiteral("unavailable"));
    QCOMPARE(response.value(QStringLiteral("unavailableMonitors")).toArray().at(0).toString(),
             QStringLiteral("serial-2"));

    QString error;
    const std::optional<Result> parsed = resultFromJson(response, &error);
    QVERIFY2(parsed.has_value(), qPrintable(error));
    QCOMPARE(parsed->unavailableMonitors, QStringList{QStringLiteral("serial-2")});
    const BackendResult backend = toBackendResult(*parsed);
    QCOMPARE(backend.status, CapabilityStatus::Unavailable);
    QVERIFY2(backend.message.contains(QStringLiteral("serial-2")), qPrintable(backend.message));

    WindowProtocolSession protocol(1000);
    bool done = false;
    BackendResult received;
    protocol.execute(command, [&done, &received](BackendResult value) {
        done = true;
        received = std::move(value);
    });
    protocol.handleMessage(response);
    QVERIFY(done);
    QCOMPARE(received.status, CapabilityStatus::Unavailable);
    QVERIFY(received.message.contains(QStringLiteral("target monitor does not exist")));
    QVERIFY(received.message.contains(QStringLiteral("serial-2")));
    QCOMPARE(protocol.pendingCount(), 0);
}

void WindowProtocolTest::allUnavailableMonitorsAreReported() {
    Result result;
    result.id = QStringLiteral("req-two-monitors");
    result.status = CapabilityStatus::Unavailable;
    result.unavailableMonitors = {QStringLiteral("serial-1"), QStringLiteral("HDMI-2")};

    BackendResult backend = toBackendResult(result);
    QCOMPARE(backend.status, CapabilityStatus::Unavailable);
    QVERIFY2(backend.message.contains(QStringLiteral("serial-1")), qPrintable(backend.message));
    QVERIFY2(backend.message.contains(QStringLiteral("HDMI-2")), qPrintable(backend.message));
    QCOMPARE(backend.message.count(QStringLiteral("target monitor does not exist")), 1);

    // A monitor already named in the message is not duplicated, but the second remains visible.
    result.message = QStringLiteral("serial-1 desligado");
    backend = toBackendResult(result);
    QCOMPARE(backend.status, CapabilityStatus::Unavailable);
    QCOMPARE(backend.message.count(QStringLiteral("serial-1")), 1);
    QVERIFY2(backend.message.contains(QStringLiteral("HDMI-2")), qPrintable(backend.message));
    QCOMPARE(backend.message.count(QStringLiteral("target monitor does not exist")), 1);
}

void WindowProtocolTest::unloadUsesLoadedScriptPath() {
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        QSKIP("session bus unavailable");
    }

    const QString suffix = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString service = QStringLiteral("org.linuxcontext.test.KWin.test") + suffix;
    QObject owner;
    auto* scripting = new FakeScriptingAdaptor(&owner);
    const QString pluginPath = QStringLiteral("/tmp/linux-context-fake/contents/code/main.js");
    scripting->markLoaded(pluginPath);
    QVERIFY(bus.registerObject(QStringLiteral("/Scripting"), &owner));
    QVERIFY(bus.registerService(service));

    KWinWindowBackend backend;
    backend.unloadScript(pluginPath, service);

    QCOMPARE(scripting->lastUnloaded(), pluginPath);
    QCOMPARE(scripting->loadedQueries(), 1);
    QVERIFY(!scripting->loaded());

    bus.unregisterService(service);
}

void WindowProtocolTest::listDisplaysCommandRoundTrip() {
    Command command;
    command.id = QStringLiteral("req-displays");
    command.kind = CommandKind::ListDisplays;

    const QJsonObject json = toJson(command);
    QCOMPARE(json.value(QStringLiteral("command")).toString(), QStringLiteral("listDisplays"));
    QCOMPARE(commandKindFromString(QStringLiteral("listDisplays")), CommandKind::ListDisplays);
    QVERIFY(!commandKindFromString(QStringLiteral("exec")).has_value());

    QString error;
    const std::optional<Command> decodedCommand = commandFromJson(json, &error);
    QVERIFY2(decodedCommand.has_value(), qPrintable(error));
    QCOMPARE(decodedCommand->kind, CommandKind::ListDisplays);

    QJsonObject invalidVersion = json;
    invalidVersion[QStringLiteral("version")] = kVersion + 1;
    QVERIFY(!commandFromJson(invalidVersion, &error));
    QVERIFY(error.contains(QStringLiteral("version"), Qt::CaseInsensitive));

    Result result;
    result.id = command.id;
    result.status = CapabilityStatus::Supported;
    result.displays = {sampleDisplay()};

    const QJsonObject response = toJson(result);
    const QJsonArray displays = response.value(QStringLiteral("displays")).toArray();
    QCOMPARE(displays.size(), 1);
    const QJsonObject item = displays.at(0).toObject();
    QCOMPARE(item.size(), 9);
    QCOMPARE(item.value(QStringLiteral("name")).toString(), QStringLiteral("eDP-1"));
    QCOMPARE(item.value(QStringLiteral("serialNumber")).toString(), QStringLiteral("serial-1"));
    QCOMPARE(item.value(QStringLiteral("width")).toInt(), 1920);
    QCOMPARE(item.value(QStringLiteral("height")).toInt(), 1080);
    QCOMPARE(item.value(QStringLiteral("scale")).toDouble(), 1.25);
    QCOMPARE(item.value(QStringLiteral("desktopCount")).toInt(), 2);
    QCOMPARE(item.value(QStringLiteral("x")).toInt(), 0);
    QCOMPARE(item.value(QStringLiteral("y")).toInt(), 0);
    QCOMPARE(item.value(QStringLiteral("hasLogicalOrigin")).toBool(), true);

    const std::optional<Result> decodedResult = resultFromJson(response, &error);
    QVERIFY2(decodedResult.has_value(), qPrintable(error));
    QCOMPARE(decodedResult->displays.size(), 1);
    QCOMPARE(decodedResult->displays.first().name, sampleDisplay().name);
    QCOMPARE(decodedResult->displays.first().serialNumber, sampleDisplay().serialNumber);
    QCOMPARE(decodedResult->displays.first().width, 1920);
    QCOMPARE(decodedResult->displays.first().height, 1080);
    QCOMPARE(decodedResult->displays.first().scale, 1.25);
    QCOMPARE(decodedResult->displays.first().desktopCount, 2);
    QCOMPARE(decodedResult->displays.first().logicalOriginX, 0);
    QCOMPARE(decodedResult->displays.first().logicalOriginY, 0);
    QCOMPARE(decodedResult->displays.first().hasLogicalOrigin, true);

    const BackendResult backend = toBackendResult(*decodedResult);
    QCOMPARE(backend.status, CapabilityStatus::Supported);
    QCOMPARE(backend.displays.size(), 1);
    QCOMPARE(backend.displays.first().serialNumber, QStringLiteral("serial-1"));
}

void WindowProtocolTest::displayPayloadsAreValidated() {
    Result result;
    result.id = QStringLiteral("req-displays");
    result.status = CapabilityStatus::Supported;
    result.displays = {sampleDisplay()};
    const QJsonObject response = toJson(result);
    const QJsonObject item = response.value(QStringLiteral("displays")).toArray().at(0).toObject();

    const auto withDisplays = [&response](const QJsonValue& value) {
        QJsonObject changed = response;
        changed.insert(QStringLiteral("displays"), value);
        return changed;
    };

    QString error;
    QVERIFY2(resultFromJson(response, &error).has_value(), qPrintable(error));

    QVERIFY(!resultFromJson(withDisplays(QJsonObject()), &error));
    QVERIFY(!resultFromJson(withDisplays(QJsonArray{QJsonObject()}), &error));

    QJsonObject bad = item;
    bad[QStringLiteral("width")] = 0;
    QVERIFY(!resultFromJson(withDisplays(QJsonArray{bad}), &error));

    bad = item;
    bad[QStringLiteral("height")] = -1;
    QVERIFY(!resultFromJson(withDisplays(QJsonArray{bad}), &error));

    bad = item;
    bad[QStringLiteral("scale")] = 0;
    QVERIFY(!resultFromJson(withDisplays(QJsonArray{bad}), &error));

    bad = item;
    bad[QStringLiteral("name")] = 42;
    QVERIFY(!resultFromJson(withDisplays(QJsonArray{bad}), &error));

    bad = item;
    bad[QStringLiteral("name")] = QString(257, QLatin1Char('x'));
    QVERIFY(!resultFromJson(withDisplays(QJsonArray{bad}), &error));

    bad = item;
    bad[QStringLiteral("desktopCount")] = -1;
    QVERIFY(!resultFromJson(withDisplays(QJsonArray{bad}), &error));

    QJsonArray tooMany;
    for (int i = 0; i <= 256; ++i) {
        tooMany.append(item);
    }
    QVERIFY(!resultFromJson(withDisplays(tooMany), &error));

    // Scripts older than inventory do not send the field; no screen is invented.
    QJsonObject oldResponse = response;
    oldResponse.remove(QStringLiteral("displays"));
    const std::optional<Result> old = resultFromJson(oldResponse, &error);
    QVERIFY2(old.has_value(), qPrintable(error));
    QVERIFY(old->displays.isEmpty());
}

void WindowProtocolTest::displayOriginRoundTripAndValidation() {
    DisplayInfo display = sampleDisplay();
    display.logicalOriginX = 1920;
    display.logicalOriginY = -1080;
    display.hasLogicalOrigin = true;

    Result result;
    result.id = QStringLiteral("req-origin");
    result.status = CapabilityStatus::Supported;
    result.displays = {display};

    const QJsonObject response = toJson(result);
    const QJsonObject item = response.value(QStringLiteral("displays")).toArray().at(0).toObject();
    QCOMPARE(item.value(QStringLiteral("x")).toInt(), 1920);
    QCOMPARE(item.value(QStringLiteral("y")).toInt(), -1080);
    QCOMPARE(item.value(QStringLiteral("hasLogicalOrigin")).toBool(), true);

    QString error;
    const std::optional<Result> decoded = resultFromJson(response, &error);
    QVERIFY2(decoded.has_value(), qPrintable(error));
    QCOMPARE(decoded->displays.size(), 1);
    const DisplayInfo& got = decoded->displays.first();
    QCOMPARE(got.logicalOriginX, 1920);
    QCOMPARE(got.logicalOriginY, -1080);
    QCOMPARE(got.hasLogicalOrigin, true);

    const BackendResult backend = toBackendResult(*decoded);
    QCOMPARE(backend.status, CapabilityStatus::Supported);
    QCOMPARE(backend.displays.size(), 1);
    QCOMPARE(backend.displays.first().logicalOriginX, 1920);
    QCOMPARE(backend.displays.first().logicalOriginY, -1080);
    QCOMPARE(backend.displays.first().hasLogicalOrigin, true);

    const auto withDisplays = [&response](const QJsonValue& value) {
        QJsonObject changed = response;
        changed.insert(QStringLiteral("displays"), value);
        return changed;
    };
    const auto withItem = [&withDisplays, &item](const QString& key, const QJsonValue& value) {
        QJsonObject bad = item;
        bad.insert(key, value);
        return withDisplays(QJsonArray{bad});
    };
    const auto withoutItemField = [&withDisplays, &item](const QString& key) {
        QJsonObject bad = item;
        bad.remove(key);
        return withDisplays(QJsonArray{bad});
    };

    // x/y must be finite integers within limits.
    QVERIFY(!resultFromJson(withItem(QStringLiteral("x"), QStringLiteral("1")), &error));
    QVERIFY(!resultFromJson(withItem(QStringLiteral("y"), true), &error));
    QVERIFY(!resultFromJson(withItem(QStringLiteral("x"), 1.5), &error));
    QVERIFY(!resultFromJson(withItem(QStringLiteral("y"), std::numeric_limits<double>::infinity()),
                            &error));
    QVERIFY(!resultFromJson(withItem(QStringLiteral("x"), static_cast<double>(100001)), &error));
    QVERIFY(!resultFromJson(withItem(QStringLiteral("y"), -100001), &error));

    // Missing/invalid hasLogicalOrigin or missing coordinates must be rejected (ambiguous
    // topology).
    QVERIFY(!resultFromJson(withoutItemField(QStringLiteral("x")), &error));
    QVERIFY(!resultFromJson(withoutItemField(QStringLiteral("y")), &error));
    QVERIFY(!resultFromJson(withoutItemField(QStringLiteral("hasLogicalOrigin")), &error));
    QVERIFY(!resultFromJson(withItem(QStringLiteral("hasLogicalOrigin"), 1), &error));
    QVERIFY(!resultFromJson(withItem(QStringLiteral("hasLogicalOrigin"), QStringLiteral("true")),
                            &error));
}

void WindowProtocolTest::staleScriptNeverInventsDisplays() {
    WindowProtocolSession protocol(1000);
    bool done = false;
    BackendResult received;
    Command command;
    command.id = QStringLiteral("req-stale");
    command.kind = CommandKind::ListDisplays;
    protocol.execute(command, [&done, &received](BackendResult value) {
        done = true;
        received = std::move(value);
    });
    QVERIFY(!protocol.nextCommand().isEmpty());

    Result stale;
    stale.id = command.id;
    stale.status = CapabilityStatus::Unsupported;
    stale.message = QStringLiteral("unknown command");
    stale.displays = {sampleDisplay()}; // inconsistent response is not promoted to inventory
    protocol.handleMessage(toJson(stale));

    QVERIFY(done);
    QCOMPARE(received.status, CapabilityStatus::Unsupported);
    QVERIFY(received.message.contains(QStringLiteral("unknown command")));
    QVERIFY(received.displays.isEmpty());
    QCOMPARE(protocol.pendingCount(), 0);
}

void WindowProtocolTest::listDisplaysDefaultIsUnavailable() {
    StubBackend backend;
    bool done = false;
    BackendResult result;
    backend.listDisplays([&done, &result](BackendResult value) {
        done = true;
        result = std::move(value);
    });
    QVERIFY(done);
    QCOMPARE(result.status, CapabilityStatus::Unavailable);
    QVERIFY(result.displays.isEmpty());
}

void WindowProtocolTest::scriptUsesDocumentedDisplayApi() {
    QFile script(QStringLiteral(":/org/linuxcontext/kwin/main.js"));
    QVERIFY(script.open(QIODevice::ReadOnly));
    const QByteArray source = script.readAll();
    QVERIFY(source.contains("listDisplays"));
    QVERIFY(source.contains("workspace.screens"));
    QVERIFY(source.contains("output.geometry"));
    QVERIFY(source.contains("output.devicePixelRatio"));
    QVERIFY(source.contains("output.serialNumber"));
    QVERIFY(source.contains("workspace.desktops.length"));
    QVERIFY(source.contains("unknown command"));
    QVERIFY(!source.contains("QProcess"));
}

void WindowProtocolTest::liveListDisplaysReturnsNonInventedInventory() {
    if (qgetenv("LINUXCONTEXT_LIVE_KWIN") != "1") {
        QSKIP("live KWin display inventory probe disabled");
    }

    KWinWindowBackend backend;
    bool initialized = false;
    CapabilityStatus status = CapabilityStatus::Failed;
    backend.initialize([&initialized, &status](CapabilityStatus value) {
        initialized = true;
        status = value;
    });
    QTRY_VERIFY_WITH_TIMEOUT(initialized, 8000);
    if (status != CapabilityStatus::Supported) {
        QSKIP(
            qPrintable(QStringLiteral("KWin backend not available: %1").arg(backend.lastError())));
    }

    bool listed = false;
    BackendResult inventory;
    backend.listDisplays([&listed, &inventory](BackendResult value) {
        listed = true;
        inventory = std::move(value);
    });
    QTRY_VERIFY_WITH_TIMEOUT(listed, 8000);
    qInfo() << "live KWin displays:" << static_cast<int>(inventory.status)
            << inventory.displays.size() << inventory.message;
    QCOMPARE(inventory.status, CapabilityStatus::Supported);
    QVERIFY(!inventory.displays.isEmpty());

    QSet<QString> names;
    QSet<QString> serials;
    for (const DisplayInfo& display : inventory.displays) {
        qInfo() << "display" << display.name << display.serialNumber << display.width
                << display.height << display.scale << display.desktopCount;
        QVERIFY(!display.name.isEmpty());
        QVERIFY(display.width > 0);
        QVERIFY(display.height > 0);
        QVERIFY(display.scale > 0);
        QVERIFY(display.desktopCount > 0);
        QVERIFY2(!names.contains(display.name), "invented or duplicated screen name");
        names.insert(display.name);
        if (!display.serialNumber.isEmpty()) {
            QVERIFY2(!serials.contains(display.serialNumber), "duplicated screen serial");
            serials.insert(display.serialNumber);
        }
    }

    // Inventory cross-checked with outputs the compositor assigns to windows; read-only.
    bool windowsListed = false;
    BackendResult windows;
    backend.listWindows([&windowsListed, &windows](BackendResult value) {
        windowsListed = true;
        windows = std::move(value);
    });
    QTRY_VERIFY_WITH_TIMEOUT(windowsListed, 8000);
    QCOMPARE(windows.status, CapabilityStatus::Supported);
    for (const WindowInfo& window : windows.windows) {
        if (!window.outputName.isEmpty()) {
            QVERIFY2(names.contains(window.outputName),
                     qPrintable(QStringLiteral("screen %1 of window %2 missing from inventory")
                                    .arg(window.outputName, window.id)));
        }
        if (!window.outputSerial.isEmpty() && !serials.isEmpty()) {
            QVERIFY2(serials.contains(window.outputSerial),
                     qPrintable(QStringLiteral("serial %1 of window %2 missing from inventory")
                                    .arg(window.outputSerial, window.id)));
        }
    }

    // Contagem independente fornecida pelo harness (ex.: kwin_wayland --output-count N).
    const QByteArray count = qgetenv("LINUXCONTEXT_LIVE_DISPLAY_COUNT");
    if (!count.isEmpty()) {
        bool ok = false;
        const int expected = count.toInt(&ok);
        QVERIFY2(ok && expected > 0, "invalid LINUXCONTEXT_LIVE_DISPLAY_COUNT");
        QCOMPARE(inventory.displays.size(), static_cast<qsizetype>(expected));
    } else {
        qInfo() << "compositor count not provided; quantity comparison omitted";
    }
}

void WindowProtocolTest::displayInventoryRejectsPartialEntries() {
    Result result;
    result.id = QStringLiteral("req-partial");
    result.status = CapabilityStatus::Supported;
    result.displays = {sampleDisplay()};
    const QJsonObject valid =
        toJson(result).value(QStringLiteral("displays")).toArray().at(0).toObject();

    QJsonObject invalid = valid;
    invalid[QStringLiteral("name")] = QStringLiteral("HDMI-1");
    invalid[QStringLiteral("serialNumber")] = QStringLiteral("serial-2");
    invalid[QStringLiteral("width")] = 0; // invalid output between two valid ones
    QJsonObject last = valid;
    last[QStringLiteral("name")] = QStringLiteral("DP-1");
    last[QStringLiteral("serialNumber")] = QStringLiteral("serial-3");
    last[QStringLiteral("width")] = 2560;

    QJsonObject response = toJson(result);
    response[QStringLiteral("displays")] = QJsonArray{valid, invalid, last};
    QString error;
    QVERIFY(!resultFromJson(response, &error));
    QVERIFY2(error.contains(QStringLiteral("width")), qPrintable(error));

    WindowProtocolSession protocol(1000);
    Command command;
    command.id = result.id;
    command.kind = CommandKind::ListDisplays;
    bool done = false;
    BackendResult received;
    protocol.execute(command, [&done, &received](BackendResult value) {
        done = true;
        received = std::move(value);
    });
    QVERIFY(!protocol.nextCommand().isEmpty());
    protocol.handleMessage(response);
    QVERIFY(done);
    QCOMPARE(received.status, CapabilityStatus::Failed);
    QVERIFY(received.displays.isEmpty());
    QCOMPARE(protocol.pendingCount(), 0);
}

QTEST_MAIN(WindowProtocolTest)

#include "tst_window_protocol.moc"
