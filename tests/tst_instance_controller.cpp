#include "application/instance_controller.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QString>
#include <QUuid>
#include <QtTest>

class tst_InstanceController : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void singleInstanceRaiseAndRelease();
    void serviceConflictCleansUpObject();
    void failedRaiseWarns();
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

void tst_InstanceController::serviceConflictCleansUpObject() {
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        QSKIP("session bus indisponível");
    }

    const QString suffix = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString service = QStringLiteral("org.linuxcontext.test.App.other") + suffix;
    const QString connectionName = QStringLiteral("tst-ic-") + suffix;
    auto other = QDBusConnection::connectToBus(
        QString::fromLocal8Bit(qgetenv("DBUS_SESSION_BUS_ADDRESS")), connectionName);
    QVERIFY(other.isConnected());
    QVERIFY(other.registerService(service));
    QVERIFY(bus.interface()->isServiceRegistered(service).value());

    InstanceController controller(service);
    QVERIFY(!controller.tryAcquire());
    // O objecto foi registado e tem de ter sido retirado quando o nome foi recusado.
    QVERIFY(bus.objectRegisteredAt(QStringLiteral("/linuxcontext/app")) == nullptr);

    other.unregisterService(service);
    QDBusConnection::disconnectFromBus(connectionName);
}

void tst_InstanceController::failedRaiseWarns() {
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        QSKIP("session bus indisponível");
    }

    const QString service = QStringLiteral("org.linuxcontext.test.App.missing") +
                            QUuid::createUuid().toString(QUuid::WithoutBraces);
    QVERIFY(!bus.interface()->isServiceRegistered(service).value());

    QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral("Raise falhou")));
    InstanceController controller(service);
    controller.requestRaise();
}

QTEST_GUILESS_MAIN(tst_InstanceController)

#include "tst_instance_controller.moc"
