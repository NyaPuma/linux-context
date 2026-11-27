#include "infrastructure/kwin/kwin_window_backend.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusContext>
#include <QDBusError>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QDBusPendingCallWatcher>
#include <QDBusReply>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTimer>
#include <QUuid>
#include <optional>
#include <unistd.h>
#include <utility>

namespace {

constexpr int kDbusTimeoutMs = 3000;
constexpr qint64 kMaxScriptBytes = 65536;
constexpr qsizetype kMaxPayloadBytes = 64 * 1024;

void asyncCall(QObject* context, const QString& service, const QString& path,
               const QString& interface, const QString& method, const QVariantList& arguments,
               const std::function<void(bool, const QDBusMessage&)>& callback) {
    QDBusMessage message = QDBusMessage::createMethodCall(service, path, interface, method);
    message.setArguments(arguments);
    QDBusPendingCall pending = QDBusConnection::sessionBus().asyncCall(message, kDbusTimeoutMs);
    auto* watcher = new QDBusPendingCallWatcher(pending, context);
    auto* timer = new QTimer(context);
    timer->setSingleShot(true);
    auto guard = std::make_shared<bool>(false);
    const auto finish = [guard, timer, watcher, callback](bool ok, const QDBusMessage& reply) {
        if (*guard) {
            return;
        }
        *guard = true;
        timer->stop();
        watcher->deleteLater();
        timer->deleteLater();
        callback(ok, reply);
    };
    QObject::connect(
        watcher, &QDBusPendingCallWatcher::finished, context,
        [finish](QDBusPendingCallWatcher* self) { finish(!self->isError(), self->reply()); });
    QObject::connect(timer, &QTimer::timeout, context, [finish] { finish(false, QDBusMessage{}); });
    timer->start(kDbusTimeoutMs);
}

bool copyResource(const QString& source, const QString& target, QString* error) {
    QFile input(source);
    if (!input.open(QIODevice::ReadOnly)) {
        if (error != nullptr) {
            *error = QStringLiteral("recurso incorporado ausente: %1").arg(source);
        }
        return false;
    }
    const QByteArray contents = input.read(kMaxScriptBytes + 1);
    if (contents.isEmpty() || contents.size() > kMaxScriptBytes) {
        if (error != nullptr) {
            *error = QStringLiteral("recurso de script inválido: %1").arg(source);
        }
        return false;
    }
    const QFileInfo targetInfo(target);
    if (targetInfo.isSymLink()) {
        if (error != nullptr) {
            *error = QStringLiteral("alvo é uma ligação simbólica: %1").arg(target);
        }
        return false;
    }
    QFile output(target);
    if (!output.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error != nullptr) {
            *error = QStringLiteral("não foi possível escrever %1").arg(target);
        }
        return false;
    }
    if (output.write(contents) != contents.size() || !output.flush()) {
        if (error != nullptr) {
            *error = QStringLiteral("falha ao actualizar %1").arg(target);
        }
        return false;
    }
    output.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ReadGroup |
                          QFile::ReadOther);
    return true;
}

} // namespace

KWinAgentAdaptor::KWinAgentAdaptor(WindowProtocolSession* protocol, QObject* parent,
                                   std::optional<uint> allowedUid)
    : QDBusAbstractAdaptor(parent), m_protocol(protocol), m_allowedUid(allowedUid) {}

