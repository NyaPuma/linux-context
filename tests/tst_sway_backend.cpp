#include "infrastructure/sway/sway_backend.h"

#include <QByteArray>
#include <QHash>
#include <QLocalServer>
#include <QLocalSocket>
#include <QRect>
#include <QSet>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <cmath>
#include <limits>
#include <utility>

namespace {

constexpr quint32 kRunCommand = 0;
constexpr quint32 kGetWorkspaces = 1;
constexpr quint32 kGetOutputs = 3;
constexpr quint32 kGetTree = 4;
constexpr quint32 kGetVersion = 7;

void waitFor(bool& done) {
    QTRY_VERIFY(done);
}

QByteArray frame(quint32 type, const QByteArray& payload) {
    QByteArray data("i3-ipc", 6);
    const auto appendU32 = [&data](quint32 value) {
        for (int shift = 0; shift < 32; shift += 8) {
            data.append(static_cast<char>((value >> shift) & 0xffU));
        }
    };
    appendU32(static_cast<quint32>(payload.size()));
    appendU32(type);
    data.append(payload);
    return data;
}

class FakeI3Server;

class FakeConnection final : public QObject {
  public:
    FakeConnection(QLocalSocket* socket, FakeI3Server* server, QObject* parent = nullptr);

    void send(const QByteArray& data) {
        m_socket->write(data);
        m_socket->flush();
    }

  private:
    void onReadyRead();

    QLocalSocket* m_socket = nullptr;
    FakeI3Server* m_server = nullptr;
    QByteArray m_buffer;
};

// Servidor IPC i3 falso: apenas framing e JSON; não é evidência de um compositor real.
class FakeI3Server final : public QObject {
  public:
    bool listen(const QString& path) {
        connect(&m_server, &QLocalServer::newConnection, this, &FakeI3Server::onNewConnection);
        return m_server.listen(path);
    }

    void setResponse(quint32 type, const QByteArray& json) {
        m_responses.insert(type, json);
        m_responseSequences.remove(type);
    }
    void setResponseSequence(quint32 type, const QList<QByteArray>& jsonSequence) {
        m_responseSequences.insert(type, jsonSequence);
    }
    void setRawResponse(quint32 type, const QByteArray& raw) {
        m_rawResponses.insert(type, raw);
    }
    void setSilent(quint32 type) {
        m_silent.insert(type);
    }
    void clearSilent() {
        m_silent.clear();
    }
    void reset(const QString& path) {
        m_server.close();
        QLocalServer::removeServer(path);
        m_responses.clear();
        m_rawResponses.clear();
        m_responseSequences.clear();
        m_silent.clear();
        m_counts.clear();
        m_payloads.clear();
        m_payloadHistory.clear();
    }
    [[nodiscard]] int requestCount(quint32 type) const {
        return m_counts.value(type, 0);
    }

    void respond(FakeConnection* connection, quint32 type, const QByteArray& requestPayload) {
        m_counts.insert(type, requestCount(type) + 1);
        m_payloads.insert(type, requestPayload);
        m_payloadHistory[type].append(requestPayload);
        if (m_silent.contains(type)) {
            return;
        }
        if (m_rawResponses.contains(type)) {
            connection->send(m_rawResponses.value(type));
            return;
        }
        QByteArray payload = m_responses.value(
            type, QByteArrayLiteral("{\"success\":false,\"error\":\"resposta ausente\"}"));
        if (m_responseSequences.contains(type)) {
            QList<QByteArray>& seq = m_responseSequences[type];
            if (!seq.isEmpty()) {
                payload = seq.takeFirst();
            }
        }
        connection->send(frame(type, payload));
    }

    [[nodiscard]] QByteArray lastPayload(quint32 type) const {
        return m_payloads.value(type);
    }
    [[nodiscard]] QList<QByteArray> payloads(quint32 type) const {
        return m_payloadHistory.value(type);
    }

  private:
    void onNewConnection() {
        while (m_server.hasPendingConnections()) {
            auto* connection = new FakeConnection(m_server.nextPendingConnection(), this);
            m_connections.append(connection);
        }
    }

    QLocalServer m_server;
    QHash<quint32, QByteArray> m_responses;
    QHash<quint32, QByteArray> m_rawResponses;
    QHash<quint32, QList<QByteArray>> m_responseSequences;
    QSet<quint32> m_silent;
    QHash<quint32, int> m_counts;
    QHash<quint32, QByteArray> m_payloads;
    QHash<quint32, QList<QByteArray>> m_payloadHistory;
    QList<FakeConnection*> m_connections;
};

FakeConnection::FakeConnection(QLocalSocket* socket, FakeI3Server* server, QObject* parent)
    : QObject(parent), m_socket(socket), m_server(server) {
    socket->setParent(this);
    connect(socket, &QLocalSocket::readyRead, this, &FakeConnection::onReadyRead);
    connect(socket, &QLocalSocket::disconnected, this, &QObject::deleteLater);
}

void FakeConnection::onReadyRead() {
    m_buffer.append(m_socket->readAll());
    const auto readU32 = [this](int offset) {
        quint32 value = 0;
        for (int i = 0; i < 4; ++i) {
            value |= static_cast<quint32>(static_cast<quint8>(m_buffer.at(offset + i))) << (8 * i);
        }
        return value;
    };
    while (m_buffer.size() >= 14) {
        if (!m_buffer.startsWith("i3-ipc")) {
            m_buffer.clear();
            return;
        }
        const quint32 length = readU32(6);
        const quint32 type = readU32(10);
        if (length > 1024 * 1024) {
            m_buffer.clear();
            return;
        }
        if (m_buffer.size() < 14 + static_cast<qsizetype>(length)) {
            return;
        }
        const QByteArray requestPayload = m_buffer.mid(14, static_cast<qsizetype>(length));
        m_buffer.remove(0, 14 + static_cast<qsizetype>(length));
        m_server->respond(this, type, requestPayload);
    }
}

const QByteArray kVersion(R"({"major":1,"minor":9,"patch":0,"human_readable":"sway version 1.9"})");
const QByteArray kTree = R"({
  "id":1,"name":"root","type":"root","nodes":[
    {"id":10,"name":"","type":"output","rect":{"x":0,"y":0,"width":1920,"height":1080},"nodes":[
      {"id":100,"name":"1","type":"workspace","num":1,"output":"DP-1","nodes":[
        {"id":1000,"name":"Firefox","type":"con","window":42,
         "rect":{"x":10,"y":20,"width":800,"height":600},
         "window_properties":{"class":"firefox","instance":"Firefox","title":"Firefox — Linux Context","window_role":"browser"}}
      ]}
    ]},
    {"id":11,"name":"","type":"output","nodes":[
      {"id":101,"name":"2","type":"workspace","num":2,"output":"HDMI-A-1","nodes":[
        {"id":1001,"name":"Terminal","type":"floating_con","window":43,
         "rect":{"x":900,"y":30,"width":400,"height":300},
         "window_properties":{"class":"Alacritty","instance":"alacritty","title":"Terminal","window_role":"terminal"}}
      ]}
    ]}
  ]}
)";
const QByteArray kOutputs = R"([
  {"name":"DP-1","active":true,"make":"Dell","model":"U2720Q","serial":"ABC123",
   "rect":{"x":0,"y":0,"width":1920,"height":1080},"scale":2.0,"current_workspace":"1"},
  {"name":"HDMI-A-1","active":false,"make":"Samsung","model":"S24","serial":"DEF456",
   "rect":{"x":1920,"y":0,"width":1280,"height":720},"scale":1.0,"current_workspace":"2"}
])";
const QByteArray kWorkspaces = R"([
  {"id":100,"num":1,"name":"1","output":"DP-1","visible":true,"focused":true},
  {"id":101,"num":2,"name":"2","output":"HDMI-A-1","visible":false,"focused":false},
  {"id":102,"num":3,"name":"3","output":"DP-1","visible":false,"focused":false}
])";

QByteArray treeWithWindowId(const QByteArray& id) {
    const QByteArray field =
        id.isEmpty() ? QByteArray() : QByteArrayLiteral("\"id\":") + id + QByteArrayLiteral(",");
    return QByteArrayLiteral("{\"id\":1,\"type\":\"root\",\"nodes\":[{\"id\":10,"
                             "\"type\":\"output\",\"nodes\":[{\"id\":100,"
                             "\"type\":\"workspace\",\"num\":1,\"output\":\"DP-1\",\"nodes\":[") +
           QByteArrayLiteral("{") + field +
           QByteArrayLiteral("\"type\":\"con\",\"window\":42,\"rect\":{\"x\":0,\"y\":0,"
                             "\"width\":100,\"height\":100},\"window_properties\":"
                             "{\"class\":\"firefox\",\"instance\":\"Firefox\"}}]}]}]}");
}

QByteArray treeWithRect(qint64 x, qint64 y, qint64 w, qint64 h) {
    const QByteArray field = QByteArrayLiteral("\"id\":1000,");
    return QByteArrayLiteral("{\"id\":1,\"type\":\"root\",\"nodes\":[{\"id\":10,"
                             "\"type\":\"output\",\"nodes\":[{\"id\":100,"
                             "\"type\":\"workspace\",\"num\":1,\"output\":\"DP-1\",\"nodes\":[") +
           QByteArrayLiteral("{") + field +
           QByteArrayLiteral("\"type\":\"con\",\"window\":42,\"rect\":{\"x\":") +
           QByteArray::number(x) + QByteArrayLiteral(",\"y\":") + QByteArray::number(y) +
           QByteArrayLiteral(",\"width\":") + QByteArray::number(w) +
           QByteArrayLiteral(",\"height\":") + QByteArray::number(h) + QByteArrayLiteral("},") +
           QByteArrayLiteral(
               "\"window_properties\":{\"class\":\"firefox\",\"instance\":\"Firefox\"}}]}]}]}");
}

