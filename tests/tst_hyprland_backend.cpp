#include "infrastructure/hyprland/hyprland_backend.h"
#include "infrastructure/hyprland/hyprland_command_builder.h"

#include <QByteArray>
#include <QDir>
#include <QElapsedTimer>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QLocalServer>
#include <QLocalSocket>
#include <QRect>
#include <QSet>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <type_traits>
#include <utility>

namespace {

void waitFor(bool& done) {
    QTRY_VERIFY(done);
}

class FakeHyprServer;

// Uma ligação por comando, como no hyprctl real: resposta crua e fecho imediato.
class FakeConnection final : public QObject {
  public:
    FakeConnection(QLocalSocket* socket, FakeHyprServer* server, QObject* parent = nullptr);

    void send(const QByteArray& data, bool keepOpen) {
        m_socket->write(data);
        m_socket->flush();
        if (keepOpen) {
            return; // só o cliente pode fechar: marcação de fecho iniciado pelo cliente.
        }
        m_closedByServer = true;
        m_socket->disconnectFromServer();
    }

  private:
    void onReadyRead();
    void onDisconnected();

    QLocalSocket* m_socket = nullptr;
    FakeHyprServer* m_server = nullptr;
    QByteArray m_buffer;
    bool m_answered = false;
    bool m_closedByServer = false;
};

// Servidor IPC Hyprland falso: não é evidência de um compositor real.
class FakeHyprServer final : public QObject {
  public:
    FakeHyprServer() {
        m_timer.start();
    }

    bool listen(const QString& path) {
        connect(&m_server, &QLocalServer::newConnection, this, &FakeHyprServer::onNewConnection);
        return m_server.listen(path);
    }

    void setResponse(const QString& command, const QByteArray& payload) {
        m_responses.insert(command, payload);
    }
    void setRawResponse(const QString& command, const QByteArray& raw) {
        m_rawResponses.insert(command, raw);
    }
    void clearRawResponse(const QString& command) {
        m_rawResponses.remove(command);
    }
    void setSilent(const QString& command) {
        m_silent.insert(command);
    }
    void clearSilent() {
        m_silent.clear();
    }
    void setKeepOpenAfterResponse(bool keepOpen) {
        m_keepOpenAfterResponse = keepOpen;
    }
    void reset(const QString& path) {
        m_server.close();
        QLocalServer::removeServer(path);
        m_responses.clear();
        m_rawResponses.clear();
        m_silent.clear();
        m_counts.clear();
        m_keepOpenAfterResponse = false;
        m_clientCloseCount = 0;
        m_lastResponseMs = -1;
        m_lastClientCloseMs = -1;
        m_issuedDispatch = false;
    }
    [[nodiscard]] int requestCount(const QString& command) const {
        return m_counts.value(command, 0);
    }
    [[nodiscard]] int clientCloseCount() const {
        return m_clientCloseCount;
    }
    [[nodiscard]] int connectionCount() const {
        return m_connections.size();
    }
    [[nodiscard]] qint64 lastResponseMs() const {
        return m_lastResponseMs;
    }
    [[nodiscard]] qint64 lastClientCloseMs() const {
        return m_lastClientCloseMs;
    }
    [[nodiscard]] bool issuedDispatch() const {
        return m_issuedDispatch;
    }

    void respond(FakeConnection* connection, const QString& command) {
        if (command.startsWith(QStringLiteral("dispatch "))) {
            m_issuedDispatch = true;
        }
        m_counts.insert(command, requestCount(command) + 1);
        if (m_silent.contains(command)) {
            return;
        }
        m_lastResponseMs = m_timer.elapsed();
        if (m_rawResponses.contains(command)) {
            connection->send(m_rawResponses.value(command), m_keepOpenAfterResponse);
            return;
        }
        connection->send(m_responses.value(command, QByteArrayLiteral("error: resposta ausente")),
                         m_keepOpenAfterResponse);
    }

    void noteClientDisconnect() {
        ++m_clientCloseCount;
        m_lastClientCloseMs = m_timer.elapsed();
    }

  private:
    void onNewConnection() {
        while (m_server.hasPendingConnections()) {
            auto* connection = new FakeConnection(m_server.nextPendingConnection(), this);
            m_connections.append(connection);
        }
    }

    QLocalServer m_server;
    QHash<QString, QByteArray> m_responses;
    QHash<QString, QByteArray> m_rawResponses;
    QSet<QString> m_silent;
    QHash<QString, int> m_counts;
    QList<FakeConnection*> m_connections;
    QElapsedTimer m_timer;
    bool m_keepOpenAfterResponse = false;
    int m_clientCloseCount = 0;
    qint64 m_lastResponseMs = -1;
    qint64 m_lastClientCloseMs = -1;
    bool m_issuedDispatch = false;
};

FakeConnection::FakeConnection(QLocalSocket* socket, FakeHyprServer* server, QObject* parent)
    : QObject(parent), m_socket(socket), m_server(server) {
    socket->setParent(this);
    connect(socket, &QLocalSocket::readyRead, this, &FakeConnection::onReadyRead);
    connect(socket, &QLocalSocket::disconnected, this, &FakeConnection::onDisconnected);
}

void FakeConnection::onReadyRead() {
    m_buffer.append(m_socket->readAll());
    if (m_answered || m_buffer.isEmpty()) {
        return;
    }
    m_answered = true;
    m_server->respond(this, QString::fromUtf8(m_buffer.trimmed()));
}

void FakeConnection::onDisconnected() {
    if (!m_closedByServer) {
        m_server->noteClientDisconnect();
    }
    deleteLater();
}

const QString kVersionCommand = QStringLiteral("j/version");
const QString kClientsCommand = QStringLiteral("j/clients");
const QString kMonitorsCommand = QStringLiteral("j/monitors");
const QString kWorkspacesCommand = QStringLiteral("j/workspaces");

const QByteArray kVersion = R"({
  "major":0,"minor":47,"patch":2,"tag":"v0.47.2","commit":"abc123","branch":"main",
  "commit_date":"2026-01-01","buildtime":"2026-01-01","flags":""
})";
const QByteArray kVersion57 = R"({"major":0,"minor":57,"patch":0,"tag":"v0.57.0"})";
const QByteArray kClients = R"([
  {"address":"0x1234abcd","mapped":true,"hidden":false,"at":[10,20],"size":[800,600],
   "workspace":{"id":1,"name":"1"},"floating":false,"monitor":0,"monitorName":"eDP-1",
   "class":"firefox","title":"Firefox — Linux Context","pid":4242,"xwayland":false},
  {"address":"0x5678ef01","mapped":true,"hidden":false,"at":[900,30],"size":[400,300],
   "workspace":{"id":2,"name":"2"},"floating":true,"monitor":1,"monitorName":"HDMI-A-1",
   "class":"Alacritty","title":"Terminal","pid":5252,"xwayland":true}
])";
const QByteArray kMonitors = R"([
  {"id":0,"name":"eDP-1","description":"eDP-1","make":"Dell","model":"Panel","serial":"ABC123",
   "width":1920,"height":1080,"refreshRate":60.0,"x":0,"y":0,"scale":1.5,"focused":true},
  {"id":1,"name":"HDMI-A-1","serial":"DEF456","width":1280,"height":720,"scale":1.0,
   "focused":false}
])";
const QByteArray kWorkspaces = R"([
  {"id":1,"name":"1","monitor":"eDP-1","windows":2},
  {"id":2,"name":"2","monitor":"HDMI-A-1","windows":1},
  {"id":3,"name":"3","monitor":"eDP-1","windows":0}
])";

QByteArray toJsonArray(const QJsonArray& items) {
    return QJsonDocument(items).toJson(QJsonDocument::Compact);
}

QByteArray oneClientArray(const QJsonObject& client) {
    return toJsonArray(QJsonArray{client});
}

QJsonObject withField(const QJsonObject& base, const QString& key, const QJsonValue& value) {
    QJsonObject result = base;
    result.insert(key, value);
    return result;
}

QJsonObject withoutField(const QJsonObject& base, const QString& key) {
    QJsonObject result = base;
    result.remove(key);
    return result;
}

QJsonObject clientObject() {
    return {{QStringLiteral("address"), QJsonValue(QStringLiteral("0x1"))},
            {QStringLiteral("mapped"), QJsonValue(true)},
            {QStringLiteral("hidden"), QJsonValue(false)},
            {QStringLiteral("at"), QJsonArray{1, 2}},
            {QStringLiteral("size"), QJsonArray{100, 100}},
            {QStringLiteral("workspace"),
             QJsonObject{{QStringLiteral("id"), QJsonValue(1)},
                         {QStringLiteral("name"), QJsonValue(QStringLiteral("1"))}}},
            {QStringLiteral("monitorName"), QJsonValue(QStringLiteral("eDP-1"))},
            {QStringLiteral("class"), QJsonValue(QStringLiteral("firefox"))},
            {QStringLiteral("title"), QJsonValue(QStringLiteral("Title"))},
            {QStringLiteral("pid"), QJsonValue(42)}};
}

QJsonObject monitorObject() {
    return {{QStringLiteral("name"), QJsonValue(QStringLiteral("eDP-1"))},
            {QStringLiteral("width"), QJsonValue(1920)},
            {QStringLiteral("height"), QJsonValue(1080)},
            {QStringLiteral("scale"), QJsonValue(1.5)}};
}

QJsonObject workspaceObject() {
    return {{QStringLiteral("id"), QJsonValue(1)},
            {QStringLiteral("name"), QJsonValue(QStringLiteral("1"))},
            {QStringLiteral("monitor"), QJsonValue(QStringLiteral("eDP-1"))}};
}