namespace {

std::optional<QJsonObject> payloadFromJson(const QString& requestId, const QString& payloadJson) {
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(payloadJson.toUtf8(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        return std::nullopt;
    }
    QJsonObject payload = document.object();
    if (payload.value(QStringLiteral("id")).toString() != requestId) {
        return std::nullopt;
    }
    return payload;
}

} // namespace

bool KWinAgentAdaptor::uidIsAllowed(uint uid) {
    return uid == static_cast<uint>(::getuid());
}

bool KWinAgentAdaptor::peerIsAllowed() const {
    // QDBusContext pertence ao objecto exportado, não ao adaptador (documentação Qt).
    auto* context = dynamic_cast<QDBusContext*>(parent());
    if (context == nullptr || !context->calledFromDBus()) {
        return true; // chamada directa em processo
    }
    auto* iface = context->connection().interface();
    const QString sender = context->message().service();
    if (iface == nullptr) {
        context->sendErrorReply(QDBusError::AccessDenied, QStringLiteral("sem interface D-Bus"));
        return false;
    }
    const QDBusReply<QString> owner = iface->serviceOwner(sender);
    if (!owner.isValid() || owner.value().isEmpty()) {
        qWarning().noquote() << QStringLiteral("D-Bus: chamador sem proprietário: %1").arg(sender);
        context->sendErrorReply(QDBusError::AccessDenied, QStringLiteral("chamador inválido"));
        return false;
    }
    const QDBusReply<uint> uid = iface->serviceUid(owner.value());
    const bool allowed = uid.isValid() && (m_allowedUid.has_value() ? uid.value() == *m_allowedUid
                                                                    : uidIsAllowed(uid.value()));
    if (!allowed) {
        qWarning().noquote() << QStringLiteral("D-Bus: chamador recusado: %1 UID=%2")
                                    .arg(sender, uid.isValid() ? QString::number(uid.value())
                                                               : QStringLiteral("desconhecido"));
        context->sendErrorReply(QDBusError::AccessDenied, QStringLiteral("UID diferente"));
        return false;
    }
    return true;
}

bool KWinAgentAdaptor::canProcess(const QString& payloadJson) const {
    if (!peerIsAllowed()) {
        return false;
    }
    if (payloadJson.toUtf8().size() > kMaxPayloadBytes) {
        qWarning().noquote() << QStringLiteral("Payload D-Bus recusado: %1 bytes (limite %2)")
                                    .arg(payloadJson.toUtf8().size())
                                    .arg(kMaxPayloadBytes);
        auto* context = dynamic_cast<QDBusContext*>(parent());
        if (context != nullptr && context->calledFromDBus()) {
            context->sendErrorReply(QDBusError::InvalidArgs, QStringLiteral("payload >64 KiB"));
        }
        return false;
    }
    return true;
}

void KWinAgentAdaptor::push(const QString& requestId, const QString& payloadJson) {
    if (m_protocol == nullptr || requestId.isEmpty() || !canProcess(payloadJson)) {
        return;
    }
    const std::optional<QJsonObject> payload = payloadFromJson(requestId, payloadJson);
    if (payload.has_value()) {
        m_protocol->handleMessage(*payload);
    }
}

void KWinAgentAdaptor::PushState(const QString& requestId, const QString& payloadJson) {
    if (m_protocol == nullptr || requestId.isEmpty() || !canProcess(payloadJson)) {
        return;
    }
    const std::optional<QJsonObject> payload = payloadFromJson(requestId, payloadJson);
    if (payload.has_value()) {
        m_protocol->handleStateMessage(*payload);
    }
}

void KWinAgentAdaptor::PushResult(const QString& requestId, const QString& payloadJson) {
    push(requestId, payloadJson);
}

QString KWinAgentAdaptor::NextCommand() const {
    if (!peerIsAllowed() || m_protocol == nullptr) {
        return {};
    }
    return m_protocol->nextCommand();
}

KWinWindowBackend::KWinWindowBackend(QObject* parent) : QObject(parent) {}

KWinWindowBackend::~KWinWindowBackend() {
    shutdown();
}

QString KWinWindowBackend::backendId() const {
    return QStringLiteral("kwin-wayland");
}

QSet<Capability> KWinWindowBackend::capabilities() const {
    return m_capabilities;
}

QString KWinWindowBackend::lastError() const {
    return m_lastError;
}

QString KWinWindowBackend::scriptDirectory() const {
    QByteArray dataHome = qgetenv("XDG_DATA_HOME");
    if (dataHome.isEmpty()) {
        dataHome = QDir(QDir::homePath()).filePath(QStringLiteral(".local/share")).toUtf8();
    }
    return QDir(QString::fromUtf8(dataHome)).filePath(QStringLiteral("kwin/scripts/linux-context"));
}

bool KWinWindowBackend::installScript(QString* error) const {
    const QString base = scriptDirectory();
    if (!QDir().mkpath(QDir(base).filePath(QStringLiteral("contents/code")))) {
        if (error != nullptr) {
            *error = QStringLiteral("não foi possível criar %1").arg(base);
        }
        return false;
    }
    if (!copyResource(QStringLiteral(":/org/linuxcontext/kwin/metadata.json"),
                      QDir(base).filePath(QStringLiteral("metadata.json")), error)) {
        return false;
    }
    return copyResource(QStringLiteral(":/org/linuxcontext/kwin/main.js"),
                        QDir(base).filePath(QStringLiteral("contents/code/main.js")), error);
}

void KWinWindowBackend::finishInitialize(CapabilityStatus status, const QString& message,
                                         const std::function<void(CapabilityStatus)>& callback) {
    m_lastError = message;
    if (status != CapabilityStatus::Supported) {
        m_capabilities.clear();
    }
    callback(status);
}

void KWinWindowBackend::initialize(std::function<void(CapabilityStatus)> callback) {
    if (m_protocol && !m_capabilities.isEmpty()) {
        callback(CapabilityStatus::Supported);
        return;
    }
    const QByteArray session = qgetenv("XDG_SESSION_TYPE");
    const QByteArray desktop = qgetenv("XDG_CURRENT_DESKTOP");
    if (session != "wayland" || !desktop.contains("KDE") || qgetenv("WAYLAND_DISPLAY").isEmpty()) {
        finishInitialize(CapabilityStatus::Unavailable,
                         QStringLiteral("sessão não é Plasma Wayland"), callback);
        return;
    }

    const auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected() ||
        !bus.interface()->isServiceRegistered(QStringLiteral("org.kde.KWin")).value()) {
        finishInitialize(CapabilityStatus::Unavailable,
                         QStringLiteral("serviço org.kde.KWin ausente"), callback);
        return;
    }

