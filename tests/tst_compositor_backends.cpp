#include "infrastructure/compositor_backends.h"

#include <QtTest>

class CompositorBackendsTest final : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void announcedCapabilitiesFollowA1Policy();
};

void CompositorBackendsTest::announcedCapabilitiesFollowA1Policy() {
    const QSet<Capability> plasma = CompositorBackends::capabilities(Compositor::PlasmaWayland);
    QCOMPARE(plasma.size(), 5);
    QVERIFY(plasma.contains(Capability::EnumerateWindows));
    QVERIFY(plasma.contains(Capability::MoveResizeWindows));
    QVERIFY(plasma.contains(Capability::SwitchVirtualDesktop));
    QVERIFY(plasma.contains(Capability::MoveWindowBetweenDesktops));
    QVERIFY(plasma.contains(Capability::IdentifyDisplays));

    // A1 conservador: Sway sem POC real validado neste ambiente não anuncia capacidades.
    QVERIFY(CompositorBackends::capabilities(Compositor::Sway).isEmpty());

    for (Compositor compositor : {Compositor::PlasmaX11, Compositor::GnomeWayland,
                                  Compositor::Hyprland, Compositor::Unknown}) {
        QVERIFY2(CompositorBackends::capabilities(compositor).isEmpty(),
                 "compositor sem backend validado não deve anunciar capacidades");
    }
}

QTEST_MAIN(CompositorBackendsTest)

#include "tst_compositor_backends.moc"
