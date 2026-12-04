#include "infrastructure/compositor_backends.h"
#include "infrastructure/hyprland/hyprland_backend.h"

#include <QByteArray>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QTemporaryDir>
#include <QtTest>

namespace {

class FakeHyprConnection final : public QObject {
  public:
    FakeHyprConnection(QLocalSocket* socket, QObject* parent = nullptr)
        : QObject(parent), m_socket(socket) {
        connect(m_socket, &QLocalSocket::readyRead, this, &FakeHyprConnection::onReadyRead);
        connect(m_socket, &QLocalSocket::disconnected, this, &QObject::deleteLater);
    }

  private:
    void onReadyRead() {
        m_buffer.append(m_socket->readAll());
        if (m_answered || m_buffer.isEmpty()) {
            return;
        }
        m_answered = true;
        const QString command = QString::fromUtf8(m_buffer.trimmed());
        QByteArray payload = QByteArrayLiteral("{}");
        if (command == QStringLiteral("j/version")) {
            payload = QJsonDocument(QJsonObject{{QStringLiteral("tag"), QStringLiteral("v0.58.0")},
                                                {QStringLiteral("major"), 0},
                                                {QStringLiteral("minor"), 58},
                                                {QStringLiteral("patch"), 0}})
                          .toJson(QJsonDocument::Compact);
        } else if (command == QStringLiteral("j/clients")) {
            payload = QJsonDocument(QJsonArray{}).toJson(QJsonDocument::Compact);
        } else if (command == QStringLiteral("j/monitors")) {
            payload = QJsonDocument(QJsonArray{}).toJson(QJsonDocument::Compact);
        }
        m_socket->write(payload);
        m_socket->flush();
        m_socket->disconnectFromServer();
    }

    QLocalSocket* m_socket = nullptr;
    QByteArray m_buffer;
    bool m_answered = false;
};

class FakeHyprServer final : public QObject {
  public:
    bool listen(const QString& path) {
        QLocalServer::removeServer(path);
        connect(&m_server, &QLocalServer::newConnection, this, &FakeHyprServer::onNewConnection);
        return m_server.listen(path);
    }

    void close() {
        m_server.close();
    }

  private:
    void onNewConnection() {
        while (QLocalSocket* socket = m_server.nextPendingConnection()) {
            new FakeHyprConnection(socket, this);
        }
    }

    QLocalServer m_server;
};

} // namespace

class CompositorBackendsTest final : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void announcedCapabilitiesFollowA1Policy();
    void hyprlandCapabilitiesRemainEmpty();
    void hyprlandReportsAllCapsButNoCapabilityIsAnnounced();
};

void CompositorBackendsTest::announcedCapabilitiesFollowA1Policy() {
    const QSet<Capability> plasma = CompositorBackends::capabilities(Compositor::PlasmaWayland);
    QCOMPARE(plasma.size(), 5);
    QVERIFY(plasma.contains(Capability::EnumerateWindows));
    QVERIFY(plasma.contains(Capability::MoveResizeWindows));
    QVERIFY(plasma.contains(Capability::SwitchVirtualDesktop));
    QVERIFY(plasma.contains(Capability::MoveWindowBetweenDesktops));
    QVERIFY(plasma.contains(Capability::IdentifyDisplays));

    // Conservative A1: Sway without a real validated POC in this environment announces no capabilities.
    QVERIFY(CompositorBackends::capabilities(Compositor::Sway).isEmpty());

    for (Compositor compositor : {Compositor::PlasmaX11, Compositor::GnomeWayland,
                                  Compositor::Hyprland, Compositor::Unknown}) {
        QVERIFY2(CompositorBackends::capabilities(compositor).isEmpty(),
                 "compositor without validated backend must not announce capabilities");
    }
}

void CompositorBackendsTest::hyprlandCapabilitiesRemainEmpty() {
    // A1: Hyprland keeps no announced capabilities in production. Detection, init and fake IPC
    // never promote capabilities.
    QVERIFY(CompositorBackends::capabilities(Compositor::Hyprland).isEmpty());
}

void CompositorBackendsTest::hyprlandReportsAllCapsButNoCapabilityIsAnnounced() {
    QTemporaryDir runtimeDir;
    QVERIFY(runtimeDir.isValid());
    const QString previousRuntime = qEnvironmentVariable("XDG_RUNTIME_DIR");
    const QString previousSignature = qEnvironmentVariable("HYPRLAND_INSTANCE_SIGNATURE");
    qputenv("XDG_RUNTIME_DIR", runtimeDir.path().toLocal8Bit());
    qputenv("HYPRLAND_INSTANCE_SIGNATURE", QByteArrayLiteral("phase15-a1-fake"));

    const QString socketDir = runtimeDir.path() + QStringLiteral("/hypr/phase15-a1-fake");
    QVERIFY(QDir().mkpath(socketDir));
    FakeHyprServer server;
    QVERIFY(server.listen(socketDir + QStringLiteral("/.socket.sock")));

    HyprlandBackend backend;
    bool done = false;
    CapabilityStatus initStatus = CapabilityStatus::Unavailable;
    backend.initialize([&](CapabilityStatus status) {
        initStatus = status;
        done = true;
    });
    QTRY_VERIFY(done);
    QVERIFY2(initStatus == CapabilityStatus::Supported,
             qPrintable(QStringLiteral("initialization failed: %1").arg(backend.lastError())));

    // The backend may report internal read capabilities, but the A1 policy of
    // CompositorBackends keeps Hyprland empty: fake IPC does not promote announced capabilities.
    QVERIFY(backend.capabilities().contains(Capability::EnumerateWindows));
    QVERIFY(backend.capabilities().contains(Capability::IdentifyDisplays));
    QVERIFY(CompositorBackends::capabilities(Compositor::Hyprland).isEmpty());

    server.close();
    if (previousRuntime.isEmpty()) {
        qunsetenv("XDG_RUNTIME_DIR");
    } else {
        qputenv("XDG_RUNTIME_DIR", previousRuntime.toLocal8Bit());
    }
    if (previousSignature.isEmpty()) {
        qunsetenv("HYPRLAND_INSTANCE_SIGNATURE");
    } else {
        qputenv("HYPRLAND_INSTANCE_SIGNATURE", previousSignature.toLocal8Bit());
    }
}

QTEST_MAIN(CompositorBackendsTest)

#include "tst_compositor_backends.moc"
