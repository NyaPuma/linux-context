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
#include <utility>

namespace {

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
        m_silent.clear();
        m_counts.clear();
    }
    [[nodiscard]] int requestCount(quint32 type) const {
        return m_counts.value(type, 0);
    }

    void respond(FakeConnection* connection, quint32 type) {
        m_counts.insert(type, requestCount(type) + 1);
        if (m_silent.contains(type)) {
            return;
        }
        if (m_rawResponses.contains(type)) {
            connection->send(m_rawResponses.value(type));
            return;
        }
        const QByteArray payload = m_responses.value(
            type, QByteArrayLiteral("{\"success\":false,\"error\":\"resposta ausente\"}"));
        connection->send(frame(type, payload));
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
    QSet<quint32> m_silent;
    QHash<quint32, int> m_counts;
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
        m_buffer.remove(0, 14 + static_cast<qsizetype>(length));
        m_server->respond(this, type);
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
  {"name":"DP-1","serial":"ABC123","rect":{"x":0,"y":0,"width":1920,"height":1080},"scale":2.0},
  {"name":"HDMI-A-1","serial":"DEF456","rect":{"x":1920,"y":0,"width":1280,"height":720},"scale":1.0}
])";
const QByteArray kWorkspaces = R"([
  {"id":100,"num":1,"name":"1","output":"DP-1"},
  {"id":101,"num":2,"name":"2","output":"HDMI-A-1"},
  {"id":102,"num":3,"name":"3","output":"DP-1"}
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
    void rejectsOversizedPayload();
    void rejectsFractionalOrUnsafeGeometry();

  private:
    CapabilityStatus initialize(SwayBackend& backend);
    BackendResult listWindows(SwayBackend& backend);
    BackendResult listDisplays(SwayBackend& backend);
    BackendResult capture(SwayBackend& backend);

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

    m_server.setResponse(kGetOutputs, QByteArrayLiteral("[{\"name\":\"DP-1\"},7]"));
    result = listDisplays(backend);
    QCOMPARE(result.status, CapabilityStatus::Failed);
    QVERIFY(result.message.contains(QStringLiteral("output")));

    m_server.setResponse(kGetOutputs, QByteArrayLiteral("[{\"name\":7}]"));
    result = listDisplays(backend);
    QCOMPARE(result.status, CapabilityStatus::Failed);
    QVERIFY(result.message.contains(QStringLiteral("nome")));

    for (const QByteArray& invalid : {
             QByteArrayLiteral(
                 "[{\"name\":\"DP-1\",\"rect\":{\"x\":0,\"y\":0,\"width\":0,\"height\":1080}}]"),
             QByteArrayLiteral(
                 "[{\"name\":\"DP-1\",\"rect\":{\"x\":0,\"y\":0,\"width\":-1,\"height\":1080}}]"),
             QByteArrayLiteral("[{\"name\":\"DP-1\",\"rect\":{\"x\":0,\"y\":0,\"width\":\"1920\","
                               "\"height\":1080}}]"),
             QByteArrayLiteral("[{\"name\":\"DP-1\",\"rect\":{\"x\":0,\"y\":0,\"width\":2000000,"
                               "\"height\":1080}}]"),
             QByteArrayLiteral("[{\"name\":\"DP-1\",\"rect\":{\"x\":0,\"y\":0,\"height\":1080}}]"),
         }) {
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
            "[{\"name\":\"DP-1\",\"rect\":{\"x\":0,\"y\":0,\"width\":1e309,\"height\":1080}}]"));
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
         {QByteArrayLiteral("[{\"num\":1}]"), QByteArrayLiteral("[{\"output\":\"\"}]"),
          QByteArrayLiteral("[{\"output\":7}]")}) {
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
         {QByteArrayLiteral("2000001"), QByteArrayLiteral("-2"), QByteArrayLiteral("1e309")}) {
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
    QVERIFY2(!captured.message.isEmpty(),
             "sem prova de captura/restauro, a mensagem explica o motivo");

    BackendResult restored;
    bool done = false;
    backend.restoreLayout({}, [&restored, &done](BackendResult value) {
        restored = std::move(value);
        done = true;
    });
    waitFor(done);
    QCOMPARE(restored.status, CapabilityStatus::Unsupported);
    QVERIFY(!restored.message.isEmpty());
    QCOMPARE(m_server.requestCount(kGetTree), 2);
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

QTEST_MAIN(SwayBackendTest)

#include "tst_sway_backend.moc"
