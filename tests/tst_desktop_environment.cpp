#include "domain/ports/window_manager_backend.h"
#include "infrastructure/compositor_backends.h"
#include "infrastructure/desktop_environment.h"
#include "infrastructure/gnome/gnome_backend.h"

#include <QByteArray>
#include <QMap>
#include <QSet>
#include <QString>
#include <QtTest>

namespace {

constexpr const char* kVariables[] = {"XDG_CURRENT_DESKTOP", "XDG_SESSION_TYPE", "WAYLAND_DISPLAY",
                                      "HYPRLAND_INSTANCE_SIGNATURE", "SWAYSOCK"};

void setVariable(const char* name, const QString& value) {
    qputenv(name, value.toUtf8());
}

void verifyUnsupported(const BackendResult& result) {
    QCOMPARE(int(result.status), int(CapabilityStatus::Unsupported));
    QVERIFY2(result.message.contains(QStringLiteral("extensão do Shell")),
             qPrintable(result.message));
    QVERIFY2(result.message.contains(QStringLiteral("prova de conceito")),
             qPrintable(result.message));
    QVERIFY(result.windows.isEmpty());
    QVERIFY(result.displays.isEmpty());
}

} // namespace

class DesktopEnvironmentTest final : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void init();
    void cleanup();

    void detectsPlasmaWayland();
    void detectsPlasmaX11();
    void plasmaX11IgnoresStrayWaylandDisplay();
    void detectsGnomeWayland();
    void gnomeX11WithStrayWaylandDisplayIsNotValidated();
    void detectsSwayFromSocket();
    void detectsSwayFromDesktopName();
    void detectsHyprlandFromSignature();
    void detectsHyprlandFromDesktopName();
    void compositorSignalsTakePrecedence();
    void unknownWithoutUsableSignals();
    void plasmaWaylandHasTheValidatedCapabilities();
    void unprovenCompositorsHaveNoCapabilities();
    void gnomeBackendIsExplicitlyUnsupported();

  private:
    QMap<QByteArray, QByteArray> m_saved;
};

void DesktopEnvironmentTest::init() {
    m_saved.clear();
    for (const char* name : kVariables) {
        const QByteArray value = qgetenv(name);
        if (!value.isNull()) {
            m_saved.insert(name, value);
        }
        qunsetenv(name);
    }
}

void DesktopEnvironmentTest::cleanup() {
    for (const char* name : kVariables) {
        qunsetenv(name);
        if (m_saved.contains(name)) {
            qputenv(name, m_saved.value(name));
        }
    }
    m_saved.clear();
}

void DesktopEnvironmentTest::detectsPlasmaWayland() {
    setVariable("XDG_CURRENT_DESKTOP", QStringLiteral("KDE"));
    setVariable("XDG_SESSION_TYPE", QStringLiteral("wayland"));
    setVariable("WAYLAND_DISPLAY", QStringLiteral("wayland-0"));
    QCOMPARE(int(DesktopEnvironment::detect()), int(Compositor::PlasmaWayland));

    setVariable("XDG_CURRENT_DESKTOP", QStringLiteral("ubuntu:KDE"));
    QCOMPARE(int(DesktopEnvironment::detect()), int(Compositor::PlasmaWayland));
}

void DesktopEnvironmentTest::detectsPlasmaX11() {
    setVariable("XDG_CURRENT_DESKTOP", QStringLiteral("KDE"));
    setVariable("XDG_SESSION_TYPE", QStringLiteral("x11"));
    QCOMPARE(int(DesktopEnvironment::detect()), int(Compositor::PlasmaX11));
}

void DesktopEnvironmentTest::plasmaX11IgnoresStrayWaylandDisplay() {
    setVariable("XDG_CURRENT_DESKTOP", QStringLiteral("ubuntu:KDE"));
    setVariable("XDG_SESSION_TYPE", QStringLiteral("x11"));
    setVariable("WAYLAND_DISPLAY", QStringLiteral("wayland-0"));
    const Compositor compositor = DesktopEnvironment::detect();
    QCOMPARE(int(compositor), int(Compositor::PlasmaX11));
    QVERIFY(CompositorBackends::capabilities(compositor).isEmpty());
}

void DesktopEnvironmentTest::detectsGnomeWayland() {
    setVariable("XDG_CURRENT_DESKTOP", QStringLiteral("ubuntu:GNOME"));
    setVariable("XDG_SESSION_TYPE", QStringLiteral("wayland"));
    setVariable("WAYLAND_DISPLAY", QStringLiteral("wayland-0"));
    QCOMPARE(int(DesktopEnvironment::detect()), int(Compositor::GnomeWayland));
}

void DesktopEnvironmentTest::gnomeX11WithStrayWaylandDisplayIsNotValidated() {
    setVariable("XDG_CURRENT_DESKTOP", QStringLiteral("GNOME"));
    setVariable("XDG_SESSION_TYPE", QStringLiteral("x11"));
    setVariable("WAYLAND_DISPLAY", QStringLiteral("wayland-0"));
    const Compositor compositor = DesktopEnvironment::detect();
    QCOMPARE(int(compositor), int(Compositor::Unknown));
    QVERIFY(CompositorBackends::capabilities(compositor).isEmpty());
}

void DesktopEnvironmentTest::detectsSwayFromSocket() {
    setVariable("XDG_SESSION_TYPE", QStringLiteral("wayland"));
    setVariable("SWAYSOCK", QStringLiteral("/run/user/1000/sway-ipc.sock"));
    QCOMPARE(int(DesktopEnvironment::detect()), int(Compositor::Sway));
}