QByteArray treeWithRectFrac(double x, double y, double w, double h) {
    const QByteArray field = QByteArrayLiteral("\"id\":1000,");
    auto toNum = [](double v) {
        // format with decimal if not integer
        if (std::floor(v) == v && std::fabs(v) < 1e12) {
            return QByteArray::number(static_cast<qint64>(v));
        }
        return QByteArray::number(v, 'f', 1);
    };
    return QByteArrayLiteral("{\"id\":1,\"type\":\"root\",\"nodes\":[{\"id\":10,"
                             "\"type\":\"output\",\"nodes\":[{\"id\":100,"
                             "\"type\":\"workspace\",\"num\":1,\"output\":\"DP-1\",\"nodes\":[") +
           QByteArrayLiteral("{") + field +
           QByteArrayLiteral("\"type\":\"con\",\"window\":42,\"rect\":{\"x\":") + toNum(x) +
           QByteArrayLiteral(",\"y\":") + toNum(y) + QByteArrayLiteral(",\"width\":") + toNum(w) +
           QByteArrayLiteral(",\"height\":") + toNum(h) + QByteArrayLiteral("},") +
           QByteArrayLiteral(
               "\"window_properties\":{\"class\":\"firefox\",\"instance\":\"Firefox\"}}]}]}]}");
}

} // namespace

class SwayBackendTest final : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void init();
    void cleanup();

    void readsVersionAndCapabilities();
    void mapsWindowsFromTree();
    void mapsDisplaysAndWorkspaceCounts();
    void rejectsInvalidVersionJson();
    void rejectsInsaneVersionNumbers();
    void rejectsInvalidTreeJson();
    void rejectsInvalidOutputsJson();
    void rejectsInvalidWorkspacesJson();
    void rejectsInvalidWorkspaceNumInTree();
    void rejectsUnsafeWindowIds();
    void reportsTimeout();
    void versionUnavailableDisablesEnumeration();
    void captureAndRestoreAreUnsupported();
    void capturePocDisabledReturnsUnverifiedUnsupported();
    void capturePocEnabledReturnsMappedWindows();
    void restorePocEnabledSendsExpectedCommands();
    void restorePreflightRejectsWithoutSendingCommands();
    void restorePreflightEmitsOutputAndWorkspaceCommands();
    void restoreStopsOnPartialFailure();
    void restoreMovesOnlyResolvedLayoutWindows();
    void rejectsOversizedPayload();
    void rejectsFractionalOrUnsafeGeometry();
    void mapsNativeWaylandIdentityB1();
    void mapsXwaylandIdentityB1();
    void excludesTransientOrInsufficientSignals();
    void excludesNodesWithoutUsefulAppIdentity();
    void mapsPidAndKeepsConIdSessionOnly();
    void excludesPartialXwaylandIdentityWithoutB1AppId();
    void mapsOutputsWithProtocolFieldsAndNoInventedSerial();
    void rejectsInvalidOutputFields();
    void countsWorkspacesStrictlyPerOutput();
    void rejectsInvalidWorkspaceFields();
    void handlesUnexpectedOutputAndWorkspaceValuesWithoutCrash();
    void runCommandFramingAndResponseValidation();
    void runCommandRejectsInvalidConId();
    void runCommandRejectsInvalidNames();
    void runCommandRejectsInvalidGeometry();
    void runCommandBuilderProducesConfirmedSyntax();
    void runCommandRejectsNamesAbsentFromInventory();

  private:
    CapabilityStatus initialize(SwayBackend& backend);
    BackendResult listWindows(SwayBackend& backend);
    BackendResult listDisplays(SwayBackend& backend);
    BackendResult capture(SwayBackend& backend);
    BackendResult restore(SwayBackend& backend, const WindowLayout& layout);
    struct CommandResult {
        bool ok = false;
        QString error;
    };
    CommandResult runCommand(SwayBackend& backend, const QByteArray& payload);

    QTemporaryDir m_dir;
    FakeI3Server m_server;
};

void SwayBackendTest::init() {
    QVERIFY(m_dir.isValid());
    QVERIFY(m_server.listen(m_dir.filePath(QStringLiteral("sway-ipc.sock"))));
    qputenv("SWAYSOCK", m_dir.filePath(QStringLiteral("sway-ipc.sock")).toUtf8());
    m_server.setResponse(kGetVersion, QByteArray(kVersion));
    m_server.setResponse(kGetOutputs, QByteArray(kOutputs));
    m_server.setResponse(kGetWorkspaces, QByteArray(kWorkspaces));
    m_server.setResponse(kGetTree, QByteArray(kTree));
}

void SwayBackendTest::cleanup() {
    m_server.reset(m_dir.filePath(QStringLiteral("sway-ipc.sock")));
    qunsetenv("SWAYSOCK");
}

CapabilityStatus SwayBackendTest::initialize(SwayBackend& backend) {
    CapabilityStatus status = CapabilityStatus::Failed;
    bool done = false;
    backend.initialize([&status, &done](CapabilityStatus result) {
        status = result;
        done = true;
    });
    waitFor(done);
    return status;
}

BackendResult SwayBackendTest::listWindows(SwayBackend& backend) {
    BackendResult result;
    bool done = false;
    backend.listWindows([&result, &done](BackendResult value) {
        result = std::move(value);
        done = true;
    });
    waitFor(done);
    return result;
}

BackendResult SwayBackendTest::listDisplays(SwayBackend& backend) {
    BackendResult result;
    bool done = false;
    backend.listDisplays([&result, &done](BackendResult value) {
        result = std::move(value);
        done = true;
    });
    waitFor(done);
    return result;
}

BackendResult SwayBackendTest::capture(SwayBackend& backend) {
    BackendResult result;
    bool done = false;
    backend.captureLayout([&result, &done](BackendResult value) {
        result = std::move(value);
        done = true;
    });
    waitFor(done);
    return result;
}

BackendResult SwayBackendTest::restore(SwayBackend& backend, const WindowLayout& layout) {
    BackendResult result;
    bool done = false;
    backend.restoreLayout(layout, [&result, &done](BackendResult value) {
        result = std::move(value);
        done = true;
    });
    waitFor(done);
    return result;
}

SwayBackendTest::CommandResult SwayBackendTest::runCommand(SwayBackend& backend,
                                                           const QByteArray& payload) {
    CommandResult result;
    bool done = false;
    backend.runCommand(payload, [&result, &done](bool ok, QString error) {
        result.ok = ok;
        result.error = std::move(error);
        done = true;
    });
    waitFor(done);
    return result;
}

void SwayBackendTest::readsVersionAndCapabilities() {
    SwayBackend backend;
    QCOMPARE(backend.backendId(), QStringLiteral("sway-ipc"));
    QVERIFY(backend.backendVersion().isEmpty());
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    QVERIFY(backend.backendVersion().contains(QStringLiteral("1.9")));
    QVERIFY(backend.capabilities().contains(Capability::EnumerateWindows));
    QVERIFY(backend.capabilities().contains(Capability::IdentifyDisplays));
    QVERIFY(!backend.capabilities().contains(Capability::MoveResizeWindows));
    QVERIFY(backend.lastError().isEmpty());
    QCOMPARE(m_server.requestCount(kGetVersion), 1);
}

void SwayBackendTest::mapsWindowsFromTree() {
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    const BackendResult result = listWindows(backend);
    QCOMPARE(result.status, CapabilityStatus::Supported);
    QCOMPARE(result.windows.size(), 2);

    const WindowInfo& first = result.windows.first();
    QCOMPARE(first.id, QStringLiteral("1000"));
    QCOMPARE(first.title, QStringLiteral("Firefox — Linux Context"));
    QCOMPARE(first.resourceClass, QStringLiteral("firefox"));
    QCOMPARE(first.resourceName, QStringLiteral("Firefox"));
    QCOMPARE(first.windowRole, QStringLiteral("browser"));
    QCOMPARE(first.geometry, QRect(10, 20, 800, 600));
    QCOMPARE(first.desktop, 1);
    QCOMPARE(first.screen, 0);
    QCOMPARE(first.outputName, QStringLiteral("DP-1"));
    QVERIFY(first.desktopFileName.isEmpty());
    QVERIFY(first.outputSerial.isEmpty());

    const WindowInfo& second = result.windows.at(1);
    QCOMPARE(second.id, QStringLiteral("1001"));
    QCOMPARE(second.desktop, 2);
    QCOMPARE(second.outputName, QStringLiteral("HDMI-A-1"));
    QCOMPARE(second.geometry, QRect(900, 30, 400, 300));
    QCOMPARE(m_server.requestCount(kGetTree), 1);
}

void SwayBackendTest::mapsDisplaysAndWorkspaceCounts() {
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    const BackendResult result = listDisplays(backend);
    QCOMPARE(result.status, CapabilityStatus::Supported);
    QCOMPARE(result.displays.size(), 2);

    const DisplayInfo& first = result.displays.first();
    QCOMPARE(first.name, QStringLiteral("DP-1"));
    QVERIFY(first.serialNumber.isEmpty());
    QCOMPARE(first.width, 1920);
    QCOMPARE(first.height, 1080);
    QCOMPARE(first.scale, 2.0);
    QCOMPARE(first.desktopCount, 2);

    const DisplayInfo& second = result.displays.at(1);
    QCOMPARE(second.name, QStringLiteral("HDMI-A-1"));
    QVERIFY(second.serialNumber.isEmpty());
    QCOMPARE(second.desktopCount, 1);
    QCOMPARE(second.scale, 1.0);
    QCOMPARE(m_server.requestCount(kGetOutputs), 1);
    QCOMPARE(m_server.requestCount(kGetWorkspaces), 1);
}