    asyncCall(
        this, QStringLiteral("org.kde.KWin"), QStringLiteral("/KWin"),
        QStringLiteral("org.kde.KWin"), QStringLiteral("supportInformation"), {},
        [this, callback](bool ok, const QDBusMessage& reply) {
            if (!ok || reply.arguments().isEmpty()) {
                finishInitialize(CapabilityStatus::Unavailable,
                                 QStringLiteral("KWin não respondeu (D-Bus)"), callback);
                return;
            }
            const QString info = reply.arguments().first().toString();
            const QRegularExpression versionPattern(
                QStringLiteral("KWin version:\\s*(\\d+)\\.(\\d+)"));
            const QRegularExpressionMatch match = versionPattern.match(info);
            if (!match.hasMatch()) {
                finishInitialize(CapabilityStatus::Unavailable,
                                 QStringLiteral("versão do KWin desconhecida"), callback);
                return;
            }
            const int major = match.captured(1).toInt();
            if (major < 6) {
                finishInitialize(CapabilityStatus::Unsupported,
                                 QStringLiteral("KWin %1 não suportado").arg(major), callback);
                return;
            }
            QString error;
            if (!installScript(&error)) {
                finishInitialize(CapabilityStatus::Unavailable, error, callback);
                return;
            }

            m_protocol = std::make_unique<WindowProtocolSession>(3000, this);
            connect(m_protocol.get(), &WindowProtocolSession::windowEvents, this,
                    [this](const WindowInfo& info, bool added) {
                        if (m_windowEventCallback) {
                            m_windowEventCallback(info, added);
                        }
                    });
            new KWinAgentAdaptor(m_protocol.get(), this);
            auto bus = QDBusConnection::sessionBus();
            if (!bus.registerObject(QStringLiteral("/linuxcontext"), this) ||
                !bus.registerService(QStringLiteral("org.linuxcontext.Agent"))) {
                shutdown();
                finishInitialize(CapabilityStatus::Unavailable,
                                 QStringLiteral("serviço agente não registado"), callback);
                return;
            }

            const QString pluginPath =
                QDir(scriptDirectory()).filePath(QStringLiteral("contents/code/main.js"));
            m_scriptPath = pluginPath;
            asyncCall(
                this, QStringLiteral("org.kde.KWin"), QStringLiteral("/Scripting"),
                QStringLiteral("org.kde.kwin.Scripting"), QStringLiteral("isScriptLoaded"),
                {pluginPath},
                [this, callback, pluginPath](bool loadedOk, const QDBusMessage& loadedReply) {
                    const auto activate = [this, callback](bool startOk, const QDBusMessage&) {
                        if (!startOk) {
                            finishInitialize(CapabilityStatus::Unavailable,
                                             QStringLiteral("falha ao iniciar script KWin"),
                                             callback);
                            return;
                        }
                        m_capabilities = {
                            Capability::EnumerateWindows, Capability::MoveResizeWindows,
                            Capability::SwitchVirtualDesktop, Capability::MoveWindowBetweenDesktops,
                            Capability::IdentifyDisplays};
                        finishInitialize(CapabilityStatus::Supported, {}, callback);
                    };

                    if (loadedOk && !loadedReply.arguments().isEmpty() &&
                        loadedReply.arguments().first().toBool()) {
                        activate(true, QDBusMessage{});
                        return;
                    }
                    asyncCall(
                        this, QStringLiteral("org.kde.KWin"), QStringLiteral("/Scripting"),
                        QStringLiteral("org.kde.kwin.Scripting"), QStringLiteral("loadScript"),
                        {pluginPath},
                        [this, callback, activate](bool loadOk, const QDBusMessage& loadReply) {
                            if (!loadOk || loadReply.arguments().isEmpty() ||
                                loadReply.arguments().first().toInt() < 0) {
                                finishInitialize(CapabilityStatus::Unavailable,
                                                 QStringLiteral("falha ao carregar script KWin"),
                                                 callback);
                                return;
                            }
                            asyncCall(this, QStringLiteral("org.kde.KWin"),
                                      QStringLiteral("/Scripting"),
                                      QStringLiteral("org.kde.kwin.Scripting"),
                                      QStringLiteral("start"), {}, activate);
                        });
                });
        });
}

