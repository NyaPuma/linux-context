#include "application/instance_controller.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QSignalSpy>
#include <QString>
#include <QUuid>
#include <QtTest>

class tst_InstanceController : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void singleInstanceRaiseAndRelease();
};

void tst_InstanceController::singleInstanceRaiseAndRelease() {
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        QSKIP("session bus indisponível");
    }

    const QString service = QStringLiteral("org.linuxcontext.test.App.test") +
                            QUuid::createUuid().toString(QUuid::WithoutBraces);
    QVERIFY(!bus.interface()->isServiceRegistered(service).value());

    {
        InstanceController first(service);
        QVERIFY(first.tryAcquire());
        QVERIFY(bus.interface()->isServiceRegistered(service).value());

        QSignalSpy raised(&first, &InstanceController::raiseRequested);
        QVERIFY(raised.isValid());

        InstanceController second(service);
        QVERIFY(!second.tryAcquire());
        second.requestRaise();
        QCOMPARE(raised.count(), 1);
    }

    QTRY_VERIFY_WITH_TIMEOUT(!bus.interface()->isServiceRegistered(service).value(), 2000);

    InstanceController replacement(service);
    QVERIFY(replacement.tryAcquire());
    QVERIFY(bus.interface()->isServiceRegistered(service).value());
}

QTEST_GUILESS_MAIN(tst_InstanceController)

#include "tst_instance_controller.moc"