void SwayBackendTest::rejectsInvalidVersionJson() {
    m_server.setResponse(kGetVersion, QByteArrayLiteral("{invalid"));
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Unavailable);
    QVERIFY(backend.backendVersion().isEmpty());
    QVERIFY(backend.capabilities().isEmpty());
    QVERIFY(!backend.lastError().isEmpty());
}

void SwayBackendTest::rejectsInsaneVersionNumbers() {
    SwayBackend backend;
    m_server.setResponse(
        kGetVersion,
        QByteArrayLiteral(
            "{\"major\":1e30,\"minor\":9,\"patch\":0,\"human_readable\":\"sway 1e30\"}"));
    QCOMPARE(initialize(backend), CapabilityStatus::Unavailable);
    QVERIFY(backend.backendVersion().isEmpty());

    m_server.setResponse(kGetVersion, QByteArrayLiteral("{\"major\":1.5,\"minor\":9,\"patch\":0}"));
    QCOMPARE(initialize(backend), CapabilityStatus::Unavailable);
    QVERIFY(backend.backendVersion().isEmpty());

    m_server.setResponse(kGetVersion,
                         QByteArrayLiteral("{\"major\":1001,\"minor\":9,\"patch\":0}"));
    QCOMPARE(initialize(backend), CapabilityStatus::Unavailable);
    QVERIFY(backend.backendVersion().isEmpty());
}

void SwayBackendTest::rejectsInvalidTreeJson() {
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    m_server.setResponse(kGetTree, QByteArrayLiteral("[]"));
    const BackendResult result = listWindows(backend);
    QCOMPARE(result.status, CapabilityStatus::Failed);
    QVERIFY(result.windows.isEmpty());
    QVERIFY(!result.message.isEmpty());
}

void SwayBackendTest::rejectsInvalidOutputsJson() {
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    m_server.setResponse(kGetOutputs, QByteArrayLiteral("{invalid"));
    BackendResult result = listDisplays(backend);
    QCOMPARE(result.status, CapabilityStatus::Failed);
    QVERIFY(result.displays.isEmpty());
    QVERIFY(!result.message.isEmpty());

    m_server.setResponse(
        kGetOutputs,
        QByteArrayLiteral(
            "[{\"name\":\"DP-1\",\"active\":true,\"make\":\"D\",\"model\":\"M\",\"serial\":\"S\","
            "\"rect\":{\"x\":0,\"y\":0,\"width\":1920,\"height\":1080},\"scale\":1.0,"
            "\"current_workspace\":\"1\"},7]"));
    result = listDisplays(backend);
    QCOMPARE(result.status, CapabilityStatus::Failed);
    QVERIFY(result.message.contains(QStringLiteral("output")));

    m_server.setResponse(kGetOutputs, QByteArrayLiteral("[{\"name\":7}]"));
    result = listDisplays(backend);
    QCOMPARE(result.status, CapabilityStatus::Failed);
    QVERIFY(result.message.contains(QStringLiteral("nome")));

    const QByteArray base =
        QByteArrayLiteral("\"name\":\"DP-1\",\"active\":true,\"make\":\"D\",\"model\":\"M\","
                          "\"serial\":\"S\",\"scale\":1.0,\"current_workspace\":\"1\"");
    const QList<QByteArray> invalidGeometry = {
        QByteArrayLiteral("[{") + base +
            QByteArrayLiteral(",\"rect\":{\"x\":0,\"y\":0,\"width\":0,\"height\":1080}}]"),
        QByteArrayLiteral("[{") + base +
            QByteArrayLiteral(",\"rect\":{\"x\":0,\"y\":0,\"width\":-1,\"height\":1080}}]"),
        QByteArrayLiteral("[{") + base +
            QByteArrayLiteral(",\"rect\":{\"x\":0,\"y\":0,\"width\":\"1920\",\"height\":1080}}]"),
        QByteArrayLiteral("[{") + base +
            QByteArrayLiteral(",\"rect\":{\"x\":0,\"y\":0,\"width\":2000000,\"height\":1080}}]"),
        QByteArrayLiteral("[{") + base +
            QByteArrayLiteral(",\"rect\":{\"x\":0,\"y\":0,\"height\":1080}}]"),
    };
    for (const QByteArray& invalid : invalidGeometry) {
        m_server.setResponse(kGetOutputs, invalid);
        result = listDisplays(backend);
        QCOMPARE(result.status, CapabilityStatus::Failed);
        QVERIFY(result.displays.isEmpty());
        QVERIFY(result.message.contains(QStringLiteral("geometria")));
    }

    // Overflow-to-non-finite can be rejected by JSON parser or geometry guard; both fail-closed.
    m_server.setResponse(
        kGetOutputs,
        QByteArrayLiteral(
            "[{\"name\":\"DP-1\",\"active\":true,\"make\":\"D\",\"model\":\"M\",\"serial\":\"S\","
            "\"rect\":{\"x\":0,\"y\":0,\"width\":1e309,\"height\":1080},\"scale\":1.0,"
            "\"current_workspace\":\"1\"}]"));
    result = listDisplays(backend);
    QCOMPARE(result.status, CapabilityStatus::Failed);
    QVERIFY(result.displays.isEmpty());
}

void SwayBackendTest::rejectsInvalidWorkspacesJson() {
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    m_server.setResponse(kGetWorkspaces, QByteArrayLiteral("{invalid"));
    BackendResult result = listDisplays(backend);
    QCOMPARE(result.status, CapabilityStatus::Failed);
    QVERIFY(result.displays.isEmpty());
    QVERIFY(!result.message.isEmpty());

    m_server.setResponse(kGetWorkspaces, QByteArrayLiteral("[1]"));
    result = listDisplays(backend);
    QCOMPARE(result.status, CapabilityStatus::Failed);
    QVERIFY(result.message.contains(QStringLiteral("workspace")));

    for (const QByteArray& invalid :
         {QByteArrayLiteral("[{\"num\":1,\"name\":\"1\",\"visible\":true,\"focused\":false}]"),
          QByteArrayLiteral("[{\"num\":1,\"name\":\"1\",\"output\":\"\",\"visible\":true,"
                            "\"focused\":false}]"),
          QByteArrayLiteral(
              "[{\"num\":1,\"name\":\"1\",\"output\":7,\"visible\":true,\"focused\":false}]")}) {
        m_server.setResponse(kGetWorkspaces, invalid);
        const BackendResult invalidResult = listDisplays(backend);
        QCOMPARE(invalidResult.status, CapabilityStatus::Failed);
        QVERIFY(invalidResult.message.contains(QStringLiteral("output")));
    }
}

void SwayBackendTest::rejectsInvalidWorkspaceNumInTree() {
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);

    for (const QByteArray& num :
         {QByteArrayLiteral("2000001"), QByteArrayLiteral("-2"), QByteArrayLiteral("1e309"),
          QByteArrayLiteral("\"1\""), QByteArrayLiteral("true"), QByteArrayLiteral("false"),
          QByteArrayLiteral("{}"), QByteArrayLiteral("[]"), QByteArrayLiteral("\"foo\"")}) {
        m_server.setResponse(
            kGetTree,
            QByteArrayLiteral(
                "{\"id\":1,\"type\":\"root\",\"nodes\":[{\"id\":10,\"type\":\"output\","
                "\"nodes\":[{\"id\":100,\"type\":\"workspace\",\"num\":") +
                num +
                QByteArrayLiteral(",\"output\":\"DP-1\",\"nodes\":[{\"id\":1000,\"type\":\"con\","
                                  "\"window\":42,\"rect\":{\"x\":0,\"y\":0,\"width\":100,"
                                  "\"height\":100},\"window_properties\":{\"class\":\"firefox\","
                                  "\"instance\":\"Firefox\"}}]}]}]}"));
        const BackendResult result = listWindows(backend);
        QCOMPARE(result.status, CapabilityStatus::Failed);
        QVERIFY(result.windows.isEmpty());
        QVERIFY(!result.message.isEmpty());
    }
}

void SwayBackendTest::rejectsUnsafeWindowIds() {
    const QList<QByteArray> unsafeIds = {
        QByteArrayLiteral("9007199254740993"),
        QByteArrayLiteral("\"") + QByteArray(4097, 'a') + QByteArrayLiteral("\""),
        QByteArrayLiteral("\"abc\""),
        QByteArrayLiteral("null"),
        QByteArray(),
    };
    for (const QByteArray& id : unsafeIds) {
        m_server.setResponse(kGetTree, treeWithWindowId(id));
        SwayBackend backend;
        QCOMPARE(initialize(backend), CapabilityStatus::Supported);
        const BackendResult result = listWindows(backend);
        QCOMPARE(result.status, CapabilityStatus::Failed);
        QVERIFY(result.windows.isEmpty());
        QVERIFY(result.message.contains(QStringLiteral("ID")));
    }
}

void SwayBackendTest::reportsTimeout() {
    m_server.setSilent(kGetVersion);
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Unavailable);
    QVERIFY(!backend.lastError().isEmpty());

    m_server.clearSilent();
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    m_server.setSilent(kGetTree);
    const BackendResult result = listWindows(backend);
    QCOMPARE(result.status, CapabilityStatus::Failed);
    QVERIFY(!result.message.isEmpty());
}

void SwayBackendTest::versionUnavailableDisablesEnumeration() {
    m_server.setResponse(kGetVersion, QByteArrayLiteral("{}"));
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Unavailable);
    const BackendResult result = listWindows(backend);
    QCOMPARE(result.status, CapabilityStatus::Unavailable);
    QVERIFY(result.windows.isEmpty());
    QCOMPARE(m_server.requestCount(kGetTree), 0);
}