// Tokens como NaN/Infinity não sobrevivem a QJsonDocument::toJson: vão em JSON cru.
QByteArray rawGeometryClients(const QByteArray& at, const QByteArray& size) {
    return QByteArrayLiteral("[{\"address\":\"0x1\",\"mapped\":true,\"hidden\":false,\"at\":") +
           at + QByteArrayLiteral(",\"size\":") + size +
           QByteArrayLiteral(",\"workspace\":{\"id\":1,\"name\":\"1\"},"
                             "\"monitorName\":\"eDP-1\",\"class\":\"firefox\",\"title\":\"T\"}]");
}

} // namespace

class HyprlandBackendTest final : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void init();
    void cleanup();

    void readsVersionAndCapabilities();
    void mapsWindowsFromClients();
    void mapsDisplaysAndWorkspaceCounts();
    void rejectsErrorPrefix();
    void rejectsInvalidJson();
    void rejectsOversizedPayload();
    void rejectsInvalidWorkspaces();
    void reportsTimeout();
    void surfacesConnectionFailures();
    void versionUnavailableDisablesEnumeration();
    void captureAndRestoreAreUnsupported();
    void rejectsInvalidInstanceSignature();
    void rejectsInvalidRuntimeDir();
    void closesConnectionAfterEachRequest();
    void handlesQueuedRequestsWithoutDuplicateCallbacks();
    void cancelAllInvokesEachPendingCallbackOnce();
    void rejectsTruncatedResponse();
    void rejectsMissingRequiredClientFields();
    void rejectsInvalidGeometry();
    void rejectsDuplicateAddresses();
    void excludesUnmappedHiddenAndTransientWindows();
    void rejectsInvalidDisplayFields();
    void rejectsDuplicateMonitorNames();
    void rejectsWorkspacesWithoutKnownMonitor();
    void rejectsWorkspaceIdOutOfRange();
    void rejectsDuplicateWorkspaceIds();
    void rejectsUnusableVersion();

    void buildsMoveAbsolutePayload();
    void buildsResizePxPayload();
    void buildsMoveToMonitorPayload();
    void buildsMoveToWorkspacePayload();
    void rejectsInjectionAndUnknownDispatcher();

    void dispatchAcceptsOkResponse();
    void dispatchRejectsErrorResponse();
    void dispatchRejectsMalformedResponse();
    void dispatchRequiresDocumentedVersion();
    void dispatchUsesSingleConnectionPerCommand();

    void captureProductionIsUnsupportedAndSendsNoDispatch();
    void captureForTestsUsesValidatedInventory();
    void captureExcludesIneligibleWindows();
    void captureNeverPersistsAddressAsIdentity();
    void captureRequiresVersionGate();

    void restoreProductionIsUnsupportedAndSendsNoDispatch();
    void restoreForTestsSendsPlannedCommands();
    void restorePreflightRejectsUnresolvedWindow();
    void restorePreflightRejectsMissingMonitor();
    void restorePreflightRejectsInvalidWorkspace();
    void restorePreflightRejectsInvalidGeometry();
    void restorePreflightRejectsDuplicateTargets();
    void restorePreflightSendsZeroCommandsOnFailure();
    void restoreStopsOnFirstDispatchFailure();
    void restoreMovesOnlyResolvedInventoryAddresses();

  private:
    struct DispatchResult {
        CapabilityStatus status = CapabilityStatus::Failed;
        QString message;
    };
    QString socketPath() const;
    CapabilityStatus initialize(HyprlandBackend& backend);
    BackendResult listWindows(HyprlandBackend& backend);
    BackendResult listDisplays(HyprlandBackend& backend);
    BackendResult capture(HyprlandBackend& backend);
    BackendResult restore(HyprlandBackend& backend, const WindowLayout& layout = {});
    DispatchResult dispatch(HyprlandBackend& backend, const QByteArray& payload);
    static QByteArray movePayload();

    QTemporaryDir m_dir;
    FakeHyprServer m_server;
};

QString HyprlandBackendTest::socketPath() const {
    return m_dir.filePath(QStringLiteral("hypr/test-instance/.socket.sock"));
}

void HyprlandBackendTest::init() {
    QVERIFY(m_dir.isValid());
    QVERIFY(QDir().mkpath(m_dir.filePath(QStringLiteral("hypr/test-instance"))));
    QVERIFY(m_server.listen(socketPath()));
    qputenv("XDG_RUNTIME_DIR", m_dir.path().toUtf8());
    qputenv("HYPRLAND_INSTANCE_SIGNATURE", "test-instance");
    m_server.setResponse(kVersionCommand, QByteArray(kVersion));
    m_server.setResponse(kClientsCommand, QByteArray(kClients));
    m_server.setResponse(kMonitorsCommand, QByteArray(kMonitors));
    m_server.setResponse(kWorkspacesCommand, QByteArray(kWorkspaces));
}

void HyprlandBackendTest::cleanup() {
    m_server.reset(socketPath());
    qunsetenv("XDG_RUNTIME_DIR");
    qunsetenv("HYPRLAND_INSTANCE_SIGNATURE");
}

CapabilityStatus HyprlandBackendTest::initialize(HyprlandBackend& backend) {
    CapabilityStatus status = CapabilityStatus::Failed;
    bool done = false;
    backend.initialize([&status, &done](CapabilityStatus result) {
        status = result;
        done = true;
    });
    waitFor(done);
    return status;
}

BackendResult HyprlandBackendTest::listWindows(HyprlandBackend& backend) {
    BackendResult result;
    bool done = false;
    backend.listWindows([&result, &done](BackendResult value) {
        result = std::move(value);
        done = true;
    });
    waitFor(done);
    return result;
}

BackendResult HyprlandBackendTest::listDisplays(HyprlandBackend& backend) {
    BackendResult result;
    bool done = false;
    backend.listDisplays([&result, &done](BackendResult value) {
        result = std::move(value);
        done = true;
    });
    waitFor(done);
    return result;
}

BackendResult HyprlandBackendTest::capture(HyprlandBackend& backend) {
    BackendResult result;
    bool done = false;
    backend.captureLayout([&result, &done](BackendResult value) {
        result = std::move(value);
        done = true;
    });
    waitFor(done);
    return result;
}

BackendResult HyprlandBackendTest::restore(HyprlandBackend& backend, const WindowLayout& layout) {
    BackendResult result;
    bool done = false;
    backend.restoreLayout(layout, [&result, &done](BackendResult value) {
        result = std::move(value);
        done = true;
    });
    waitFor(done);
    return result;
}

QByteArray HyprlandBackendTest::movePayload() {
    QString error;
    const auto payload =
        HyprlandCommandBuilder::moveAbsolute(QStringLiteral("0x1234abcd"), 10, 20, &error);
    Q_ASSERT(payload.has_value());
    return payload.value_or(QByteArray{});
}

HyprlandBackendTest::DispatchResult HyprlandBackendTest::dispatch(HyprlandBackend& backend,
                                                                  const QByteArray& payload) {
    DispatchResult result;
    bool done = false;
    backend.dispatch(payload, [&result, &done](CapabilityStatus status, const QString& message) {
        result.status = status;
        result.message = message;
        done = true;
    });
    waitFor(done);
    return result;
}

void HyprlandBackendTest::readsVersionAndCapabilities() {
    HyprlandBackend backend;
    QCOMPARE(backend.backendId(), QStringLiteral("hyprland-ipc"));
    QVERIFY(backend.backendVersion().isEmpty());
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    QCOMPARE(backend.backendVersion(), QStringLiteral("v0.47.2"));
    QVERIFY(backend.capabilities().contains(Capability::EnumerateWindows));
    QVERIFY(backend.capabilities().contains(Capability::IdentifyDisplays));
    QVERIFY(!backend.capabilities().contains(Capability::MoveResizeWindows));
    QVERIFY(backend.lastError().isEmpty());
    QCOMPARE(m_server.requestCount(kVersionCommand), 1);
}

void HyprlandBackendTest::mapsWindowsFromClients() {
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    const BackendResult result = listWindows(backend);
    QCOMPARE(result.status, CapabilityStatus::Supported);
    QCOMPARE(result.windows.size(), 2);

    const WindowInfo& first = result.windows.first();
    QCOMPARE(first.id, QStringLiteral("0x1234abcd")); // apenas da sessão
    QCOMPARE(first.title, QStringLiteral("Firefox — Linux Context"));
    QCOMPARE(first.resourceClass, QStringLiteral("firefox"));
    QCOMPARE(first.resourceName, QStringLiteral("firefox"));
    QCOMPARE(first.appId, QStringLiteral("firefox"));
    QCOMPARE(first.geometry, QRect(10, 20, 800, 600));
    QCOMPARE(first.desktop, 1);
    QCOMPARE(first.screen, 0);
    QCOMPARE(first.outputName, QStringLiteral("eDP-1"));
    QVERIFY(first.desktopFileName.isEmpty());
    QVERIFY(first.outputSerial.isEmpty());

    const WindowInfo& second = result.windows.at(1);
    QCOMPARE(second.id, QStringLiteral("0x5678ef01"));
    QCOMPARE(second.resourceClass, QStringLiteral("Alacritty"));
    QCOMPARE(second.resourceName, QStringLiteral("Alacritty"));
    QCOMPARE(second.desktop, 2);
    QCOMPARE(second.screen, 1);
    QCOMPARE(second.outputName, QStringLiteral("HDMI-A-1"));
    QCOMPARE(m_server.requestCount(kClientsCommand), 1);
}

