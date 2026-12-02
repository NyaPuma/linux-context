#include "infrastructure/hyprland/hyprland_backend.h"

#include <QByteArray>
#include <QDir>
#include <QElapsedTimer>
#include <QHash>
#include <QLocalServer>
#include <QLocalSocket>
#include <QRect>
#include <QSet>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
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
    }
    [[nodiscard]] int requestCount(const QString& command) const {
        return m_counts.value(command, 0);
    }
    [[nodiscard]] int clientCloseCount() const {
        return m_clientCloseCount;
    }
    [[nodiscard]] qint64 lastResponseMs() const {
        return m_lastResponseMs;
    }
    [[nodiscard]] qint64 lastClientCloseMs() const {
        return m_lastClientCloseMs;
    }

    void respond(FakeConnection* connection, const QString& command) {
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
const QByteArray kClients = R"([
  {"address":"0x1234abcd","mapped":true,"hidden":false,"at":[10,20],"size":[800,600],
   "workspace":{"id":1,"name":"1"},"floating":false,"monitor":0,"monitorName":"eDP-1",
   "class":"firefox","title":"Firefox — Linux Context","pid":4242,"xwayland":false},
  {"address":"0x5678ef01","mapped":true,"hidden":false,"at":[900,30],"size":[400,300],
   "workspace":{"id":2,"name":"2"},"floating":true,"monitor":1,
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

  private:
    QString socketPath() const;
    CapabilityStatus initialize(HyprlandBackend& backend);
    BackendResult listWindows(HyprlandBackend& backend);
    BackendResult listDisplays(HyprlandBackend& backend);
    BackendResult capture(HyprlandBackend& backend);
    BackendResult restore(HyprlandBackend& backend);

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

BackendResult HyprlandBackendTest::restore(HyprlandBackend& backend) {
    BackendResult result;
    bool done = false;
    backend.restoreLayout({}, [&result, &done](BackendResult value) {
        result = std::move(value);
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
    QVERIFY(second.outputName.isEmpty());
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

QTEST_MAIN(HyprlandBackendTest)

#include "tst_hyprland_backend.moc"