void SwayBackendTest::captureAndRestoreAreUnsupported() {
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);

    const BackendResult captured = capture(backend);
    QCOMPARE(captured.status, CapabilityStatus::Unsupported);
    QCOMPARE(captured.windows.size(), 2);
    QVERIFY2(captured.message.contains(QStringLiteral("unverified"), Qt::CaseInsensitive) ||
                 captured.message.contains(QStringLiteral("sem POC real"), Qt::CaseInsensitive) ||
                 captured.message.contains(QStringLiteral("sem prova de conceito real"),
                                           Qt::CaseInsensitive),
             qPrintable(captured.message));

    const BackendResult restored = restore(backend, {});
    QCOMPARE(restored.status, CapabilityStatus::Unsupported);
    QVERIFY2(restored.message.contains(QStringLiteral("unverified"), Qt::CaseInsensitive) ||
                 restored.message.contains(QStringLiteral("sem POC real"), Qt::CaseInsensitive) ||
                 restored.message.contains(QStringLiteral("sem prova de conceito real"),
                                           Qt::CaseInsensitive),
             qPrintable(restored.message));
    QCOMPARE(m_server.requestCount(kGetTree), 2);
}

void SwayBackendTest::capturePocDisabledReturnsUnverifiedUnsupported() {
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);

    // A1: seam desativado por omissão - sem prova real de compositor.
    const BackendResult captured = capture(backend);
    QCOMPARE(captured.status, CapabilityStatus::Unsupported);
    QVERIFY(captured.message.contains(QStringLiteral("unverified"), Qt::CaseInsensitive) ||
            captured.message.contains(QStringLiteral("sem POC real"), Qt::CaseInsensitive) ||
            captured.message.contains(QStringLiteral("sem prova de conceito real"),
                                      Qt::CaseInsensitive));

    WindowLayout layout;
    WindowRule rule;
    rule.windowId = QStringLiteral("1000");
    rule.x = 10;
    rule.y = 20;
    rule.width = 800;
    rule.height = 600;
    layout.windows.append(rule);

    const BackendResult restored = restore(backend, layout);
    QCOMPARE(restored.status, CapabilityStatus::Unsupported);
    QVERIFY(restored.message.contains(QStringLiteral("unverified"), Qt::CaseInsensitive) ||
            restored.message.contains(QStringLiteral("sem POC real"), Qt::CaseInsensitive) ||
            restored.message.contains(QStringLiteral("sem prova de conceito real"),
                                      Qt::CaseInsensitive));
    QCOMPARE(m_server.requestCount(kRunCommand), 0);
}

void SwayBackendTest::capturePocEnabledReturnsMappedWindows() {
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    backend.setWritePocEnabledForTests(true); // TEST-ONLY: fake IPC, not real compositor proof.

    const BackendResult captured = capture(backend);
    QCOMPARE(captured.status, CapabilityStatus::Supported);
    QCOMPARE(captured.windows.size(), 2);
    QCOMPARE(captured.windows.at(0).id, QStringLiteral("1000"));
    QCOMPARE(captured.windows.at(1).id, QStringLiteral("1001"));
}

void SwayBackendTest::restorePocEnabledSendsExpectedCommands() {
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    backend.setWritePocEnabledForTests(true); // TEST-ONLY: fake IPC, not real compositor proof.
    m_server.setResponse(kRunCommand, QByteArrayLiteral("[{\"success\":true}]"));

    WindowLayout layout;
    WindowRule rule;
    rule.windowId = QStringLiteral("1000");
    rule.x = 10;
    rule.y = 20;
    rule.width = 800;
    rule.height = 600;
    layout.windows.append(rule);

    const BackendResult restored = restore(backend, layout);
    QCOMPARE(restored.status, CapabilityStatus::Supported);
    QVERIFY(restored.message.isEmpty());

    const QList<QByteArray> payloads = m_server.payloads(kRunCommand);
    QCOMPARE(payloads.size(), 2);
    QVERIFY(
        payloads.contains(QByteArrayLiteral("[con_id=1000] move absolute position 10 px 20 px")));
    QVERIFY(payloads.contains(
        QByteArrayLiteral("[con_id=1000] resize set width 800 px height 600 px")));
}

void SwayBackendTest::restorePreflightRejectsWithoutSendingCommands() {
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    backend.setWritePocEnabledForTests(true); // TEST-ONLY
    m_server.setResponse(kRunCommand, QByteArrayLiteral("[{\"success\":true}]"));

    const auto runPreflightFailure = [&](const WindowLayout& layout) {
        const int before = m_server.requestCount(kRunCommand);
        const BackendResult result = restore(backend, layout);
        QVERIFY2(result.status == CapabilityStatus::Failed ||
                     result.status == CapabilityStatus::Unsupported,
                 qPrintable(result.message));
        QCOMPARE(m_server.requestCount(kRunCommand), before);
    };

    // windowId vazio (guard de preflight)
    {
        WindowLayout layout;
        WindowRule rule;
        rule.windowId = QString();
        rule.x = 0;
        rule.y = 0;
        rule.width = 100;
        rule.height = 100;
        layout.windows.append(rule);
        runPreflightFailure(layout);
    }

    // Target sem janela resolvida
    {
        WindowLayout layout;
        WindowRule rule;
        rule.windowId = QStringLiteral("9999");
        rule.x = 0;
        rule.y = 0;
        rule.width = 100;
        rule.height = 100;
        layout.windows.append(rule);
        runPreflightFailure(layout);
    }

    // Output ausente do inventário
    {
        WindowLayout layout;
        WindowRule rule;
        rule.windowId = QStringLiteral("1000");
        rule.x = 0;
        rule.y = 0;
        rule.width = 100;
        rule.height = 100;
        rule.selector.outputName = QStringLiteral("MISSING-1");
        layout.windows.append(rule);
        runPreflightFailure(layout);
    }

    // Workspace inválido/ausente do inventário
    {
        WindowLayout layout;
        WindowRule rule;
        rule.windowId = QStringLiteral("1000");
        rule.x = 0;
        rule.y = 0;
        rule.width = 100;
        rule.height = 100;
        rule.desktop = 99;
        layout.windows.append(rule);
        runPreflightFailure(layout);
    }

    // Comando/geometria inválida
    {
        WindowLayout layout;
        WindowRule rule;
        rule.windowId = QStringLiteral("1000");
        rule.x = 0;
        rule.y = 0;
        rule.width = 0;
        rule.height = 100;
        layout.windows.append(rule);
        runPreflightFailure(layout);
    }

    QCOMPARE(m_server.requestCount(kRunCommand), 0);
}

void SwayBackendTest::restorePreflightEmitsOutputAndWorkspaceCommands() {
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    backend.setWritePocEnabledForTests(true); // TEST-ONLY
    m_server.setResponse(kRunCommand, QByteArrayLiteral("[{\"success\":true}]"));

    WindowLayout layout;
    WindowRule rule;
    rule.windowId = QStringLiteral("1000");
    rule.x = 10;
    rule.y = 20;
    rule.width = 800;
    rule.height = 600;
    rule.selector.outputName = QStringLiteral("HDMI-A-1");
    rule.desktop = 2;
    layout.windows.append(rule);

    const BackendResult restored = restore(backend, layout);
    QCOMPARE(restored.status, CapabilityStatus::Supported);
    QVERIFY(restored.message.isEmpty());

    const QList<QByteArray> payloads = m_server.payloads(kRunCommand);
    QCOMPARE(payloads.size(), 4);
    QVERIFY(
        payloads.contains(QByteArrayLiteral("[con_id=1000] move absolute position 10 px 20 px")));
    QVERIFY(payloads.contains(
        QByteArrayLiteral("[con_id=1000] resize set width 800 px height 600 px")));
    QVERIFY(
        payloads.contains(QByteArrayLiteral("[con_id=1000] move container to output HDMI-A-1")));
    QVERIFY(payloads.contains(QByteArrayLiteral("[con_id=1000] move container to workspace 2")));
}

void SwayBackendTest::restoreStopsOnPartialFailure() {
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    backend.setWritePocEnabledForTests(true); // TEST-ONLY
    m_server.setResponseSequence(kRunCommand,
                                 {QByteArrayLiteral("[{\"success\":true}]"),
                                  QByteArrayLiteral("[{\"success\":false,\"error\":\"rejected\"}]"),
                                  QByteArrayLiteral("[{\"success\":true}]")});

    WindowLayout layout;
    WindowRule first;
    first.windowId = QStringLiteral("1000");
    first.x = 1;
    first.y = 2;
    first.width = 100;
    first.height = 100;
    layout.windows.append(first);
    WindowRule second;
    second.windowId = QStringLiteral("1001");
    second.x = 3;
    second.y = 4;
    second.width = 200;
    second.height = 200;
    layout.windows.append(second);

    const BackendResult restored = restore(backend, layout);
    QCOMPARE(restored.status, CapabilityStatus::Failed);
    QVERIFY2(restored.message.contains(QStringLiteral("parcial"), Qt::CaseInsensitive),
             qPrintable(restored.message));
    QVERIFY2(restored.message.contains(QStringLiteral("sem rollback"), Qt::CaseInsensitive),
             qPrintable(restored.message));
    // 2 commands for first rule + 1st of second fails => 3 total, 4th never sent
    QVERIFY(m_server.requestCount(kRunCommand) < 4);
    QVERIFY(m_server.requestCount(kRunCommand) >= 2);
}