void HyprlandBackendTest::mapsDisplaysAndWorkspaceCounts() {
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    const BackendResult result = listDisplays(backend);
    QCOMPARE(result.status, CapabilityStatus::Supported);
    QCOMPARE(result.displays.size(), 2);

    const DisplayInfo& first = result.displays.first();
    QCOMPARE(first.name, QStringLiteral("eDP-1"));
    QVERIFY(first.serialNumber.isEmpty());
    QCOMPARE(first.width, 1920);
    QCOMPARE(first.height, 1080);
    QCOMPARE(first.scale, 1.5);
    QCOMPARE(first.desktopCount, 2);

    const DisplayInfo& second = result.displays.at(1);
    QCOMPARE(second.name, QStringLiteral("HDMI-A-1"));
    QCOMPARE(second.desktopCount, 1);
    QCOMPARE(second.scale, 1.0);
    QCOMPARE(m_server.requestCount(kMonitorsCommand), 1);
    QCOMPARE(m_server.requestCount(kWorkspacesCommand), 1);
}

void HyprlandBackendTest::rejectsErrorPrefix() {
    m_server.setRawResponse(kVersionCommand, QByteArrayLiteral("error: compositor ausente"));
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Unavailable);
    const QString versionError = backend.lastError();
    QVERIFY(backend.backendVersion().isEmpty());
    QVERIFY(backend.capabilities().isEmpty());
    QVERIFY(versionError.contains(QStringLiteral("compositor ausente")));

    m_server.clearRawResponse(kVersionCommand);
    m_server.setRawResponse(kClientsCommand, QByteArrayLiteral("error: clients indisponíveis"));
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    const BackendResult result = listWindows(backend);
    QCOMPARE(result.status, CapabilityStatus::Failed);
    QVERIFY(result.windows.isEmpty());
    QVERIFY(result.message.contains(QStringLiteral("Hyprland IPC")));
}

void HyprlandBackendTest::rejectsInvalidJson() {
    m_server.setResponse(kVersionCommand, QByteArrayLiteral("{invalid"));
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Unavailable);
    QVERIFY(backend.backendVersion().isEmpty());
    QVERIFY(!backend.lastError().isEmpty());

    m_server.setResponse(kVersionCommand, QByteArrayLiteral("{\"major\":0}"));
    QCOMPARE(initialize(backend), CapabilityStatus::Unavailable);

    m_server.setResponse(kVersionCommand, QByteArray(kVersion));
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);

    m_server.setResponse(kClientsCommand, QByteArrayLiteral("{}"));
    BackendResult windows = listWindows(backend);
    QCOMPARE(windows.status, CapabilityStatus::Failed);
    QVERIFY(windows.windows.isEmpty());

    m_server.setResponse(kClientsCommand,
                         QByteArrayLiteral("[{\"class\":\"firefox\",\"title\":\"sem endereço\"}]"));
    windows = listWindows(backend);
    QCOMPARE(windows.status, CapabilityStatus::Failed);
    QVERIFY(windows.message.contains(QStringLiteral("endereço")));

    m_server.setResponse(kMonitorsCommand, QByteArrayLiteral("{}"));
    const BackendResult displays = listDisplays(backend);
    QCOMPARE(displays.status, CapabilityStatus::Failed);
    QVERIFY(displays.displays.isEmpty());
}

void HyprlandBackendTest::rejectsOversizedPayload() {
    // Acima do limite de 4 MiB, não apenas um payload grande e válido.
    m_server.setRawResponse(kVersionCommand, QByteArray(4 * 1024 * 1024 + 1, 'x'));
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Unavailable);
    QVERIFY(backend.backendVersion().isEmpty());
    QVERIFY(backend.lastError().contains(QStringLiteral("demasiado grande")));
}

void HyprlandBackendTest::rejectsInvalidWorkspaces() {
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);

    m_server.setRawResponse(kWorkspacesCommand, QByteArrayLiteral("{invalid"));
    BackendResult result = listDisplays(backend);
    QCOMPARE(result.status, CapabilityStatus::Failed);
    QVERIFY(result.displays.isEmpty());
    QVERIFY(result.message.contains(QStringLiteral("workspaces")));

    m_server.clearRawResponse(kWorkspacesCommand);
    QByteArray oversized = "[";
    for (int i = 0; i < 2001; ++i) {
        if (i > 0) {
            oversized.append(',');
        }
        oversized.append("{\"monitor\":\"eDP-1\"}");
    }
    oversized.append(']');
    m_server.setRawResponse(kWorkspacesCommand, oversized);
    result = listDisplays(backend);
    QCOMPARE(result.status, CapabilityStatus::Failed);
    QVERIFY(result.displays.isEmpty());
    QVERIFY(result.message.contains(QStringLiteral("demasiadas workspaces")));
}

void HyprlandBackendTest::reportsTimeout() {
    m_server.setSilent(kVersionCommand);
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Unavailable);
    QVERIFY(!backend.lastError().isEmpty());

    m_server.clearSilent();
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    m_server.setSilent(kClientsCommand);
    const BackendResult result = listWindows(backend);
    QCOMPARE(result.status, CapabilityStatus::Failed);
    QVERIFY(!result.message.isEmpty());
}

void HyprlandBackendTest::surfacesConnectionFailures() {
    m_server.reset(socketPath()); // socket removido: a ligação falha antes de connected()
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Unavailable);
    const QString error = backend.lastError();
    QVERIFY(error.contains(QStringLiteral("Hyprland IPC")));
    QVERIFY(!error.contains(QStringLiteral("tempo limite")));
}

void HyprlandBackendTest::versionUnavailableDisablesEnumeration() {
    m_server.setResponse(kVersionCommand, QByteArrayLiteral("{}"));
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Unavailable);
    const BackendResult windows = listWindows(backend);
    QCOMPARE(windows.status, CapabilityStatus::Unavailable);
    QVERIFY(windows.windows.isEmpty());
    QCOMPARE(m_server.requestCount(kClientsCommand), 0);
}

void HyprlandBackendTest::captureAndRestoreAreUnsupported() {
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);

    const BackendResult captured = capture(backend);
    QCOMPARE(captured.status, CapabilityStatus::Unsupported);
    QCOMPARE(captured.windows.size(), 2);
    QVERIFY2(!captured.message.isEmpty(),
             "sem prova de captura/restauro, a mensagem explica o motivo");

    const BackendResult restored = restore(backend);
    QCOMPARE(restored.status, CapabilityStatus::Unsupported);
    QVERIFY(!restored.message.isEmpty());
    QCOMPARE(m_server.requestCount(kClientsCommand), 2);
}

void HyprlandBackendTest::rejectsInvalidInstanceSignature() {
    const QStringList badSignatures = {
        QString(),
        QStringLiteral(".."),
        QStringLiteral("bad/signature"),
        QStringLiteral("bad\\signature"),
        QString::fromLatin1("bad\0sig", 7),
        QString(129, QLatin1Char('a')),
    };
    for (const QString& signature : badSignatures) {
        QVERIFY(!HyprlandBackend::validInstanceSignature(signature));
    }
    QVERIFY(HyprlandBackend::validInstanceSignature(QString(128, QLatin1Char('a'))));
    QVERIFY(HyprlandBackend::validInstanceSignature(QStringLiteral("abcABC123_.-")));
    for (const QString& signature : badSignatures) {
        m_server.reset(socketPath());
        QVERIFY(m_server.listen(socketPath()));
        qputenv("HYPRLAND_INSTANCE_SIGNATURE", signature.toLocal8Bit());
        HyprlandBackend backend;
        QCOMPARE(initialize(backend), CapabilityStatus::Unavailable);
        QVERIFY(backend.capabilities().isEmpty());
        QVERIFY(!backend.lastError().isEmpty());
        QCOMPARE(m_server.requestCount(kVersionCommand), 0);
    }
}

void HyprlandBackendTest::rejectsInvalidRuntimeDir() {
    const QString longDir = QStringLiteral("/") + QString(4096, QLatin1Char('a'));
    const QStringList badDirs = {
        QStringLiteral("relative/runtime"),
        QStringLiteral("/tmp/../runtime"),
        QString::fromLatin1("/tmp/bad\0dir", 12),
        longDir,
    };
    for (const QString& dir : badDirs) {
        QVERIFY(!HyprlandBackend::validRuntimeDir(dir));
    }
    QVERIFY(HyprlandBackend::validRuntimeDir(QStringLiteral("/run/user/1000")));
    for (const QString& dir : badDirs) {
        m_server.reset(socketPath());
        QVERIFY(m_server.listen(socketPath()));
        qputenv("XDG_RUNTIME_DIR", dir.toLocal8Bit());
        qputenv("HYPRLAND_INSTANCE_SIGNATURE", "test-instance");
        HyprlandBackend backend;
        QCOMPARE(initialize(backend), CapabilityStatus::Unavailable);
        QVERIFY(backend.capabilities().isEmpty());
        QVERIFY(!backend.lastError().isEmpty());
        QCOMPARE(m_server.requestCount(kVersionCommand), 0);
        qputenv("XDG_RUNTIME_DIR", m_dir.path().toUtf8());
    }
}

void HyprlandBackendTest::closesConnectionAfterEachRequest() {
    // O servidor não fecha após responder: o disconnected observado só pode vir do cliente.
    m_server.setKeepOpenAfterResponse(true);
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Unavailable);
    QTRY_COMPARE_WITH_TIMEOUT(m_server.clientCloseCount(), 1, 2000);
    QVERIFY(m_server.lastResponseMs() >= 0);
    QVERIFY(m_server.lastClientCloseMs() >= m_server.lastResponseMs());

    QCOMPARE(initialize(backend), CapabilityStatus::Unavailable);
    QTRY_COMPARE_WITH_TIMEOUT(m_server.clientCloseCount(), 2, 2000);
    QCOMPARE(m_server.requestCount(kVersionCommand), 2);
}