void KWinWindowBackend::run(Capability capability, WindowProtocol::CommandKind kind,
                            const QList<WindowProtocol::WindowTarget>& targets, int desktop,
                            int screen, std::function<void(BackendResult)> callback) {
    if (!m_capabilities.contains(capability)) {
        callback({CapabilityStatus::Unsupported,
                  QStringLiteral("capacidade não suportada pelo backend %1").arg(backendId()),
                  {}});
        return;
    }
    if (!m_protocol) {
        callback({CapabilityStatus::Unavailable,
                  QStringLiteral("backend %1 não inicializado").arg(backendId()),
                  {}});
        return;
    }
    WindowProtocol::Command command;
    command.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    command.kind = kind;
    command.targets = targets;
    command.desktop = desktop;
    command.screen = screen;
    m_protocol->execute(command, std::move(callback));
}

void KWinWindowBackend::listWindows(std::function<void(BackendResult)> callback) {
    run(Capability::EnumerateWindows, WindowProtocol::CommandKind::List, {}, -1, -1,
        std::move(callback));
}

void KWinWindowBackend::listDisplays(std::function<void(BackendResult)> callback) {
    run(Capability::IdentifyDisplays, WindowProtocol::CommandKind::ListDisplays, {}, -1, -1,
        std::move(callback));
}