void SwayBackendTest::restoreMovesOnlyResolvedLayoutWindows() {
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    backend.setWritePocEnabledForTests(true); // TEST-ONLY
    m_server.setResponse(kRunCommand, QByteArrayLiteral("[{\"success\":true}]"));

    WindowLayout layout;
    WindowRule rule;
    rule.windowId = QStringLiteral("1000");
    rule.x = 5;
    rule.y = 6;
    rule.width = 300;
    rule.height = 300;
    layout.windows.append(rule);

    const BackendResult restored = restore(backend, layout);
    QCOMPARE(restored.status, CapabilityStatus::Supported);
    const QList<QByteArray> payloads = m_server.payloads(kRunCommand);
    for (const QByteArray& payload : payloads) {
        QVERIFY(payload.contains("con_id=1000"));
        QVERIFY(!payload.contains("con_id=1001"));
    }
}

void SwayBackendTest::rejectsOversizedPayload() {
    QByteArray oversized("i3-ipc", 6);
    for (int i = 0; i < 4; ++i) {
        oversized.append(static_cast<char>((0x400001U >> (8 * i)) & 0xffU));
    }
    oversized.append("\0\0\0\7", 4);
    m_server.setRawResponse(kGetVersion, oversized);
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Unavailable);
    QVERIFY(backend.backendVersion().isEmpty());
}

void SwayBackendTest::rejectsFractionalOrUnsafeGeometry() {
    // Regra explícita: fração finita => qRound; dimensão inválida após conversão rejeita.
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);

    // Fractional values: qRound normalizes, valid result accepted.
    m_server.setResponse(kGetTree,
                         treeWithRectFrac(10.5, -1.2, 800.6, 600.4)); // qRound: 11,-1,801,600
    BackendResult result = listWindows(backend);
    QCOMPARE(result.status, CapabilityStatus::Supported);
    QCOMPARE(result.windows.size(), 1);
    QCOMPARE(result.windows.first().geometry, QRect(11, -1, 801, 600));

    // Dimension invalid after conversion (height -1.2 => qRound -1) rejects.
    m_server.setResponse(kGetTree, treeWithRectFrac(10.5, -1.2, 10.5, -1.2));
    result = listWindows(backend);
    QCOMPARE(result.status, CapabilityStatus::Failed);
    QVERIFY(result.windows.isEmpty());
    QVERIFY(!result.message.isEmpty());

    // Negative dimensions rejected.
    m_server.setResponse(kGetTree, treeWithRect(-10, -5, -100, 50));
    result = listWindows(backend);
    QCOMPARE(result.status, CapabilityStatus::Failed);
    QVERIFY(result.windows.isEmpty());

    m_server.setResponse(kGetTree, treeWithRect(-10, -5, 100, -1));
    result = listWindows(backend);
    QCOMPARE(result.status, CapabilityStatus::Failed);
    QVERIFY(result.windows.isEmpty());

    // Legitimate negatives accepted when valid.
    m_server.setResponse(kGetTree, treeWithRect(-10, -5, 100, 50));
    result = listWindows(backend);
    QCOMPARE(result.status, CapabilityStatus::Supported);
    QCOMPARE(result.windows.size(), 1);
    QCOMPARE(result.windows.first().geometry, QRect(-10, -5, 100, 50));

    // Values outside limits rejected.
    m_server.setResponse(kGetTree, treeWithRect(2000000, 0, 100, 100));
    result = listWindows(backend);
    QCOMPARE(result.status, CapabilityStatus::Failed);
    QVERIFY(result.windows.isEmpty());

    m_server.setResponse(kGetTree, treeWithRect(0, 0, 2000000, 100));
    result = listWindows(backend);
    QCOMPARE(result.status, CapabilityStatus::Failed);
    QVERIFY(result.windows.isEmpty());

    // Non-finite/overflow rejected (defensive: JSON parser may reject or parse as non-finite).
    m_server.setResponse(
        kGetTree,
        QByteArrayLiteral(
            "{\"id\":1,\"type\":\"root\",\"nodes\":[{\"id\":10,\"type\":\"output\","
            "\"nodes\":[{\"id\":100,\"type\":\"workspace\",\"num\":1,\"output\":\"DP-1\","
            "\"nodes\":[{\"id\":1000,\"type\":\"con\",\"window\":42,"
            "\"rect\":{\"x\":1e309,\"y\":0,\"width\":100,\"height\":100},"
            "\"window_properties\":{\"class\":\"firefox\",\"instance\":\"Firefox\"}}]}]}]}"));
    result = listWindows(backend);
    QCOMPARE(result.status, CapabilityStatus::Failed);
    QVERIFY(result.windows.isEmpty());

    // Non-number rect component rejected.
    m_server.setResponse(
        kGetTree,
        QByteArrayLiteral(
            "{\"id\":1,\"type\":\"root\",\"nodes\":[{\"id\":10,\"type\":\"output\","
            "\"nodes\":[{\"id\":100,\"type\":\"workspace\",\"num\":1,\"output\":\"DP-1\","
            "\"nodes\":[{\"id\":1000,\"type\":\"con\",\"window\":42,"
            "\"rect\":{\"x\":\"10\",\"y\":0,\"width\":100,\"height\":100},"
            "\"window_properties\":{\"class\":\"firefox\",\"instance\":\"Firefox\"}}]}]}]}"));
    result = listWindows(backend);
    QCOMPARE(result.status, CapabilityStatus::Failed);
    QVERIFY(result.windows.isEmpty());
}

void SwayBackendTest::mapsNativeWaylandIdentityB1() {
    m_server.setResponse(
        kGetTree, QByteArrayLiteral(
                      "{\"id\":1,\"type\":\"root\",\"nodes\":[{\"id\":10,\"type\":\"output\","
                      "\"name\":\"DP-1\",\"rect\":{\"x\":0,\"y\":0,\"width\":1920,\"height\":1080},"
                      "\"nodes\":[{\"id\":100,\"type\":\"workspace\",\"num\":3,\"output\":\"DP-1\","
                      "\"nodes\":[{\"id\":2001,\"type\":\"con\",\"name\":\"Dolphin\",\"pid\":1234,"
                      "\"app_id\":\"org.kde.dolphin\","
                      "\"rect\":{\"x\":10,\"y\":20,\"width\":800,\"height\":600},"
                      "\"focused\":true,\"visible\":true}]}]}]}"));
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    const BackendResult result = listWindows(backend);
    QCOMPARE(result.status, CapabilityStatus::Supported);
    QCOMPARE(result.windows.size(), 1);
    const WindowInfo& w = result.windows.first();
    QCOMPARE(w.id, QStringLiteral("2001"));
    QCOMPARE(w.appId, QStringLiteral("org.kde.dolphin"));
    QCOMPARE(w.resourceClass, QStringLiteral("org.kde.dolphin"));
    QCOMPARE(w.resourceName, QStringLiteral("org.kde.dolphin"));
    QCOMPARE(w.title, QStringLiteral("Dolphin"));
    QCOMPARE(w.geometry, QRect(10, 20, 800, 600));
    QCOMPARE(w.desktop, 3);
    QCOMPARE(w.outputName, QStringLiteral("DP-1"));
}

void SwayBackendTest::mapsXwaylandIdentityB1() {
    m_server.setResponse(
        kGetTree, QByteArrayLiteral(
                      "{\"id\":1,\"type\":\"root\",\"nodes\":[{\"id\":10,\"type\":\"output\","
                      "\"nodes\":[{\"id\":100,\"type\":\"workspace\",\"num\":1,\"output\":\"DP-1\","
                      "\"nodes\":["
                      "{\"id\":3001,\"type\":\"con\",\"window\":42,\"app_id\":\"firefox-esr\","
                      "\"rect\":{\"x\":0,\"y\":0,\"width\":100,\"height\":100},"
                      "\"window_properties\":{\"class\":\"Firefox\",\"instance\":\"Navigator\","
                      "\"title\":\"XWayland\",\"window_role\":\"browser\"}},"
                      "{\"id\":3002,\"type\":\"con\",\"window\":43,"
                      "\"rect\":{\"x\":0,\"y\":0,\"width\":100,\"height\":100},"
                      "\"window_properties\":{\"class\":\"XTerm\",\"instance\":\"xterm\","
                      "\"title\":\"Term\"}}"
                      "]}]}]}"));
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    const BackendResult result = listWindows(backend);
    QCOMPARE(result.status, CapabilityStatus::Supported);
    QCOMPARE(result.windows.size(), 2);

    const WindowInfo& withAppId = result.windows.first();
    QCOMPARE(withAppId.resourceClass, QStringLiteral("Firefox"));
    QCOMPARE(withAppId.resourceName, QStringLiteral("Navigator"));
    QCOMPARE(withAppId.appId, QStringLiteral("firefox-esr"));

    const WindowInfo& noAppId = result.windows.at(1);
    QCOMPARE(noAppId.resourceClass, QStringLiteral("XTerm"));
    QCOMPARE(noAppId.resourceName, QStringLiteral("xterm"));
    QCOMPARE(noAppId.appId, QStringLiteral("XTerm"));
}