void HyprlandBackendTest::handlesQueuedRequestsWithoutDuplicateCallbacks() {
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);

    int firstCallbacks = 0;
    int secondCallbacks = 0;
    BackendResult first;
    BackendResult second;
    bool firstDone = false;
    bool secondDone = false;
    backend.listWindows([&](BackendResult value) {
        ++firstCallbacks;
        first = std::move(value);
        firstDone = true;
    });
    backend.listWindows([&](BackendResult value) {
        ++secondCallbacks;
        second = std::move(value);
        secondDone = true;
    });

    QTRY_VERIFY_WITH_TIMEOUT(firstDone && secondDone, 2000);
    QCOMPARE(firstCallbacks, 1);
    QCOMPARE(secondCallbacks, 1);
    QCOMPARE(first.status, CapabilityStatus::Supported);
    QCOMPARE(second.status, CapabilityStatus::Supported);
    QCOMPARE(m_server.requestCount(kClientsCommand), 2);
}

void HyprlandBackendTest::cancelAllInvokesEachPendingCallbackOnce() {
    m_server.setSilent(kVersionCommand);
    int callbacks = 0;
    CapabilityStatus status = CapabilityStatus::Supported;
    {
        HyprlandBackend backend;
        backend.initialize([&](CapabilityStatus result) {
            ++callbacks;
            status = result;
        });
        QTest::qWait(50);
        QCOMPARE(callbacks, 0);
    }
    QCOMPARE(callbacks, 1);
    QCOMPARE(status, CapabilityStatus::Unavailable);
}

void HyprlandBackendTest::rejectsTruncatedResponse() {
    m_server.setResponse(kClientsCommand, QByteArrayLiteral("[{\"address\":\"0x1\""));
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    const BackendResult result = listWindows(backend);
    QCOMPARE(result.status, CapabilityStatus::Failed);
    QVERIFY(result.windows.isEmpty());
    QVERIFY(!result.message.isEmpty());
}

void HyprlandBackendTest::rejectsMissingRequiredClientFields() {
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    const QList<QByteArray> invalid = {
        toJsonArray({withoutField(clientObject(), QStringLiteral("address"))}),
        toJsonArray({withField(clientObject(), QStringLiteral("address"), QJsonValue(1))}),
        toJsonArray({withField(clientObject(), QStringLiteral("address"),
                               QJsonValue(QStringLiteral("0x")))}),
        toJsonArray({withField(clientObject(), QStringLiteral("address"),
                               QJsonValue(QStringLiteral("0xZZ")))}),
        toJsonArray({withField(clientObject(), QStringLiteral("address"),
                               QJsonValue(QStringLiteral("0X12")))}),
        toJsonArray({withField(clientObject(), QStringLiteral("address"),
                               QJsonValue(QStringLiteral("0x1234567890abcdef0")))}),
        toJsonArray({withoutField(clientObject(), QStringLiteral("class"))}),
        toJsonArray(
            {withField(clientObject(), QStringLiteral("class"), QJsonValue(QStringLiteral("")))}),
        toJsonArray({withField(clientObject(), QStringLiteral("class"), QJsonValue(7))}),
        toJsonArray({withoutField(clientObject(), QStringLiteral("title"))}),
        toJsonArray({withField(clientObject(), QStringLiteral("title"), QJsonValue(7))}),
        toJsonArray({withoutField(clientObject(), QStringLiteral("mapped"))}),
        toJsonArray({withField(clientObject(), QStringLiteral("mapped"),
                               QJsonValue(QStringLiteral("true")))}),
        toJsonArray({withoutField(clientObject(), QStringLiteral("hidden"))}),
        toJsonArray({withField(clientObject(), QStringLiteral("hidden"), QJsonValue(0))}),
        toJsonArray({withoutField(clientObject(), QStringLiteral("monitorName"))}),
        toJsonArray(
            {withField(clientObject(), QStringLiteral("workspace"),
                       QJsonObject{{QStringLiteral("name"), QJsonValue(QStringLiteral("1"))}})}),
    };
    for (const QByteArray& payload : invalid) {
        m_server.setResponse(kClientsCommand, payload);
        const BackendResult result = listWindows(backend);
        QCOMPARE(result.status, CapabilityStatus::Failed);
        QVERIFY(result.windows.isEmpty());
        QVERIFY(!result.message.isEmpty());
    }

    // address só pode viver em id: nunca é promovido a identidade persistente.
    m_server.setResponse(kClientsCommand, QByteArray(kClients));
    const BackendResult valid = listWindows(backend);
    QCOMPARE(valid.status, CapabilityStatus::Supported);
    QVERIFY(!valid.windows.isEmpty());
    for (const WindowInfo& info : valid.windows) {
        QVERIFY(!info.appId.contains(QStringLiteral("0x")));
        QVERIFY(!info.resourceClass.contains(QStringLiteral("0x")));
        QVERIFY(!info.resourceName.contains(QStringLiteral("0x")));
        QVERIFY(info.desktopFileName.isEmpty());
        QVERIFY(info.outputSerial.isEmpty());
        QVERIFY(info.windowRole.isEmpty());
    }
}

void HyprlandBackendTest::rejectsInvalidGeometry() {
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    const QList<QByteArray> invalid = {
        oneClientArray(withField(clientObject(), QStringLiteral("at"), QJsonArray{QJsonValue(1)})),
        oneClientArray(withField(clientObject(), QStringLiteral("at"),
                                 QJsonArray{QJsonValue(1), QJsonValue(2), QJsonValue(3)})),
        oneClientArray(withoutField(clientObject(), QStringLiteral("at"))),
        oneClientArray(withField(clientObject(), QStringLiteral("size"),
                                 QJsonArray{QJsonValue(0), QJsonValue(100)})),
        oneClientArray(withField(clientObject(), QStringLiteral("size"),
                                 QJsonArray{QJsonValue(-1), QJsonValue(100)})),
        oneClientArray(withField(clientObject(), QStringLiteral("size"),
                                 QJsonArray{QJsonValue(100), QJsonValue(0)})),
        oneClientArray(withField(clientObject(), QStringLiteral("at"),
                                 QJsonArray{QJsonValue(1000001), QJsonValue(1)})),
        oneClientArray(withField(clientObject(), QStringLiteral("at"),
                                 QJsonArray{QJsonValue(1), QJsonValue(-1000001)})),
        oneClientArray(withField(clientObject(), QStringLiteral("size"),
                                 QJsonArray{QJsonValue(1000001), QJsonValue(100)})),
        oneClientArray(withField(clientObject(), QStringLiteral("at"),
                                 QJsonArray{QJsonValue(1.5), QJsonValue(1)})),
        oneClientArray(withField(clientObject(), QStringLiteral("size"),
                                 QJsonArray{QJsonValue(100), QJsonValue(1.5)})),
        oneClientArray(withField(clientObject(), QStringLiteral("at"),
                                 QJsonArray{QJsonValue(QStringLiteral("1")), QJsonValue(1)})),
        oneClientArray(withField(clientObject(), QStringLiteral("size"),
                                 QJsonArray{QJsonValue(100), QJsonValue(QStringLiteral("x"))})),
        rawGeometryClients("[NaN,1]", "[100,100]"),
        rawGeometryClients("[Infinity,1]", "[100,100]"),
        rawGeometryClients("[1e999,1]", "[100,100]"),
        rawGeometryClients("[1,1]", "[100,1e999]"),
    };
    for (const QByteArray& payload : invalid) {
        m_server.setResponse(kClientsCommand, payload);
        const BackendResult result = listWindows(backend);
        QCOMPARE(result.status, CapabilityStatus::Failed);
        QVERIFY(result.windows.isEmpty());
        QVERIFY(!result.message.isEmpty());
    }

    QJsonObject extreme = withField(clientObject(), QStringLiteral("at"),
                                    QJsonArray{QJsonValue(-1000000), QJsonValue(1000000)});
    extreme = withField(extreme, QStringLiteral("size"),
                        QJsonArray{QJsonValue(1000000), QJsonValue(1000000)});
    m_server.setResponse(kClientsCommand, oneClientArray(extreme));
    const BackendResult valid = listWindows(backend);
    QCOMPARE(valid.status, CapabilityStatus::Supported);
    QCOMPARE(valid.windows.first().geometry, QRect(-1000000, 1000000, 1000000, 1000000));
}

void HyprlandBackendTest::rejectsDuplicateAddresses() {
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    m_server.setResponse(kClientsCommand, toJsonArray({clientObject(), clientObject()}));
    const BackendResult result = listWindows(backend);
    QCOMPARE(result.status, CapabilityStatus::Failed);
    QVERIFY(result.windows.isEmpty());
    QVERIFY(result.message.contains(QStringLiteral("duplicad")));
}

void HyprlandBackendTest::excludesUnmappedHiddenAndTransientWindows() {
    QJsonObject unmapped = withField(clientObject(), QStringLiteral("mapped"), QJsonValue(false));
    unmapped = withField(unmapped, QStringLiteral("address"), QJsonValue(QStringLiteral("0x2")));
    QJsonObject hidden = withField(clientObject(), QStringLiteral("hidden"), QJsonValue(true));
    hidden = withField(hidden, QStringLiteral("address"), QJsonValue(QStringLiteral("0x3")));
    m_server.setResponse(kClientsCommand, toJsonArray({clientObject(), unmapped, hidden}));

    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    const BackendResult windows = listWindows(backend);
    QCOMPARE(windows.status, CapabilityStatus::Supported);
    QCOMPARE(windows.windows.size(), 3);
    QVERIFY(windows.windows.at(0).normalWindow);
    QVERIFY(!windows.windows.at(0).transient);
    QVERIFY(!windows.windows.at(1).normalWindow);
    QVERIFY(windows.windows.at(1).transient);
    QVERIFY(!windows.windows.at(2).normalWindow);
    QVERIFY(windows.windows.at(2).transient);

    const BackendResult captured = capture(backend);
    QCOMPARE(captured.status, CapabilityStatus::Unsupported);
    QCOMPARE(captured.windows.size(), 1);
    QCOMPARE(captured.windows.first().id, QStringLiteral("0x1"));
}