void KWinWindowBackend::subscribeWindowEvents(std::function<void(WindowInfo, bool)> callback) {
    m_windowEventCallback = std::move(callback);
}

void KWinWindowBackend::captureLayout(std::function<void(BackendResult)> callback) {
    run(Capability::EnumerateWindows, WindowProtocol::CommandKind::Capture, {}, -1, -1,
        std::move(callback));
}

void KWinWindowBackend::restoreLayout(const WindowLayout& layout,
                                      std::function<void(BackendResult)> callback) {
    QList<WindowProtocol::WindowTarget> targets;
    targets.reserve(layout.windows.size());
    for (const WindowRule& rule : layout.windows) {
        targets.append(WindowProtocol::targetFromRule(rule));
    }
    run(Capability::MoveResizeWindows, WindowProtocol::CommandKind::Restore, targets, -1, -1,
        std::move(callback));
}

void KWinWindowBackend::moveWindow(const WindowProtocol::WindowTarget& target, int desktop,
                                   int screen, std::function<void(BackendResult)> callback) {
    const Capability capability =
        desktop >= 0 ? Capability::MoveWindowBetweenDesktops : Capability::MoveResizeWindows;
    run(capability, WindowProtocol::CommandKind::Move, {target}, desktop, screen,
        std::move(callback));
}

void KWinWindowBackend::switchDesktop(int desktop, int screen,
                                      std::function<void(BackendResult)> callback) {
    run(Capability::SwitchVirtualDesktop, WindowProtocol::CommandKind::SwitchDesktop, {}, desktop,
        screen, std::move(callback));
}

void KWinWindowBackend::unloadScript(const QString& scriptPath, const QString& service) {
    if (scriptPath.isEmpty()) {
        return;
    }
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        return;
    }

    // KWin usa o caminho completo como pluginName; "linux-context" não identifica o script.
    auto unload = QDBusMessage::createMethodCall(service, QStringLiteral("/Scripting"),
                                                 QStringLiteral("org.kde.kwin.Scripting"),
                                                 QStringLiteral("unloadScript"));
    unload.setArguments({scriptPath});
    const QDBusMessage reply = bus.call(unload, QDBus::Block, kDbusTimeoutMs);
    if (reply.type() == QDBusMessage::ErrorMessage) {
        qWarning().noquote()
            << QStringLiteral("Falha ao descarregar script KWin: %1").arg(reply.errorMessage());
        return;
    }

    auto check = QDBusMessage::createMethodCall(service, QStringLiteral("/Scripting"),
                                                QStringLiteral("org.kde.kwin.Scripting"),
                                                QStringLiteral("isScriptLoaded"));
    check.setArguments({scriptPath});
    const QDBusMessage verify = bus.call(check, QDBus::Block, kDbusTimeoutMs);
    if (verify.type() == QDBusMessage::ErrorMessage) {
        qWarning().noquote()
            << QStringLiteral("Falha ao verificar script KWin: %1").arg(verify.errorMessage());
        return;
    }
    if (!verify.arguments().isEmpty() && verify.arguments().first().toBool()) {
        qWarning().noquote() << QStringLiteral("Script KWin ainda carregado: %1").arg(scriptPath);
    }
}

void KWinWindowBackend::shutdown() {
    m_windowEventCallback = {};
    if (m_protocol) {
        m_protocol->cancelPending(QStringLiteral("backend terminado"));
    }
    delete findChild<KWinAgentAdaptor*>();
    auto bus = QDBusConnection::sessionBus();
    bus.unregisterObject(QStringLiteral("/linuxcontext"));
    bus.unregisterService(QStringLiteral("org.linuxcontext.Agent"));
    m_protocol.reset();
    m_capabilities.clear();
    unloadScript(std::exchange(m_scriptPath, QString{}));
}

#include "moc_kwin_window_backend.cpp"