void SwayBackendTest::excludesTransientOrInsufficientSignals() {
    m_server.setResponse(
        kGetTree,
        QByteArrayLiteral(
            "{\"id\":1,\"type\":\"root\",\"nodes\":[{\"id\":10,\"type\":\"output\","
            "\"nodes\":[{\"id\":100,\"type\":\"workspace\",\"num\":1,\"output\":\"DP-1\","
            "\"nodes\":["
            "{\"id\":4001,\"type\":\"con\",\"app_id\":\"org.kde.ok\","
            "\"rect\":{\"x\":0,\"y\":0,\"width\":100,\"height\":100},\"name\":\"OK\"},"
            "{\"id\":4002,\"type\":\"con\",\"app_id\":\"org.kde.popup\",\"transient_for\":4001,"
            "\"rect\":{\"x\":0,\"y\":0,\"width\":50,\"height\":50},\"name\":\"Popup\"},"
            "{\"id\":4003,\"type\":\"con\",\"app_id\":\"org.kde.tooltip\",\"window_type\":"
            "\"tooltip\","
            "\"rect\":{\"x\":0,\"y\":0,\"width\":50,\"height\":50},\"name\":\"Tip\"},"
            "{\"id\":4004,\"type\":\"con\",\"app_id\":\"org.kde.unknown\",\"window_type\":"
            "\"weird\","
            "\"rect\":{\"x\":0,\"y\":0,\"width\":50,\"height\":50},\"name\":\"Weird\"},"
            "{\"id\":4005,\"type\":\"con\",\"window\":44,"
            "\"rect\":{\"x\":0,\"y\":0,\"width\":50,\"height\":50},"
            "\"window_properties\":{\"class\":\"X\",\"instance\":\"x\",\"transient_for\":12345,"
            "\"title\":\"XTransient\"}},"
            "{\"id\":4006,\"type\":\"con\",\"app_id\":\"org.kde.boolfalse\",\"transient_for\":"
            "false,"
            "\"rect\":{\"x\":0,\"y\":0,\"width\":100,\"height\":100},\"name\":\"BoolFalse\"},"
            "{\"id\":4007,\"type\":\"con\",\"app_id\":\"org.kde.booltrue\",\"transient_for\":true,"
            "\"rect\":{\"x\":0,\"y\":0,\"width\":50,\"height\":50},\"name\":\"BoolTrue\"}"
            "]}]}]}"));
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    const BackendResult result = listWindows(backend);
    QCOMPARE(result.status, CapabilityStatus::Supported);
    QCOMPARE(result.windows.size(), 2);
    QCOMPARE(result.windows.at(0).id, QStringLiteral("4001"));
    QCOMPARE(result.windows.at(1).id, QStringLiteral("4006"));
}

void SwayBackendTest::excludesNodesWithoutUsefulAppIdentity() {
    m_server.setResponse(
        kGetTree,
        QByteArrayLiteral(
            "{\"id\":1,\"type\":\"root\",\"nodes\":[{\"id\":10,\"type\":\"output\","
            "\"nodes\":[{\"id\":100,\"type\":\"workspace\",\"num\":1,\"output\":\"DP-1\","
            "\"nodes\":["
            "{\"id\":5001,\"type\":\"con\",\"app_id\":\"org.kde.ok\","
            "\"rect\":{\"x\":0,\"y\":0,\"width\":100,\"height\":100},\"name\":\"OK\"},"
            "{\"id\":5002,\"type\":\"con\",\"app_id\":null,"
            "\"rect\":{\"x\":0,\"y\":0,\"width\":100,\"height\":100},\"name\":\"NoId\"},"
            "{\"id\":5003,\"type\":\"con\",\"app_id\":\"\","
            "\"rect\":{\"x\":0,\"y\":0,\"width\":100,\"height\":100},\"name\":\"EmptyId\"},"
            "{\"id\":5004,\"type\":\"con\",\"window\":55,"
            "\"rect\":{\"x\":0,\"y\":0,\"width\":100,\"height\":100},"
            "\"window_properties\":{\"title\":\"NoClass\"}}"
            "]}]}]}"));
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    const BackendResult result = listWindows(backend);
    QCOMPARE(result.status, CapabilityStatus::Supported);
    QCOMPARE(result.windows.size(), 1);
    QCOMPARE(result.windows.first().appId, QStringLiteral("org.kde.ok"));
}

void SwayBackendTest::mapsPidAndKeepsConIdSessionOnly() {
    m_server.setResponse(
        kGetTree,
        QByteArrayLiteral(
            "{\"id\":1,\"type\":\"root\",\"nodes\":[{\"id\":10,\"type\":\"output\","
            "\"nodes\":[{\"id\":100,\"type\":\"workspace\",\"num\":1,\"output\":\"DP-1\","
            "\"nodes\":["
            "{\"id\":6001,\"type\":\"con\",\"pid\":4242,\"app_id\":\"org.kde.pid\","
            "\"rect\":{\"x\":0,\"y\":0,\"width\":100,\"height\":100},\"name\":\"Pid\"},"
            "{\"id\":6002,\"type\":\"con\",\"pid\":0,\"app_id\":\"org.kde.pid0\","
            "\"rect\":{\"x\":0,\"y\":0,\"width\":100,\"height\":100},\"name\":\"Pid0\"},"
            "{\"id\":6003,\"type\":\"con\",\"pid\":-1,\"app_id\":\"org.kde.pidneg\","
            "\"rect\":{\"x\":0,\"y\":0,\"width\":100,\"height\":100},\"name\":\"PidNeg\"},"
            "{\"id\":6004,\"type\":\"con\",\"app_id\":\"org.kde.nopid\","
            "\"rect\":{\"x\":0,\"y\":0,\"width\":100,\"height\":100},\"name\":\"NoPid\"}"
            "]}]}]}"));
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    const BackendResult result = listWindows(backend);
    QCOMPARE(result.status, CapabilityStatus::Supported);
    QCOMPARE(result.windows.size(), 4);

    QCOMPARE(result.windows.at(0).id, QStringLiteral("6001"));
    QCOMPARE(result.windows.at(0).pid, 4242);
    // con_id stays session-only WindowInfo.id; pid is separate field, not identity.
    QVERIFY(result.windows.at(0).appId != result.windows.at(0).id);

    QCOMPARE(result.windows.at(1).pid, -1); // 0 is not a valid user-process pid to trust
    QCOMPARE(result.windows.at(2).pid, -1);
    QCOMPARE(result.windows.at(3).pid, -1);
}

void SwayBackendTest::excludesPartialXwaylandIdentityWithoutB1AppId() {
    m_server.setResponse(
        kGetTree,
        QByteArrayLiteral(
            "{\"id\":1,\"type\":\"root\",\"nodes\":[{\"id\":10,\"type\":\"output\","
            "\"nodes\":[{\"id\":100,\"type\":\"workspace\",\"num\":1,\"output\":\"DP-1\","
            "\"nodes\":["
            "{\"id\":7001,\"type\":\"con\",\"window\":71,"
            "\"rect\":{\"x\":0,\"y\":0,\"width\":100,\"height\":100},"
            "\"window_properties\":{\"instance\":\"Navigator\",\"title\":\"NoClass\"}},"
            "{\"id\":7002,\"type\":\"con\",\"window\":72,"
            "\"rect\":{\"x\":0,\"y\":0,\"width\":100,\"height\":100},"
            "\"window_properties\":{\"class\":\"Firefox\",\"title\":\"ClassOnly\"}},"
            "{\"id\":7003,\"type\":\"con\",\"window\":73,\"app_id\":\"firefox-esr\","
            "\"rect\":{\"x\":0,\"y\":0,\"width\":100,\"height\":100},"
            "\"window_properties\":{\"instance\":\"Navigator\",\"title\":\"InstanceWithAppId\"}}"
            "]}]}]}"));
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    const BackendResult result = listWindows(backend);
    QCOMPARE(result.status, CapabilityStatus::Supported);
    QCOMPARE(result.windows.size(), 2);

    const WindowInfo& classOnly = result.windows.first();
    QCOMPARE(classOnly.id, QStringLiteral("7002"));
    QCOMPARE(classOnly.resourceClass, QStringLiteral("Firefox"));
    QCOMPARE(classOnly.resourceName, QString());
    QCOMPARE(classOnly.appId, QStringLiteral("Firefox"));

    const WindowInfo& instanceWithAppId = result.windows.at(1);
    QCOMPARE(instanceWithAppId.id, QStringLiteral("7003"));
    QCOMPARE(instanceWithAppId.resourceClass, QString());
    QCOMPARE(instanceWithAppId.resourceName, QStringLiteral("Navigator"));
    QCOMPARE(instanceWithAppId.appId, QStringLiteral("firefox-esr"));
}

void SwayBackendTest::mapsOutputsWithProtocolFieldsAndNoInventedSerial() {
    m_server.setResponse(
        kGetOutputs,
        QByteArrayLiteral(
            "[{\"name\":\"DP-1\",\"active\":true,\"make\":\"Dell\",\"model\":\"U2720Q\","
            "\"serial\":\"ABC123\",\"rect\":{\"x\":0,\"y\":0,\"width\":2560,\"height\":1440},"
            "\"scale\":1.5,\"current_workspace\":\"dev\"},"
            "{\"name\":\"HDMI-A-1\",\"active\":false,\"make\":\"\",\"model\":\"\","
            "\"serial\":null,\"rect\":{\"x\":2560,\"y\":0,\"width\":1920,\"height\":1080},"
            "\"scale\":1.0,\"current_workspace\":null}]"));
    m_server.setResponse(
        kGetWorkspaces,
        QByteArrayLiteral("[{\"num\":1,\"name\":\"dev\",\"output\":\"DP-1\",\"visible\":true,"
                          "\"focused\":true}]"));
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    const BackendResult result = listDisplays(backend);
    QCOMPARE(result.status, CapabilityStatus::Supported);
    QCOMPARE(result.displays.size(), 2);

    const DisplayInfo& first = result.displays.first();
    QCOMPARE(first.name, QStringLiteral("DP-1"));
    QVERIFY(first.serialNumber.isEmpty()); // A1: never invented from Sway serial
    QCOMPARE(first.width, 2560);
    QCOMPARE(first.height, 1440);
    QCOMPARE(first.scale, 1.5);
    QCOMPARE(first.desktopCount, 1);

    const DisplayInfo& second = result.displays.at(1);
    QCOMPARE(second.name, QStringLiteral("HDMI-A-1"));
    QVERIFY(second.serialNumber.isEmpty());
}