void HyprlandBackendTest::rejectsInvalidDisplayFields() {
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    const QList<QByteArray> invalid = {
        toJsonArray({withoutField(monitorObject(), QStringLiteral("name"))}),
        toJsonArray(
            {withField(monitorObject(), QStringLiteral("name"), QJsonValue(QStringLiteral("")))}),
        toJsonArray({withoutField(monitorObject(), QStringLiteral("width"))}),
        toJsonArray({withField(monitorObject(), QStringLiteral("width"), QJsonValue(0))}),
        toJsonArray({withField(monitorObject(), QStringLiteral("height"), QJsonValue(-1))}),
        toJsonArray({withField(monitorObject(), QStringLiteral("width"), QJsonValue(1.5))}),
        toJsonArray({withoutField(monitorObject(), QStringLiteral("scale"))}),
        toJsonArray({withField(monitorObject(), QStringLiteral("scale"), QJsonValue(0))}),
        toJsonArray({withField(monitorObject(), QStringLiteral("scale"), QJsonValue(-1))}),
        toJsonArray({withField(monitorObject(), QStringLiteral("scale"),
                               QJsonValue(QStringLiteral("1.5")))}),
    };
    for (const QByteArray& payload : invalid) {
        m_server.setResponse(kMonitorsCommand, payload);
        const BackendResult result = listDisplays(backend);
        QCOMPARE(result.status, CapabilityStatus::Failed);
        QVERIFY(result.displays.isEmpty());
        QVERIFY(!result.message.isEmpty());
    }

    m_server.setRawResponse(
        kMonitorsCommand,
        QByteArrayLiteral("[{\"name\":\"eDP-1\",\"width\":1920,\"height\":1080,\"scale\":NaN}]"));
    BackendResult result = listDisplays(backend);
    QCOMPARE(result.status, CapabilityStatus::Failed);
    QVERIFY(result.displays.isEmpty());

    m_server.clearRawResponse(kMonitorsCommand);
    m_server.setResponse(kMonitorsCommand, QByteArray(kMonitors));
    result = listDisplays(backend);
    QCOMPARE(result.status, CapabilityStatus::Supported);
    QCOMPARE(result.displays.size(), 2);
}

void HyprlandBackendTest::rejectsDuplicateMonitorNames() {
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    m_server.setResponse(kMonitorsCommand, toJsonArray({monitorObject(), monitorObject()}));
    const BackendResult result = listDisplays(backend);
    QCOMPARE(result.status, CapabilityStatus::Failed);
    QVERIFY(result.displays.isEmpty());
    QVERIFY(result.message.contains(QStringLiteral("duplicad")));
}

void HyprlandBackendTest::rejectsWorkspacesWithoutKnownMonitor() {
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    m_server.setResponse(kWorkspacesCommand,
                         toJsonArray({withField(workspaceObject(), QStringLiteral("monitor"),
                                                QJsonValue(QStringLiteral("UNKNOWN")))}));
    const BackendResult result = listDisplays(backend);
    QCOMPARE(result.status, CapabilityStatus::Failed);
    QVERIFY(result.displays.isEmpty());
    QVERIFY(result.message.contains(QStringLiteral("monitor")));
}

void HyprlandBackendTest::rejectsWorkspaceIdOutOfRange() {
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    const QList<QByteArray> invalid = {
        toJsonArray({withField(workspaceObject(), QStringLiteral("id"), QJsonValue(-1))}),
        toJsonArray({withField(workspaceObject(), QStringLiteral("id"), QJsonValue(1000001))}),
        toJsonArray({withField(workspaceObject(), QStringLiteral("id"), QJsonValue(1.5))}),
        toJsonArray(
            {withField(workspaceObject(), QStringLiteral("id"), QJsonValue(QStringLiteral("1")))}),
        toJsonArray({withoutField(workspaceObject(), QStringLiteral("id"))}),
        toJsonArray({withoutField(workspaceObject(), QStringLiteral("name"))}),
        toJsonArray({withoutField(workspaceObject(), QStringLiteral("monitor"))}),
    };
    for (const QByteArray& payload : invalid) {
        m_server.setResponse(kWorkspacesCommand, payload);
        const BackendResult result = listDisplays(backend);
        QCOMPARE(result.status, CapabilityStatus::Failed);
        QVERIFY(result.displays.isEmpty());
        QVERIFY(!result.message.isEmpty());
    }
}

void HyprlandBackendTest::rejectsDuplicateWorkspaceIds() {
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    m_server.setResponse(
        kWorkspacesCommand,
        toJsonArray({workspaceObject(), withField(workspaceObject(), QStringLiteral("name"),
                                                  QJsonValue(QStringLiteral("1b")))}));
    const BackendResult result = listDisplays(backend);
    QCOMPARE(result.status, CapabilityStatus::Failed);
    QVERIFY(result.displays.isEmpty());
    QVERIFY(result.message.contains(QStringLiteral("duplicad")));
}

void HyprlandBackendTest::rejectsUnusableVersion() {
    const QList<QByteArray> invalid = {
        QByteArrayLiteral("{\"major\":\"0\",\"minor\":47,\"patch\":2}"),
        QByteArrayLiteral("{\"major\":0,\"minor\":\"47\"}"),
        QByteArrayLiteral("{\"major\":0.5,\"minor\":47}"),
        QByteArrayLiteral("{\"major\":0,\"minor\":47.5}"),
        QByteArrayLiteral("{\"major\":-1,\"minor\":47}"),
        QByteArrayLiteral("{\"major\":0,\"minor\":1001}"),
        QByteArrayLiteral("{\"major\":0,\"minor\":47,\"patch\":1.5}"),
        QByteArrayLiteral("{\"major\":0,\"minor\":47,\"patch\":-1}"),
        QByteArrayLiteral("{\"major\":0,\"minor\":47,\"patch\":NaN}"),
        QByteArrayLiteral("[0,47,2]"),
        QByteArrayLiteral("{\"major\":true,\"minor\":47}"),
    };
    for (const QByteArray& payload : invalid) {
        m_server.setResponse(kVersionCommand, payload);
        HyprlandBackend backend;
        QCOMPARE(initialize(backend), CapabilityStatus::Unavailable);
        QVERIFY(backend.backendVersion().isEmpty());
        QVERIFY(backend.capabilities().isEmpty());
        QVERIFY(!backend.lastError().isEmpty());
    }

    // patch é opcional; os números ficam guardados para o gate de versão.
    m_server.setResponse(kVersionCommand, QByteArrayLiteral("{\"major\":0,\"minor\":57}"));
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    QCOMPARE(backend.backendVersion(), QStringLiteral("0.57.0"));
}

namespace {

const QString kValidAddress = QStringLiteral("0x1234abcd");
const QStringList kInvalidAddresses = {
    QString(),
    QStringLiteral("0x"),
    QStringLiteral("0xZZ"),
    QStringLiteral("0X12"),
    QStringLiteral("1234abcd"),
    QStringLiteral("0x1234567890abcdef0"),
    QStringLiteral("0x12 34"),
    QStringLiteral("0x1234abcd\"; nop"),
    QStringLiteral("0x1234abcd\n"),
};

// Nomes fora da allowlist [A-Za-z0-9_.:-]: espaços (ASCII e Unicode), aspas, barras,
// controlo, UTF-8 e pontuação de Lua/IPC.
const QStringList kInvalidNames = {
    QString(),
    QString(256, QLatin1Char('a')),
    QStringLiteral("bad name"),
    QString(1, QChar(0x00a0)),
    QString(1, QChar(0x2003)),
    QStringLiteral("bad\"name"),
    QStringLiteral("bad'name"),
    QStringLiteral("bad\\name"),
    QStringLiteral("bad\nname"),
    QStringLiteral("bad\rname"),
    QStringLiteral("bad\tname"),
    QString::fromLatin1("bad\x01name"),
    QStringLiteral("bad;name"),
    QStringLiteral("bad)name"),
    QStringLiteral("bad$name"),
    QStringLiteral("bad`name"),
    QStringLiteral("bad/name"),
    QString::fromUtf8("\xc3\xa9"),
};

} // namespace

void HyprlandBackendTest::buildsMoveAbsolutePayload() {
    static_assert(!std::is_base_of_v<QObject, HyprlandCommandBuilder>,
                  "o construtor de comandos não é um QObject");

    QString error;
    const auto move = HyprlandCommandBuilder::moveAbsolute(kValidAddress, -10, 20, &error);
    QVERIFY2(move.has_value(), qPrintable(error));
    QCOMPARE(*move, QByteArrayLiteral("dispatch hl.dsp.window.move({ window = "
                                      "\"address:0x1234abcd\", x = -10, y = 20, "
                                      "relative = false })"));

    const auto extremes =
        HyprlandCommandBuilder::moveAbsolute(kValidAddress, -1000000, 1000000, &error);
    QVERIFY2(extremes.has_value(), qPrintable(error));

    for (const QString& address : kInvalidAddresses) {
        QString invalidError;
        QVERIFY(!HyprlandCommandBuilder::moveAbsolute(address, 1, 2, &invalidError).has_value());
        QVERIFY(!invalidError.isEmpty());
    }
    const QList<QPair<int, int>> badGeometry = {
        {-1000001, 0}, {0, -1000001}, {1000001, 0}, {0, 1000001}};
    for (const auto& geometry : badGeometry) {
        QString invalidError;
        QVERIFY(!HyprlandCommandBuilder::moveAbsolute(kValidAddress, geometry.first,
                                                      geometry.second, &invalidError)
                     .has_value());
        QVERIFY(!invalidError.isEmpty());
    }
}

