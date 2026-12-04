#include "application/instance_controller.h"

#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QStringLiteral>
#include <utility>

namespace {

const QString kObjectPath = QStringLiteral("/linuxcontext/app");
const QString kInterface = QStringLiteral("org.linuxcontext.App1");
constexpr int kRaiseTimeoutMs = 2000;

class AppAdaptor final : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.linuxcontext.App1")

  public:
    explicit AppAdaptor(InstanceController* controller)
        : QDBusAbstractAdaptor(controller), m_controller(controller) {}

  public Q_SLOTS:
    void Raise() {
        Q_EMIT m_controller->raiseRequested();
    }

  private:
    InstanceController* m_controller;
};

} // namespace

InstanceController::InstanceController(QString serviceName, QObject* parent)
    : QObject(parent), m_serviceName(std::move(serviceName)) {
    new AppAdaptor(this);
}

InstanceController::~InstanceController() {
    if (!m_acquired) {
        return;
    }
    auto bus = QDBusConnection::sessionBus();
    bus.unregisterObject(kObjectPath);
    bus.unregisterService(m_serviceName);
}

bool InstanceController::tryAcquire() {
    if (m_acquired) {
        return true;
    }
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        // Without a bus there is no way to claim exclusivity; startup continues normally.
        m_acquired = true;
        return true;
    }
    if (!bus.registerObject(kObjectPath, this)) {
        return false;
    }
    if (!bus.registerService(m_serviceName)) {
        bus.unregisterObject(kObjectPath);
        return false;
    }
    m_acquired = true;
    return true;
}

void InstanceController::requestRaise() {
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        return;
    }
    const QDBusMessage message = QDBusMessage::createMethodCall(
        m_serviceName, kObjectPath, kInterface, QStringLiteral("Raise"));
    const QDBusMessage reply = bus.call(message, QDBus::BlockWithGui, kRaiseTimeoutMs);
    if (reply.type() == QDBusMessage::ErrorMessage) {
        qWarning().noquote() << QStringLiteral("Raise falhou: %1").arg(reply.errorMessage());
    }
}

#include "instance_controller.moc"