void SwayBackendTest::rejectsInvalidOutputFields() {
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);

    const QList<QByteArray> invalidOutputs = {
        // scale wrong type / missing / invalid
        QByteArrayLiteral("[{\"name\":\"DP-1\",\"active\":true,\"make\":\"D\",\"model\":\"M\","
                          "\"serial\":\"S\",\"rect\":{\"x\":0,\"y\":0,\"width\":1920,"
                          "\"height\":1080},\"scale\":\"2.0\",\"current_workspace\":\"1\"}]"),
        QByteArrayLiteral("[{\"name\":\"DP-1\",\"active\":true,\"make\":\"D\",\"model\":\"M\","
                          "\"serial\":\"S\",\"rect\":{\"x\":0,\"y\":0,\"width\":1920,"
                          "\"height\":1080},\"current_workspace\":\"1\"}]"),
        QByteArrayLiteral("[{\"name\":\"DP-1\",\"active\":true,\"make\":\"D\",\"model\":\"M\","
                          "\"serial\":\"S\",\"rect\":{\"x\":0,\"y\":0,\"width\":1920,"
                          "\"height\":1080},\"scale\":0,\"current_workspace\":\"1\"}]"),
        QByteArrayLiteral("[{\"name\":\"DP-1\",\"active\":true,\"make\":\"D\",\"model\":\"M\","
                          "\"serial\":\"S\",\"rect\":{\"x\":0,\"y\":0,\"width\":1920,"
                          "\"height\":1080},\"scale\":-1,\"current_workspace\":\"1\"}]"),
        QByteArrayLiteral("[{\"name\":\"DP-1\",\"active\":true,\"make\":\"D\",\"model\":\"M\","
                          "\"serial\":\"S\",\"rect\":{\"x\":0,\"y\":0,\"width\":1920,"
                          "\"height\":1080},\"scale\":NaN,\"current_workspace\":\"1\"}]"),
        // rect wrong type / missing
        QByteArrayLiteral("[{\"name\":\"DP-1\",\"active\":true,\"make\":\"D\",\"model\":\"M\","
                          "\"serial\":\"S\",\"rect\":\"bad\",\"scale\":1.0,"
                          "\"current_workspace\":\"1\"}]"),
        QByteArrayLiteral("[{\"name\":\"DP-1\",\"active\":true,\"make\":\"D\",\"model\":\"M\","
                          "\"serial\":\"S\",\"scale\":1.0,\"current_workspace\":\"1\"}]"),
        // active wrong type
        QByteArrayLiteral("[{\"name\":\"DP-1\",\"active\":\"yes\",\"make\":\"D\",\"model\":\"M\","
                          "\"serial\":\"S\",\"rect\":{\"x\":0,\"y\":0,\"width\":1920,"
                          "\"height\":1080},\"scale\":1.0,\"current_workspace\":\"1\"}]"),
        // make/model wrong type
        QByteArrayLiteral("[{\"name\":\"DP-1\",\"active\":true,\"make\":1,\"model\":\"M\","
                          "\"serial\":\"S\",\"rect\":{\"x\":0,\"y\":0,\"width\":1920,"
                          "\"height\":1080},\"scale\":1.0,\"current_workspace\":\"1\"}]"),
        QByteArrayLiteral("[{\"name\":\"DP-1\",\"active\":true,\"make\":\"D\",\"model\":false,"
                          "\"serial\":\"S\",\"rect\":{\"x\":0,\"y\":0,\"width\":1920,"
                          "\"height\":1080},\"scale\":1.0,\"current_workspace\":\"1\"}]"),
        // current_workspace wrong type / missing
        QByteArrayLiteral("[{\"name\":\"DP-1\",\"active\":true,\"make\":\"D\",\"model\":\"M\","
                          "\"serial\":\"S\",\"rect\":{\"x\":0,\"y\":0,\"width\":1920,"
                          "\"height\":1080},\"scale\":1.0,\"current_workspace\":1}]"),
        QByteArrayLiteral("[{\"name\":\"DP-1\",\"active\":true,\"make\":\"D\",\"model\":\"M\","
                          "\"serial\":\"S\",\"rect\":{\"x\":0,\"y\":0,\"width\":1920,"
                          "\"height\":1080},\"scale\":1.0}]"),
    };

    for (const QByteArray& invalid : invalidOutputs) {
        m_server.setResponse(kGetOutputs, invalid);
        const BackendResult result = listDisplays(backend);
        QCOMPARE(result.status, CapabilityStatus::Failed);
        QVERIFY(result.displays.isEmpty());
        QVERIFY2(!result.message.isEmpty(), invalid.constData());
    }
}

void SwayBackendTest::countsWorkspacesStrictlyPerOutput() {
    m_server.setResponse(
        kGetOutputs,
        QByteArrayLiteral(
            "[{\"name\":\"DP-1\",\"active\":true,\"make\":\"D\",\"model\":\"M\",\"serial\":\"S\","
            "\"rect\":{\"x\":0,\"y\":0,\"width\":1920,\"height\":1080},\"scale\":1.0,"
            "\"current_workspace\":\"1\"},"
            "{\"name\":\"HDMI-A-1\",\"active\":true,\"make\":\"D\",\"model\":\"M\",\"serial\":"
            "\"S\","
            "\"rect\":{\"x\":1920,\"y\":0,\"width\":1280,\"height\":720},\"scale\":1.0,"
            "\"current_workspace\":\"2\"}]"));
    m_server.setResponse(
        kGetWorkspaces,
        QByteArrayLiteral(
            "[{\"num\":1,\"name\":\"1\",\"output\":\"DP-1\",\"visible\":true,\"focused\":true},"
            "{\"num\":2,\"name\":\"2\",\"output\":\"HDMI-A-1\",\"visible\":true,\"focused\":false},"
            "{\"num\":3,\"name\":\"3\",\"output\":\"DP-1\",\"visible\":false,\"focused\":false},"
            "{\"num\":-1,\"name\":\"__i3_scratch\",\"output\":\"DP-1\",\"visible\":false,"
            "\"focused\":false}]"));
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);
    const BackendResult result = listDisplays(backend);
    QCOMPARE(result.status, CapabilityStatus::Supported);
    QCOMPARE(result.displays.size(), 2);
    QCOMPARE(result.displays.first().desktopCount, 3); // includes scratch on DP-1
    QCOMPARE(result.displays.at(1).desktopCount, 1);
}

void SwayBackendTest::rejectsInvalidWorkspaceFields() {
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);

    const QList<QByteArray> invalidWorkspaces = {
        QByteArrayLiteral("[{\"num\":\"1\",\"name\":\"1\",\"output\":\"DP-1\",\"visible\":true,"
                          "\"focused\":true}]"),
        QByteArrayLiteral("[{\"name\":\"1\",\"output\":\"DP-1\",\"visible\":true,"
                          "\"focused\":true}]"),
        QByteArrayLiteral("[{\"num\":1,\"name\":1,\"output\":\"DP-1\",\"visible\":true,"
                          "\"focused\":true}]"),
        QByteArrayLiteral("[{\"num\":1,\"output\":\"DP-1\",\"visible\":true,\"focused\":true}]"),
        QByteArrayLiteral("[{\"num\":1,\"name\":\"1\",\"output\":\"DP-1\",\"visible\":\"true\","
                          "\"focused\":true}]"),
        QByteArrayLiteral("[{\"num\":1,\"name\":\"1\",\"output\":\"DP-1\",\"visible\":true,"
                          "\"focused\":1}]"),
        QByteArrayLiteral("[{\"num\":1.5,\"name\":\"1\",\"output\":\"DP-1\",\"visible\":true,"
                          "\"focused\":true}]"),
    };

    for (const QByteArray& invalid : invalidWorkspaces) {
        m_server.setResponse(kGetWorkspaces, invalid);
        const BackendResult result = listDisplays(backend);
        QCOMPARE(result.status, CapabilityStatus::Failed);
        QVERIFY(result.displays.isEmpty());
        QVERIFY2(!result.message.isEmpty(), invalid.constData());
    }
}

void SwayBackendTest::handlesUnexpectedOutputAndWorkspaceValuesWithoutCrash() {
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);

    // Malformed/unexpected types in required fields fail closed deterministically; no crash.
    m_server.setResponse(
        kGetOutputs,
        QByteArrayLiteral(
            "[{\"name\":\"DP-1\",\"active\":true,\"make\":\"D\",\"model\":\"M\",\"serial\":12345,"
            "\"rect\":{\"x\":0,\"y\":0,\"width\":1920,\"height\":1080,\"extra\":\"ignored\"},"
            "\"scale\":1.0,\"current_workspace\":\"1\",\"unknown_field\":[1,2,3],"
            "\"modes\":null}]"));
    m_server.setResponse(
        kGetWorkspaces,
        QByteArrayLiteral(
            "[{\"num\":1,\"name\":\"1\",\"output\":\"DP-1\",\"visible\":true,\"focused\":false,"
            "\"urgent\":false,\"representation\":\"H[]\",\"extra\":{}}]"));
    BackendResult result = listDisplays(backend);
    QCOMPARE(result.status, CapabilityStatus::Failed);
    QVERIFY(result.displays.isEmpty());
    QVERIFY(!result.message.isEmpty());

    // Unexpected top-level/value shapes in items should fail cleanly, not crash.
    m_server.setResponse(kGetOutputs, QByteArrayLiteral("[null]"));
    result = listDisplays(backend);
    QCOMPARE(result.status, CapabilityStatus::Failed);

    m_server.setResponse(kGetWorkspaces, QByteArrayLiteral("[null]"));
    m_server.setResponse(kGetOutputs, QByteArray(kOutputs));
    result = listDisplays(backend);
    QCOMPARE(result.status, CapabilityStatus::Failed);
}