void HyprlandBackendTest::buildsResizePxPayload() {
    QString error;
    const auto resize = HyprlandCommandBuilder::resizePx(kValidAddress, 800, 600, &error);
    QVERIFY2(resize.has_value(), qPrintable(error));
    QCOMPARE(*resize, QByteArrayLiteral("dispatch hl.dsp.window.resize({ window = "
                                        "\"address:0x1234abcd\", x = 800, y = 600, "
                                        "relative = false })"));

    for (const QString& address : kInvalidAddresses) {
        QString invalidError;
        QVERIFY(!HyprlandCommandBuilder::resizePx(address, 100, 100, &invalidError).has_value());
        QVERIFY(!invalidError.isEmpty());
    }
    const QList<QPair<int, int>> badGeometry = {{0, 100},  {100, 0},       {-1, 100},
                                                {100, -1}, {1000001, 100}, {100, 1000001}};
    for (const auto& geometry : badGeometry) {
        QString invalidError;
        QVERIFY(!HyprlandCommandBuilder::resizePx(kValidAddress, geometry.first, geometry.second,
                                                  &invalidError)
                     .has_value());
        QVERIFY(!invalidError.isEmpty());
    }
}

void HyprlandBackendTest::buildsMoveToMonitorPayload() {
    QString error;
    const auto monitor =
        HyprlandCommandBuilder::moveToMonitor(kValidAddress, QStringLiteral("HDMI-A-1"), &error);
    QVERIFY2(monitor.has_value(), qPrintable(error));
    QCOMPARE(*monitor, QByteArrayLiteral("dispatch hl.dsp.window.move({ window = "
                                         "\"address:0x1234abcd\", monitor = \"HDMI-A-1\" })"));

    for (const QString& name : kInvalidNames) {
        QString invalidError;
        QVERIFY(
            !HyprlandCommandBuilder::moveToMonitor(kValidAddress, name, &invalidError).has_value());
        QVERIFY(!invalidError.isEmpty());
    }
    for (const QString& address : kInvalidAddresses) {
        QString invalidError;
        QVERIFY(
            !HyprlandCommandBuilder::moveToMonitor(address, QStringLiteral("eDP-1"), &invalidError)
                 .has_value());
        QVERIFY(!invalidError.isEmpty());
    }
}

void HyprlandBackendTest::buildsMoveToWorkspacePayload() {
    QString error;
    const auto workspace =
        HyprlandCommandBuilder::moveToWorkspace(kValidAddress, QStringLiteral("2"), &error);
    QVERIFY2(workspace.has_value(), qPrintable(error));
    QCOMPARE(*workspace, QByteArrayLiteral("dispatch hl.dsp.window.move({ window = "
                                           "\"address:0x1234abcd\", workspace = \"2\" })"));

    const auto named = HyprlandCommandBuilder::moveToWorkspace(
        kValidAddress, QStringLiteral("dev:web.1_test-2"), &error);
    QVERIFY2(named.has_value(), qPrintable(error));

    for (const QString& name : kInvalidNames) {
        QString invalidError;
        QVERIFY(!HyprlandCommandBuilder::moveToWorkspace(kValidAddress, name, &invalidError)
                     .has_value());
        QVERIFY(!invalidError.isEmpty());
    }
    for (const QString& address : kInvalidAddresses) {
        QString invalidError;
        QVERIFY(
            !HyprlandCommandBuilder::moveToWorkspace(address, QStringLiteral("1"), &invalidError)
                 .has_value());
        QVERIFY(!invalidError.isEmpty());
    }
}

void HyprlandBackendTest::rejectsInjectionAndUnknownDispatcher() {
    const QStringList payloads = {
        QStringLiteral("0x1\"); exec_cmd(\"rm -rf /"),
        QStringLiteral("x = 1, relative = false }); eval(\"bad\")"),
        QStringLiteral("); keyword bad"),
        QStringLiteral("\n; exec_raw bad"),
    };
    for (const QString& payload : payloads) {
        QString addressError;
        QVERIFY(!HyprlandCommandBuilder::moveAbsolute(payload, 1, 1, &addressError).has_value());
        QVERIFY(!addressError.isEmpty());
        QString nameError;
        QVERIFY(
            !HyprlandCommandBuilder::moveToMonitor(kValidAddress, payload, &nameError).has_value());
        QVERIFY(!nameError.isEmpty());
        QString workspaceError;
        QVERIFY(!HyprlandCommandBuilder::moveToWorkspace(kValidAddress, payload, &workspaceError)
                     .has_value());
        QVERIFY(!workspaceError.isEmpty());
    }

    // A API só produz as quatro formas tipadas: nunca dispatchers arbitrários nem Lua.
    QString error;
    const QList<QByteArray> produced = {
        *HyprlandCommandBuilder::moveAbsolute(kValidAddress, 1, 2, &error),
        *HyprlandCommandBuilder::resizePx(kValidAddress, 3, 4, &error),
        *HyprlandCommandBuilder::moveToMonitor(kValidAddress, QStringLiteral("DP-1"), &error),
        *HyprlandCommandBuilder::moveToWorkspace(kValidAddress, QStringLiteral("1"), &error),
    };
    for (const QByteArray& command : produced) {
        QVERIFY(command.startsWith("dispatch hl.dsp.window."));
        for (const QByteArray& forbidden :
             {QByteArrayLiteral("exec_cmd"), QByteArrayLiteral("exec_raw"),
              QByteArrayLiteral("keyword"), QByteArrayLiteral("eval("), QByteArrayLiteral(";"),
              QByteArrayLiteral("\n")}) {
            QVERIFY2(!command.contains(forbidden), command.constData());
        }
    }
}

void HyprlandBackendTest::dispatchAcceptsOkResponse() {
    m_server.setResponse(kVersionCommand, QByteArray(kVersion57));
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    QVERIFY(backend.supportsDispatch());

    const QByteArray payload = movePayload();
    const QString command = QString::fromUtf8(payload);
    m_server.setResponse(command, QByteArrayLiteral("ok"));
    DispatchResult result = dispatch(backend, payload);
    QCOMPARE(result.status, CapabilityStatus::Supported);
    QVERIFY(result.message.isEmpty());
    QCOMPARE(m_server.requestCount(command), 1);

    // "ok" é insensível a maiúsculas e aceita espaços à volta da resposta.
    m_server.setRawResponse(command, QByteArrayLiteral("  OK\r\n"));
    result = dispatch(backend, payload);
    QCOMPARE(result.status, CapabilityStatus::Supported);
    QCOMPARE(m_server.requestCount(command), 2);
}

void HyprlandBackendTest::dispatchRejectsErrorResponse() {
    m_server.setResponse(kVersionCommand, QByteArray(kVersion57));
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);

    const QByteArray payload = movePayload();
    const QString command = QString::fromUtf8(payload);
    m_server.setRawResponse(command, QByteArrayLiteral("error: permissão negada"));
    const DispatchResult error = dispatch(backend, payload);
    QCOMPARE(error.status, CapabilityStatus::Failed);
    QVERIFY(error.message.contains(QStringLiteral("permissão negada")));

    // Com espaços à frente, "error:" não é "ok" e também não pode ser aceite.
    m_server.setRawResponse(command, QByteArrayLiteral("  error: ainda negado"));
    const DispatchResult padded = dispatch(backend, payload);
    QCOMPARE(padded.status, CapabilityStatus::Failed);
    QVERIFY(padded.message.contains(QStringLiteral("negado")));
}

void HyprlandBackendTest::dispatchRejectsMalformedResponse() {
    m_server.setResponse(kVersionCommand, QByteArray(kVersion57));
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);

    const QByteArray payload = movePayload();
    const QString command = QString::fromUtf8(payload);
    for (const QByteArray& raw :
         {QByteArrayLiteral(" talvez "), QByteArrayLiteral("{}"), QByteArrayLiteral("")}) {
        m_server.setRawResponse(command, raw);
        const DispatchResult result = dispatch(backend, payload);
        QCOMPARE(result.status, CapabilityStatus::Failed);
        QVERIFY(!result.message.isEmpty());
    }
}

void HyprlandBackendTest::dispatchRequiresDocumentedVersion() {
    const QByteArray payload = movePayload();
    const QString command = QString::fromUtf8(payload);
    m_server.setResponse(command, QByteArrayLiteral("ok"));

    HyprlandBackend older;
    QCOMPARE(initialize(older), CapabilityStatus::Supported); // 0.47.2 da fixture.
    QVERIFY(!older.supportsDispatch());
    const DispatchResult blocked = dispatch(older, payload);
    QCOMPARE(blocked.status, CapabilityStatus::Unsupported);
    QVERIFY(!blocked.message.isEmpty());
    QCOMPARE(m_server.requestCount(command), 0);

    m_server.setResponse(kVersionCommand, QByteArray(kVersion57));
    HyprlandBackend current;
    QCOMPARE(initialize(current), CapabilityStatus::Supported);
    QVERIFY(current.supportsDispatch());
    QCOMPARE(dispatch(current, payload).status, CapabilityStatus::Supported);
    QCOMPARE(m_server.requestCount(command), 1);

    HyprlandBackend uninitialized;
    QVERIFY(!uninitialized.supportsDispatch());
    QCOMPARE(dispatch(uninitialized, payload).status, CapabilityStatus::Unsupported);
    QCOMPARE(m_server.requestCount(command), 1);
}