void DesktopEnvironmentTest::detectsSwayFromDesktopName() {
    setVariable("XDG_CURRENT_DESKTOP", QStringLiteral("sway"));
    setVariable("XDG_SESSION_TYPE", QStringLiteral("wayland"));
    setVariable("WAYLAND_DISPLAY", QStringLiteral("wayland-0"));
    QCOMPARE(int(DesktopEnvironment::detect()), int(Compositor::Sway));
}

void DesktopEnvironmentTest::detectsHyprlandFromSignature() {
    setVariable("XDG_SESSION_TYPE", QStringLiteral("wayland"));
    setVariable("HYPRLAND_INSTANCE_SIGNATURE", QStringLiteral("abc_123"));
    QCOMPARE(int(DesktopEnvironment::detect()), int(Compositor::Hyprland));
}

void DesktopEnvironmentTest::detectsHyprlandFromDesktopName() {
    setVariable("XDG_CURRENT_DESKTOP", QStringLiteral("Hyprland"));
    setVariable("WAYLAND_DISPLAY", QStringLiteral("wayland-0"));
    QCOMPARE(int(DesktopEnvironment::detect()), int(Compositor::Hyprland));
}

void DesktopEnvironmentTest::compositorSignalsTakePrecedence() {
    setVariable("XDG_CURRENT_DESKTOP", QStringLiteral("KDE"));
    setVariable("XDG_SESSION_TYPE", QStringLiteral("wayland"));
    setVariable("WAYLAND_DISPLAY", QStringLiteral("wayland-0"));
    setVariable("HYPRLAND_INSTANCE_SIGNATURE", QStringLiteral("abc_123"));
    QCOMPARE(int(DesktopEnvironment::detect()), int(Compositor::Hyprland));

    qunsetenv("HYPRLAND_INSTANCE_SIGNATURE");
    setVariable("SWAYSOCK", QStringLiteral("/run/user/1000/sway-ipc.sock"));
    QCOMPARE(int(DesktopEnvironment::detect()), int(Compositor::Sway));

    qunsetenv("SWAYSOCK");
    setVariable("XDG_CURRENT_DESKTOP", QStringLiteral("GNOME:Hyprland"));
    QCOMPARE(int(DesktopEnvironment::detect()), int(Compositor::Hyprland));
}

void DesktopEnvironmentTest::unknownWithoutUsableSignals() {
    QCOMPARE(int(DesktopEnvironment::detect()), int(Compositor::Unknown));

    setVariable("WAYLAND_DISPLAY", QStringLiteral("wayland-0"));
    QCOMPARE(int(DesktopEnvironment::detect()), int(Compositor::Unknown));

    qunsetenv("WAYLAND_DISPLAY");
    setVariable("XDG_CURRENT_DESKTOP", QStringLiteral("KDE"));
    QCOMPARE(int(DesktopEnvironment::detect()), int(Compositor::Unknown));

    setVariable("XDG_CURRENT_DESKTOP", QStringLiteral("GNOME"));
    setVariable("XDG_SESSION_TYPE", QStringLiteral("x11"));
    QCOMPARE(int(DesktopEnvironment::detect()), int(Compositor::Unknown));
}

void DesktopEnvironmentTest::plasmaWaylandHasTheValidatedCapabilities() {
    const QSet<Capability> capabilities =
        CompositorBackends::capabilities(Compositor::PlasmaWayland);
    QCOMPARE(capabilities.size(), 5);
    QVERIFY(capabilities.contains(Capability::EnumerateWindows));
    QVERIFY(capabilities.contains(Capability::MoveResizeWindows));
    QVERIFY(capabilities.contains(Capability::SwitchVirtualDesktop));
    QVERIFY(capabilities.contains(Capability::MoveWindowBetweenDesktops));
    QVERIFY(capabilities.contains(Capability::IdentifyDisplays));
}

void DesktopEnvironmentTest::unprovenCompositorsHaveNoCapabilities() {
    // Mesmo com os adaptadores Sway/Hyprland presentes, a matriz global não os activa.
    for (Compositor compositor : {Compositor::PlasmaX11, Compositor::GnomeWayland, Compositor::Sway,
                                  Compositor::Hyprland, Compositor::Unknown}) {
        QVERIFY2(CompositorBackends::capabilities(compositor).isEmpty(),
                 "sem prova de conceito, nenhuma capacidade de janela pode ser anunciada");
    }
}

void DesktopEnvironmentTest::gnomeBackendIsExplicitlyUnsupported() {
    GnomeBackend backend;
    QCOMPARE(backend.backendId(), QStringLiteral("gnome-unsupported"));
    QVERIFY(backend.backendVersion().isEmpty());
    QVERIFY(backend.capabilities().isEmpty());

    CapabilityStatus initStatus = CapabilityStatus::Supported;
    QString initError;
    backend.initialize([&](CapabilityStatus status) {
        initStatus = status;
        initError = backend.lastError();
    });
    QCOMPARE(int(initStatus), int(CapabilityStatus::Unsupported));
    QVERIFY2(initError.contains(QStringLiteral("extensão do Shell")), qPrintable(initError));

    bool called = false;
    const auto check = [&](const BackendResult& result) {
        called = true;
        verifyUnsupported(result);
    };
    backend.listWindows(check);
    QVERIFY(called);
    called = false;
    backend.listDisplays(check);
    QVERIFY(called);
    called = false;
    backend.captureLayout(check);
    QVERIFY(called);
    called = false;
    const WindowLayout layout;
    backend.restoreLayout(layout, check);
    QVERIFY(called);
}

QTEST_MAIN(DesktopEnvironmentTest)

#include "tst_desktop_environment.moc"