void SwayBackendTest::runCommandFramingAndResponseValidation() {
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);

    QString error;
    const auto payload =
        SwayCommandBuilder::moveAbsolutePosition(QStringLiteral("1000"), 10, 20, &error);
    QVERIFY2(payload.has_value(), qPrintable(error));

    m_server.setResponse(kRunCommand, QByteArrayLiteral("[{\"success\":true}]"));
    const CommandResult ok = runCommand(backend, *payload);
    QVERIFY2(ok.ok, qPrintable(ok.error));
    QCOMPARE(m_server.requestCount(kRunCommand), 1);
    QCOMPARE(m_server.lastPayload(kRunCommand), *payload);

    m_server.setResponse(kRunCommand,
                         QByteArrayLiteral("[{\"success\":false,\"error\":\"Invalid command\"}]"));
    const CommandResult failed = runCommand(backend, *payload);
    QVERIFY(!failed.ok);
    QVERIFY(!failed.error.isEmpty());

    m_server.setResponse(kRunCommand, QByteArrayLiteral("not json"));
    const CommandResult malformed = runCommand(backend, *payload);
    QVERIFY(!malformed.ok);

    m_server.setResponse(kRunCommand, QByteArrayLiteral("{\"success\":true}"));
    const CommandResult wrongShape = runCommand(backend, *payload);
    QVERIFY(!wrongShape.ok);

    m_server.setResponse(kRunCommand, QByteArrayLiteral("[{\"ok\":true}]"));
    const CommandResult missingSuccess = runCommand(backend, *payload);
    QVERIFY(!missingSuccess.ok);

    m_server.setResponse(kRunCommand, QByteArrayLiteral("[]"));
    const CommandResult emptyArray = runCommand(backend, *payload);
    QVERIFY(!emptyArray.ok);
}

void SwayBackendTest::runCommandRejectsInvalidConId() {
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);

    const QStringList invalidIds = {
        QString(),
        QStringLiteral(""),
        QStringLiteral("abc"),
        QStringLiteral("-1"),
        QStringLiteral("0"),
        QStringLiteral("1.5"),
        QStringLiteral("1; exit"),
        QStringLiteral("1000\"; nop"),
        QStringLiteral("100000000000000000000"),
    };

    for (const QString& id : invalidIds) {
        QString error;
        const auto cmd = SwayCommandBuilder::moveAbsolutePosition(id, 0, 0, &error);
        QVERIFY2(!cmd.has_value(),
                 qPrintable(QStringLiteral("con_id should be rejected: %1").arg(id)));
        QVERIFY(!error.isEmpty());
    }
    QCOMPARE(m_server.requestCount(kRunCommand), 0);
}

void SwayBackendTest::runCommandRejectsInvalidNames() {
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);

    const QStringList invalidNames = {
        QString(),
        QStringLiteral("bad;name"),
        QStringLiteral("bad\"name"),
        QStringLiteral("bad'name"),
        QStringLiteral("bad\nname"),
        QStringLiteral("bad\rname"),
        QStringLiteral("bad\tname"),
        QStringLiteral("bad`name"),
        QString::fromLatin1("bad\x01name"),
        QStringLiteral(".."),
        QStringLiteral("bad/name"),
    };

    for (const QString& name : invalidNames) {
        QString outputError;
        const auto outputCmd =
            SwayCommandBuilder::moveContainerToOutput(QStringLiteral("1000"), name, &outputError);
        QVERIFY2(!outputCmd.has_value(),
                 qPrintable(QStringLiteral("output should be rejected: %1").arg(name)));
        QVERIFY(!outputError.isEmpty());

        QString wsError;
        const auto wsCmd =
            SwayCommandBuilder::moveContainerToWorkspace(QStringLiteral("1000"), name, &wsError);
        QVERIFY2(!wsCmd.has_value(),
                 qPrintable(QStringLiteral("workspace should be rejected: %1").arg(name)));
        QVERIFY(!wsError.isEmpty());
    }
    QCOMPARE(m_server.requestCount(kRunCommand), 0);
}

void SwayBackendTest::runCommandRejectsInvalidGeometry() {
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);

    struct MoveCase {
        int x;
        int y;
    };
    const QList<MoveCase> invalidMoves = {
        {-1000001, 0},
        {0, -1000001},
        {1000001, 0},
        {0, 1000001},
    };
    for (const MoveCase& c : invalidMoves) {
        QString error;
        const auto cmd =
            SwayCommandBuilder::moveAbsolutePosition(QStringLiteral("1000"), c.x, c.y, &error);
        QVERIFY2(!cmd.has_value(), "invalid move position should be rejected");
        QVERIFY(!error.isEmpty());
    }

    struct ResizeCase {
        int w;
        int h;
    };
    const QList<ResizeCase> invalidResizes = {
        {0, 100}, {100, 0}, {-1, 100}, {100, -1}, {1000001, 100}, {100, 1000001},
    };
    for (const ResizeCase& c : invalidResizes) {
        QString error;
        const auto cmd = SwayCommandBuilder::resizeSetPx(QStringLiteral("1000"), c.w, c.h, &error);
        QVERIFY2(!cmd.has_value(), "invalid resize geometry should be rejected");
        QVERIFY(!error.isEmpty());
    }

    // Caller boundary: NaN/Inf/fractional/out-of-range doubles must be converted via
    // geometryIntFromDouble before calling int-typed builder methods.
    QString convError;
    QVERIFY(!SwayCommandBuilder::geometryIntFromDouble(std::numeric_limits<double>::quiet_NaN(),
                                                       -1000000, 1000000, &convError)
                 .has_value());
    QVERIFY(!convError.isEmpty());
    QVERIFY(!SwayCommandBuilder::geometryIntFromDouble(std::numeric_limits<double>::infinity(), 1,
                                                       1000000, &convError)
                 .has_value());
    QVERIFY(!SwayCommandBuilder::geometryIntFromDouble(-std::numeric_limits<double>::infinity(), 1,
                                                       1000000, &convError)
                 .has_value());
    QVERIFY(!SwayCommandBuilder::geometryIntFromDouble(1000001.0, -1000000, 1000000, &convError)
                 .has_value());
    QVERIFY(!SwayCommandBuilder::geometryIntFromDouble(0.0, 1, 1000000, &convError).has_value());
    const auto rounded =
        SwayCommandBuilder::geometryIntFromDouble(10.6, -1000000, 1000000, &convError);
    QVERIFY(rounded.has_value());
    QCOMPARE(*rounded, 11);
    const auto roundedNeg =
        SwayCommandBuilder::geometryIntFromDouble(-1.2, -1000000, 1000000, &convError);
    QVERIFY(roundedNeg.has_value());
    QCOMPARE(*roundedNeg, -1);
    QCOMPARE(m_server.requestCount(kRunCommand), 0);
}

void SwayBackendTest::runCommandBuilderProducesConfirmedSyntax() {
    QString error;
    const auto move =
        SwayCommandBuilder::moveAbsolutePosition(QStringLiteral("42"), -10, 20, &error);
    QVERIFY2(move.has_value(), qPrintable(error));
    QCOMPARE(*move, QByteArrayLiteral("[con_id=42] move absolute position -10 px 20 px"));

    const auto resize = SwayCommandBuilder::resizeSetPx(QStringLiteral("42"), 800, 600, &error);
    QVERIFY2(resize.has_value(), qPrintable(error));
    QCOMPARE(*resize, QByteArrayLiteral("[con_id=42] resize set width 800 px height 600 px"));

    const auto toOutput = SwayCommandBuilder::moveContainerToOutput(QStringLiteral("42"),
                                                                    QStringLiteral("DP-1"), &error);
    QVERIFY2(toOutput.has_value(), qPrintable(error));
    QCOMPARE(*toOutput, QByteArrayLiteral("[con_id=42] move container to output DP-1"));

    const auto toWs = SwayCommandBuilder::moveContainerToWorkspace(QStringLiteral("42"),
                                                                   QStringLiteral("3"), &error);
    QVERIFY2(toWs.has_value(), qPrintable(error));
    QCOMPARE(*toWs, QByteArrayLiteral("[con_id=42] move container to workspace 3"));
}

void SwayBackendTest::runCommandRejectsNamesAbsentFromInventory() {
    SwayBackend backend;
    QCOMPARE(initialize(backend), CapabilityStatus::Supported);

    const QSet<QString> knownOutputs{QStringLiteral("DP-1"), QStringLiteral("HDMI-A-1")};
    const QSet<QString> knownWorkspaces{QStringLiteral("1"), QStringLiteral("2")};

    QString outputError;
    const auto outputCmd = SwayCommandBuilder::moveContainerToOutput(
        QStringLiteral("1000"), QStringLiteral("HDMI-A-2"), knownOutputs, &outputError);
    QVERIFY(!outputCmd.has_value());
    QVERIFY(!outputError.isEmpty());

    QString wsError;
    const auto wsCmd = SwayCommandBuilder::moveContainerToWorkspace(
        QStringLiteral("1000"), QStringLiteral("9"), knownWorkspaces, &wsError);
    QVERIFY(!wsCmd.has_value());
    QVERIFY(!wsError.isEmpty());

    // Format-only builder does not prove existence; inventory-checked overload must fail closed.
    QString formatError;
    const auto formatOnly = SwayCommandBuilder::moveContainerToOutput(
        QStringLiteral("1000"), QStringLiteral("HDMI-A-2"), &formatError);
    QVERIFY2(formatOnly.has_value(), qPrintable(formatError));

    QCOMPARE(m_server.requestCount(kRunCommand), 0);
}

QTEST_MAIN(SwayBackendTest)

#include "tst_sway_backend.moc"