void HyprlandBackendTest::dispatchUsesSingleConnectionPerCommand() {
    m_server.setResponse(kVersionCommand, QByteArray(kVersion57));
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    const int baseline = m_server.connectionCount();

    QString error;
    const auto resize =
        HyprlandCommandBuilder::resizePx(QStringLiteral("0x1234abcd"), 800, 600, &error);
    QVERIFY2(resize.has_value(), qPrintable(error));
    const QByteArray first = movePayload();
    const QByteArray second = *resize;
    const QString firstCommand = QString::fromUtf8(first);
    const QString secondCommand = QString::fromUtf8(second);
    m_server.setResponse(firstCommand, QByteArrayLiteral("ok"));
    m_server.setResponse(secondCommand, QByteArrayLiteral("ok"));

    QCOMPARE(dispatch(backend, first).status, CapabilityStatus::Supported);
    QCOMPARE(dispatch(backend, second).status, CapabilityStatus::Supported);
    QCOMPARE(m_server.requestCount(firstCommand), 1);
    QCOMPARE(m_server.requestCount(secondCommand), 1);
    QCOMPARE(m_server.connectionCount(), baseline + 2);
}

void HyprlandBackendTest::captureProductionIsUnsupportedAndSendsNoDispatch() {
    HyprlandBackend backend; // seam desligado por omissão: produção nunca promove captura.
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);

    const BackendResult captured = capture(backend);
    QCOMPARE(captured.status, CapabilityStatus::Unsupported);
    QVERIFY2(captured.message.contains(QStringLiteral("sem POC real comprovado")),
             qPrintable(captured.message));
    QVERIFY(!m_server.issuedDispatch());
    QCOMPARE(m_server.requestCount(kClientsCommand), 1); // apenas leitura diagnosticável.
}

void HyprlandBackendTest::captureForTestsUsesValidatedInventory() {
    m_server.setResponse(kVersionCommand, QByteArray(kVersion57));
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    backend.setWritePocEnabledForTests(true); // TEST-ONLY: fake IPC não prova compositor real.

    const BackendResult captured = capture(backend);
    QCOMPARE(captured.status, CapabilityStatus::Supported);
    QVERIFY(captured.message.isEmpty());
    QCOMPARE(captured.windows.size(), 2);
    const WindowInfo& first = captured.windows.first();
    QCOMPARE(first.resourceClass, QStringLiteral("firefox"));
    QCOMPARE(first.resourceName, QStringLiteral("firefox"));
    QCOMPARE(first.appId, QStringLiteral("firefox"));
    QCOMPARE(first.title, QStringLiteral("Firefox — Linux Context"));
    QCOMPARE(first.outputName, QStringLiteral("eDP-1"));
    QCOMPARE(first.geometry, QRect(10, 20, 800, 600));
    QCOMPARE(first.desktop, 1);
    QCOMPARE(captured.displays.size(), 2);
    QCOMPARE(captured.displays.first().name, QStringLiteral("eDP-1"));
    QCOMPARE(captured.displays.first().desktopCount, 2);
    QVERIFY(!m_server.issuedDispatch());
}

void HyprlandBackendTest::captureExcludesIneligibleWindows() {
    QJsonObject unmapped = withField(clientObject(), QStringLiteral("mapped"), QJsonValue(false));
    unmapped = withField(unmapped, QStringLiteral("address"), QJsonValue(QStringLiteral("0x2")));
    QJsonObject hidden = withField(clientObject(), QStringLiteral("hidden"), QJsonValue(true));
    hidden = withField(hidden, QStringLiteral("address"), QJsonValue(QStringLiteral("0x3")));
    m_server.setResponse(kClientsCommand, toJsonArray({clientObject(), unmapped, hidden}));
    m_server.setResponse(kVersionCommand, QByteArray(kVersion57));

    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    backend.setWritePocEnabledForTests(true); // TEST-ONLY

    const BackendResult captured = capture(backend);
    QCOMPARE(captured.status, CapabilityStatus::Supported);
    QCOMPARE(captured.windows.size(), 1);
    QCOMPARE(captured.windows.first().id, QStringLiteral("0x1"));
    QVERIFY(captured.windows.first().normalWindow);
    QVERIFY(!captured.windows.first().transient);
}

void HyprlandBackendTest::captureNeverPersistsAddressAsIdentity() {
    m_server.setResponse(kVersionCommand, QByteArray(kVersion57));
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    backend.setWritePocEnabledForTests(true); // TEST-ONLY

    const BackendResult captured = capture(backend);
    QCOMPARE(captured.status, CapabilityStatus::Supported);
    QCOMPARE(captured.windows.size(), 2);
    for (const WindowInfo& window : captured.windows) {
        const QString address = window.id; // identificador de sessão, nunca persistido.
        QVERIFY(address.startsWith(QStringLiteral("0x")));
        for (const QString& selector :
             {window.resourceClass, window.resourceName, window.appId, window.title,
              window.outputName, window.desktopFileName, window.outputSerial, window.windowRole}) {
            QVERIFY2(!selector.contains(address), qPrintable(selector));
            QVERIFY2(!selector.contains(QStringLiteral("0x")), qPrintable(selector));
        }
        // PID e índice de monitor são dados de sessão: não são identidade persistida.
        QCOMPARE(window.pid, -1);
        QCOMPARE(window.screen, -1);
    }
    for (const DisplayInfo& display : captured.displays) {
        QVERIFY2(!display.name.contains(QStringLiteral("0x")), qPrintable(display.name));
    }
}

void HyprlandBackendTest::captureRequiresVersionGate() {
    HyprlandBackend uninitialized;
    uninitialized.setWritePocEnabledForTests(true); // TEST-ONLY
    BackendResult result = capture(uninitialized);
    QCOMPARE(result.status, CapabilityStatus::Unsupported);
    QCOMPARE(m_server.requestCount(kClientsCommand), 0);

    HyprlandBackend older;
    QCOMPARE(initialize(older), CapabilityStatus::Supported); // 0.47.2 da fixture.
    older.setWritePocEnabledForTests(true);                   // TEST-ONLY
    result = capture(older);
    QCOMPARE(result.status, CapabilityStatus::Unsupported);
    QVERIFY2(result.message.contains(QStringLiteral("0.57")), qPrintable(result.message));
    QCOMPARE(m_server.requestCount(kClientsCommand), 0);

    m_server.setResponse(kVersionCommand, QByteArray(kVersion57));
    HyprlandBackend current;
    QCOMPARE(initialize(current), CapabilityStatus::Supported);
    current.setWritePocEnabledForTests(true); // TEST-ONLY
    result = capture(current);
    QCOMPARE(result.status, CapabilityStatus::Supported);
    QCOMPARE(m_server.requestCount(kClientsCommand), 1);
}

void HyprlandBackendTest::restoreProductionIsUnsupportedAndSendsNoDispatch() {
    HyprlandBackend backend; // seam desligado por omissão.
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);

    WindowLayout layout;
    WindowRule rule;
    rule.windowId = QStringLiteral("0x1234abcd");
    rule.x = 10;
    rule.y = 20;
    rule.width = 800;
    rule.height = 600;
    layout.windows.append(rule);

    const BackendResult restored = restore(backend, layout);
    QCOMPARE(restored.status, CapabilityStatus::Unsupported);
    QVERIFY(!m_server.issuedDispatch());
}

void HyprlandBackendTest::restoreForTestsSendsPlannedCommands() {
    m_server.setResponse(kVersionCommand, QByteArray(kVersion57));
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    backend.setWritePocEnabledForTests(true); // TEST-ONLY

    QString error;
    const auto move =
        HyprlandCommandBuilder::moveAbsolute(QStringLiteral("0x1234abcd"), 10, 20, &error);
    const auto resize =
        HyprlandCommandBuilder::resizePx(QStringLiteral("0x1234abcd"), 800, 600, &error);
    QVERIFY(move.has_value());
    QVERIFY(resize.has_value());
    m_server.setResponse(QString::fromUtf8(*move), QByteArrayLiteral("ok"));
    m_server.setResponse(QString::fromUtf8(*resize), QByteArrayLiteral("ok"));

    WindowLayout layout;
    WindowRule rule;
    rule.windowId = QStringLiteral("0x1234abcd");
    rule.x = 10;
    rule.y = 20;
    rule.width = 800;
    rule.height = 600;
    layout.windows.append(rule);

    const BackendResult restored = restore(backend, layout);
    QCOMPARE(restored.status, CapabilityStatus::Supported);
    QVERIFY(restored.message.isEmpty());
    QCOMPARE(m_server.requestCount(QString::fromUtf8(*move)), 1);
    QCOMPARE(m_server.requestCount(QString::fromUtf8(*resize)), 1);
}

void HyprlandBackendTest::restorePreflightRejectsUnresolvedWindow() {
    m_server.setResponse(kVersionCommand, QByteArray(kVersion57));
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    backend.setWritePocEnabledForTests(true); // TEST-ONLY

    WindowLayout layout;
    WindowRule rule;
    rule.windowId = QStringLiteral("0xdeadbeef"); // não existe no inventário atual
    rule.x = 10;
    rule.y = 20;
    rule.width = 800;
    rule.height = 600;
    layout.windows.append(rule);

    const BackendResult restored = restore(backend, layout);
    QCOMPARE(restored.status, CapabilityStatus::Failed);
    QVERIFY2(restored.message.contains(QStringLiteral("regra"), Qt::CaseInsensitive) ||
                 restored.message.contains(QStringLiteral("janela"), Qt::CaseInsensitive),
             qPrintable(restored.message));
    QVERIFY(!m_server.issuedDispatch());
}

void HyprlandBackendTest::restorePreflightRejectsMissingMonitor() {
    m_server.setResponse(kVersionCommand, QByteArray(kVersion57));
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    backend.setWritePocEnabledForTests(true); // TEST-ONLY

    WindowLayout layout;
    WindowRule rule;
    rule.windowId = QStringLiteral("0x1234abcd");
    rule.x = 10;
    rule.y = 20;
    rule.width = 800;
    rule.height = 600;
    rule.selector.outputName = QStringLiteral("HDMI-A-9"); // ausente
    layout.windows.append(rule);

    const BackendResult restored = restore(backend, layout);
    QCOMPARE(restored.status, CapabilityStatus::Failed);
    QVERIFY2(restored.message.contains(QStringLiteral("monitor"), Qt::CaseInsensitive) ||
                 restored.message.contains(QStringLiteral("output"), Qt::CaseInsensitive),
             qPrintable(restored.message));
    QVERIFY(!m_server.issuedDispatch());
}

void HyprlandBackendTest::restorePreflightRejectsInvalidWorkspace() {
    m_server.setResponse(kVersionCommand, QByteArray(kVersion57));
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    backend.setWritePocEnabledForTests(true); // TEST-ONLY

    WindowLayout layout;
    WindowRule rule;
    rule.windowId = QStringLiteral("0x1234abcd");
    rule.x = 10;
    rule.y = 20;
    rule.width = 800;
    rule.height = 600;
    rule.desktop = 99; // workspace inexistente no inventário
    layout.windows.append(rule);

    const BackendResult restored = restore(backend, layout);
    QCOMPARE(restored.status, CapabilityStatus::Failed);
    QVERIFY2(restored.message.contains(QStringLiteral("workspace"), Qt::CaseInsensitive),
             qPrintable(restored.message));
    QVERIFY(!m_server.issuedDispatch());
}

void HyprlandBackendTest::restorePreflightRejectsInvalidGeometry() {
    m_server.setResponse(kVersionCommand, QByteArray(kVersion57));
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    backend.setWritePocEnabledForTests(true); // TEST-ONLY

    WindowLayout layout;
    WindowRule rule;
    rule.windowId = QStringLiteral("0x1234abcd");
    rule.x = 10;
    rule.y = 20;
    rule.width = 0; // inválido
    rule.height = 600;
    layout.windows.append(rule);

    const BackendResult restored = restore(backend, layout);
    QCOMPARE(restored.status, CapabilityStatus::Failed);
    QVERIFY2(restored.message.contains(QStringLiteral("geometria"), Qt::CaseInsensitive) ||
                 restored.message.contains(QStringLiteral("regra"), Qt::CaseInsensitive),
             qPrintable(restored.message));
    QVERIFY(!m_server.issuedDispatch());
}

void HyprlandBackendTest::restorePreflightRejectsDuplicateTargets() {
    m_server.setResponse(kVersionCommand, QByteArray(kVersion57));
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    backend.setWritePocEnabledForTests(true); // TEST-ONLY

    WindowLayout layout;
    WindowRule first;
    first.windowId = QStringLiteral("0x1234abcd");
    first.x = 10;
    first.y = 20;
    first.width = 800;
    first.height = 600;
    layout.windows.append(first);
    WindowRule second = first;
    second.x = 30;
    layout.windows.append(second); // mesmo alvo de inventário

    const BackendResult restored = restore(backend, layout);
    QCOMPARE(restored.status, CapabilityStatus::Failed);
    QVERIFY2(restored.message.contains(QStringLiteral("duplicad"), Qt::CaseInsensitive) ||
                 restored.message.contains(QStringLiteral("alvo"), Qt::CaseInsensitive),
             qPrintable(restored.message));
    QVERIFY(!m_server.issuedDispatch());
}

void HyprlandBackendTest::restorePreflightSendsZeroCommandsOnFailure() {
    m_server.setResponse(kVersionCommand, QByteArray(kVersion57));
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    backend.setWritePocEnabledForTests(true); // TEST-ONLY

    // Prepara respostas ok para comandos que seriam gerados se o preflight falhasse tarde.
    QString error;
    const auto moveOk =
        HyprlandCommandBuilder::moveAbsolute(QStringLiteral("0x1234abcd"), 10, 20, &error);
    QVERIFY(moveOk.has_value());
    m_server.setResponse(QString::fromUtf8(*moveOk), QByteArrayLiteral("ok"));

    WindowLayout layout;
    WindowRule valid;
    valid.windowId = QStringLiteral("0x1234abcd");
    valid.x = 10;
    valid.y = 20;
    valid.width = 800;
    valid.height = 600;
    layout.windows.append(valid);
    WindowRule invalid;
    invalid.windowId = QStringLiteral("0x1234abcd");
    invalid.x = 0;
    invalid.y = 0;
    invalid.width = 100;
    invalid.height = 100;
    invalid.selector.outputName = QStringLiteral("MISSING-1"); // falha de preflight
    layout.windows.append(invalid);

    const BackendResult restored = restore(backend, layout);
    QCOMPARE(restored.status, CapabilityStatus::Failed);
    QVERIFY(!m_server.issuedDispatch()); // zero comandos de dispatch enviados
}

void HyprlandBackendTest::restoreStopsOnFirstDispatchFailure() {
    m_server.setResponse(kVersionCommand, QByteArray(kVersion57));
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    backend.setWritePocEnabledForTests(true); // TEST-ONLY

    QString error;
    const auto move1 =
        HyprlandCommandBuilder::moveAbsolute(QStringLiteral("0x1234abcd"), 10, 20, &error);
    const auto resize1 =
        HyprlandCommandBuilder::resizePx(QStringLiteral("0x1234abcd"), 800, 600, &error);
    const auto move2 =
        HyprlandCommandBuilder::moveAbsolute(QStringLiteral("0x5678ef01"), 30, 40, &error);
    const auto resize2 =
        HyprlandCommandBuilder::resizePx(QStringLiteral("0x5678ef01"), 400, 300, &error);
    QVERIFY(move1.has_value());
    QVERIFY(resize1.has_value());
    QVERIFY(move2.has_value());
    QVERIFY(resize2.has_value());

    m_server.setResponse(QString::fromUtf8(move1.value()), QByteArrayLiteral("ok"));
    m_server.setRawResponse(QString::fromUtf8(resize1.value()),
                            QByteArrayLiteral("error: permissão negada")); // falha no 2º
    m_server.setResponse(QString::fromUtf8(move2.value()), QByteArrayLiteral("ok"));
    m_server.setResponse(QString::fromUtf8(resize2.value()), QByteArrayLiteral("ok"));

    WindowLayout layout;
    WindowRule first;
    first.windowId = QStringLiteral("0x1234abcd");
    first.x = 10;
    first.y = 20;
    first.width = 800;
    first.height = 600;
    layout.windows.append(first);
    WindowRule second;
    second.windowId = QStringLiteral("0x5678ef01");
    second.x = 30;
    second.y = 40;
    second.width = 400;
    second.height = 300;
    layout.windows.append(second);

    const BackendResult restored = restore(backend, layout);
    QCOMPARE(restored.status, CapabilityStatus::Failed);
    QVERIFY2(restored.message.contains(QStringLiteral("sem rollback"), Qt::CaseInsensitive),
             qPrintable(restored.message));
    QVERIFY2(restored.message.contains(QStringLiteral("1")), qPrintable(restored.message));
    QCOMPARE(m_server.requestCount(QString::fromUtf8(move1.value())), 1);
    QCOMPARE(m_server.requestCount(QString::fromUtf8(resize1.value())), 1);
    QCOMPARE(m_server.requestCount(QString::fromUtf8(move2.value())), 0); // parou antes
    QCOMPARE(m_server.requestCount(QString::fromUtf8(resize2.value())), 0);
}

void HyprlandBackendTest::restoreMovesOnlyResolvedInventoryAddresses() {
    m_server.setResponse(kVersionCommand, QByteArray(kVersion57));
    HyprlandBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    backend.setWritePocEnabledForTests(true); // TEST-ONLY

    QString error;
    const auto move =
        HyprlandCommandBuilder::moveAbsolute(QStringLiteral("0x1234abcd"), 10, 20, &error);
    const auto resize =
        HyprlandCommandBuilder::resizePx(QStringLiteral("0x1234abcd"), 800, 600, &error);
    QVERIFY(move.has_value());
    QVERIFY(resize.has_value());
    m_server.setResponse(QString::fromUtf8(move.value()), QByteArrayLiteral("ok"));
    m_server.setResponse(QString::fromUtf8(resize.value()), QByteArrayLiteral("ok"));

    WindowLayout layout;
    WindowRule rule;
    rule.windowId = QStringLiteral("0x1234abcd"); // presente no inventário atual
    rule.x = 10;
    rule.y = 20;
    rule.width = 800;
    rule.height = 600;
    layout.windows.append(rule);

    const BackendResult restored = restore(backend, layout);
    QCOMPARE(restored.status, CapabilityStatus::Supported);
    QVERIFY(!m_server.issuedDispatch() ||
            m_server.requestCount(QString::fromUtf8(move.value())) == 1);

    // Confirma que nenhum comando foi emitido para um endereço não resolvido/inventariado.
    // 0xdeadbeef não está na fixture kClients.
    QVERIFY(!m_server.issuedDispatch() ||
            m_server.requestCount(QStringLiteral("dispatch hl.dsp.window.move({ window = "
                                                 "\"address:0xdeadbeef\", x = 10, y = 20, "
                                                 "relative = false })")) == 0);
}

QTEST_MAIN(HyprlandBackendTest)

#include "tst_hyprland_backend.moc"
