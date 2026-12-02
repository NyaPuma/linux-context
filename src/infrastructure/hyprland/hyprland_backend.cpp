#include "infrastructure/hyprland/hyprland_backend.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QLatin1Char>
#include <QLocalSocket>
#include <QRect>
#include <QTimer>
#include <cmath>
#include <unistd.h>
#include <utility>

namespace {

constexpr int kTimeoutMs = 1500;
constexpr qsizetype kMaxPayloadBytes = 4 * 1024 * 1024;
constexpr qsizetype kMaxTextBytes = 4096;
constexpr qsizetype kMaxItems = 2000;
constexpr double kMaxVersionPart = 1000.0;

QString socketPath() {
    const QString runtimeDir = qEnvironmentVariableIsSet("XDG_RUNTIME_DIR")
                                   ? QString::fromLocal8Bit(qgetenv("XDG_RUNTIME_DIR"))
                                   : QStringLiteral("/run/user/%1").arg(::getuid());
    const QString signature = QString::fromLocal8Bit(qgetenv("HYPRLAND_INSTANCE_SIGNATURE"));
    if (!HyprlandBackend::validRuntimeDir(runtimeDir) ||
        !HyprlandBackend::validInstanceSignature(signature)) {
        return {};
    }
    const QString path =
        runtimeDir + QStringLiteral("/hypr/") + signature + QStringLiteral("/.socket.sock");
    return path.size() > 4096 ? QString{} : path;
}

bool saneVersionPart(const QJsonValue& value) {
    if (!value.isDouble()) {
        return false;
    }
    const double number = value.toDouble();
    return std::isfinite(number) && number >= 0.0 && number <= kMaxVersionPart &&
           number == std::floor(number);
}

int boundedInt(const QJsonValue& value, int fallback) {
    if (!value.isDouble()) {
        return fallback;
    }
    const double number = value.toDouble();
    if (number < -1000000.0 || number > 1000000.0 || number != std::floor(number)) {
        return fallback;
    }
    return static_cast<int>(number);
}

bool textOf(const QJsonValue& value, QString& out) {
    if (!value.isString()) {
        return false;
    }
    const QString text = value.toString();
    if (text.isEmpty() || text.size() > kMaxTextBytes) {
        return false;
    }
    out = text;
    return true;
}

QString optionalText(const QJsonValue& value) {
    if (!value.isString()) {
        return {};
    }
    const QString text = value.toString();
    return text.size() > kMaxTextBytes ? QString{} : text;
}

QRect geometryOf(const QJsonObject& client) {
    const QJsonArray at = client.value(QStringLiteral("at")).toArray();
    const QJsonArray size = client.value(QStringLiteral("size")).toArray();
    const int x = boundedInt(at.at(0), 0);
    const int y = boundedInt(at.at(1), 0);
    const int width = boundedInt(size.at(0), 0);
    const int height = boundedInt(size.at(1), 0);
    return QRect(x, y, qMax(width, 0), qMax(height, 0));
}

void setError(QString* error, const QString& message) {
    if (error != nullptr) {
        *error = message;
    }
}

QList<WindowInfo> parseWindows(const QByteArray& payload, QString* error) {
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(payload, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isArray()) {
        setError(error, QStringLiteral("lista de clientes Hyprland inválida"));
        return {};
    }
    const QJsonArray clients = document.array();
    if (clients.size() > kMaxItems) {
        setError(error, QStringLiteral("demasiados clientes Hyprland"));
        return {};
    }
    QList<WindowInfo> windows;
    for (const QJsonValue value : clients) {
        if (!value.isObject()) {
            setError(error, QStringLiteral("cliente Hyprland inválido"));
            return {};
        }
        const QJsonObject client = value.toObject();
        WindowInfo info;
        // O endereço identifica a janela apenas nesta sessão; nunca é persistido como chave.
        if (!textOf(client.value(QStringLiteral("address")), info.id)) {
            setError(error, QStringLiteral("endereço de janela Hyprland inválido"));
            return {};
        }
        info.resourceClass = optionalText(client.value(QStringLiteral("class")));
        // Hyprland expõe apenas "class" para a classe e o nome do recurso.
        info.resourceName = info.resourceClass;
        info.appId = info.resourceClass;
        info.title = optionalText(client.value(QStringLiteral("title")));
        info.outputName = optionalText(client.value(QStringLiteral("monitorName")));
        info.geometry = geometryOf(client);
        const QJsonObject workspace = client.value(QStringLiteral("workspace")).toObject();
        info.desktop = boundedInt(workspace.value(QStringLiteral("id")), -1);
        info.screen = boundedInt(client.value(QStringLiteral("monitor")), -1);
        windows.append(info);
    }
    return windows;
}

QList<DisplayInfo> parseDisplays(const QByteArray& payload, QString* error) {
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(payload, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isArray()) {
        setError(error, QStringLiteral("inventário de monitores Hyprland inválido"));
        return {};
    }
    const QJsonArray monitors = document.array();
    if (monitors.size() > kMaxItems) {
        setError(error, QStringLiteral("demasiados monitores Hyprland"));
        return {};
    }
    QList<DisplayInfo> displays;
    for (const QJsonValue value : monitors) {
        if (!value.isObject()) {
            setError(error, QStringLiteral("monitor Hyprland inválido"));
            return {};
        }
        const QJsonObject monitor = value.toObject();
        DisplayInfo display;
        if (!textOf(monitor.value(QStringLiteral("name")), display.name)) {
            setError(error, QStringLiteral("nome de monitor Hyprland inválido"));
            return {};
        }
        // Sem prova de identidade do monitor, serial fica vazio.
        display.width = boundedInt(monitor.value(QStringLiteral("width")), 0);
        display.height = boundedInt(monitor.value(QStringLiteral("height")), 0);
        const double scale = monitor.value(QStringLiteral("scale")).toDouble();
        display.scale = (scale > 0.0 && scale <= 100.0 && std::isfinite(scale)) ? scale : 1.0;
        displays.append(display);
    }
    return displays;
}

bool countWorkspaces(const QByteArray& payload, QList<DisplayInfo>& displays, QString* error) {
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(payload, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isArray()) {
        setError(error, QStringLiteral("lista de workspaces Hyprland inválida"));
        return false;
    }
    const QJsonArray workspaces = document.array();
    if (workspaces.size() > kMaxItems) {
        setError(error, QStringLiteral("demasiadas workspaces Hyprland"));
        return false;
    }
    for (const QJsonValue value : workspaces) {
        if (!value.isObject()) {
            setError(error, QStringLiteral("workspace Hyprland inválida"));
            return false;
        }
        const QString output = value.toObject().value(QStringLiteral("monitor")).toString();
        if (output.isEmpty()) {
            continue;
        }
        for (DisplayInfo& display : displays) {
            if (display.name == output) {
                ++display.desktopCount;
            }
        }
    }
    return true;
}

} // namespace

bool HyprlandBackend::validInstanceSignature(const QString& signature) {
    if (signature.isEmpty() || signature.size() > 128 || signature.contains(QChar(0)) ||
        signature.contains(QStringLiteral(".."))) { // '.' é permitido, mas '..' traversa o caminho.
        return false;
    }
    for (const QChar ch : signature) {
        const ushort code = ch.unicode();
        const bool allowed = (code >= 'A' && code <= 'Z') || (code >= 'a' && code <= 'z') ||
                             (code >= '0' && code <= '9') || code == '_' || code == '.' ||
                             code == '-';
        if (!allowed) {
            return false;
        }
    }
    return true;
}

bool HyprlandBackend::validRuntimeDir(const QString& runtimeDir) {
    if (runtimeDir.isEmpty() || runtimeDir.size() > 4096 ||
        !runtimeDir.startsWith(QLatin1Char('/')) || runtimeDir.contains(QChar(0))) {
        return false;
    }
    const QStringList parts = runtimeDir.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    return !parts.isEmpty() && !parts.contains(QStringLiteral(".."));
}

HyprlandBackend::HyprlandBackend(QObject* parent) : QObject(parent) {
    m_timeout = new QTimer(this);
    m_timeout->setSingleShot(true);
    connect(m_timeout, &QTimer::timeout, this,
            [this] { failAll(QStringLiteral("Hyprland IPC: tempo limite")); });
}

HyprlandBackend::~HyprlandBackend() {
    cancelAll(QStringLiteral("Hyprland IPC: backend destruído"));
}

QString HyprlandBackend::backendId() const {
    return QStringLiteral("hyprland-ipc");
}

QSet<Capability> HyprlandBackend::capabilities() const {
    return m_capabilities;
}

QString HyprlandBackend::backendVersion() const {
    return m_version;
}

QString HyprlandBackend::lastError() const {
    return m_lastError;
}

void HyprlandBackend::closeSocket() {
    QLocalSocket* socket = m_socket;
    if (socket == nullptr) {
        return;
    }
    // abort() pode emitir sinais síncronos: desligá-los antes evita reentrada em failAll().
    m_socket = nullptr;
    disconnect(socket, nullptr, this, nullptr);
    socket->abort();
    socket->deleteLater();
}

void HyprlandBackend::cancelAll(const QString& reason) {
    QList<Request> pending;
    if (m_current.has_value()) {
        pending.append(std::move(*m_current));
        m_current.reset();
    }
    if (!m_queue.isEmpty()) {
        pending.append(std::move(m_queue));
        m_queue.clear();
    }
    m_timeout->stop();
    m_buffer.clear();
    closeSocket();
    m_lastError = reason;
    for (Request& request : pending) {
        request.callback(false, {});
    }
}

void HyprlandBackend::failAll(const QString& error) {
    cancelAll(error);
    pump();
}

void HyprlandBackend::complete() {
    if (!m_current.has_value()) {
        return;
    }
    Request current = std::move(*m_current);
    m_current.reset();
    m_timeout->stop();
    // O payload pode ser a própria m_buffer: move antes de limpar para não o esvaziar.
    QByteArray response = std::move(m_buffer);
    m_buffer.clear();
    closeSocket();
    current.callback(true, response);
    pump();
}

void HyprlandBackend::readResponse() {
    if (m_socket == nullptr || !m_current.has_value()) {
        return;
    }
    const QByteArray chunk = m_socket->readAll();
    if (m_buffer.size() + chunk.size() > kMaxPayloadBytes) {
        failAll(QStringLiteral("Hyprland IPC: resposta demasiado grande"));
        return;
    }
    m_buffer.append(chunk);
}

void HyprlandBackend::finishResponse() {
    if (!m_current.has_value()) {
        return;
    }
    if (m_buffer.isEmpty()) {
        failAll(QStringLiteral("Hyprland IPC: ligação fechada sem resposta"));
        return;
    }
    // hyprctl trata qualquer resposta que começa por "error:" como falha.
    if (m_buffer.startsWith("error:")) {
        const QByteArray detail = m_buffer.mid(6).trimmed();
        failAll(QStringLiteral("Hyprland IPC: %1")
                    .arg(QString::fromUtf8(detail.isEmpty() ? QByteArrayLiteral("erro") : detail)));
        return;
    }
    complete();
}

void HyprlandBackend::writeRequest() {
    if (!m_current.has_value() && !m_queue.isEmpty()) {
        m_current = m_queue.takeFirst();
    }
    if (m_socket == nullptr || m_socket->state() != QLocalSocket::ConnectedState ||
        !m_current.has_value()) {
        return;
    }
    if (m_socket->write(m_current->command) != m_current->command.size() || !m_socket->flush()) {
        failAll(QStringLiteral("Hyprland IPC: falha ao escrever pedido"));
        return;
    }
    m_timeout->start(kTimeoutMs);
}

void HyprlandBackend::openSocket() {
    closeSocket();
    m_buffer.clear();
    m_socket = new QLocalSocket(this);
    connect(m_socket, &QLocalSocket::connected, this, [this] { writeRequest(); });
    connect(m_socket, &QLocalSocket::readyRead, this, [this] { readResponse(); });
    connect(m_socket, &QLocalSocket::errorOccurred, this,
            [this](QLocalSocket::LocalSocketError error) {
                if (error == QLocalSocket::PeerClosedError) {
                    return; // fim de fluxo normal: tratado em disconnected()
                }
                // A ligação pode falhar antes de connected(): m_current ainda está vazio.
                if (m_current.has_value() || !m_queue.isEmpty()) {
                    failAll(QStringLiteral("Hyprland IPC: %1").arg(m_socket->errorString()));
                }
            });
    connect(m_socket, &QLocalSocket::disconnected, this, [this] {
        if (m_socket != nullptr) {
            m_buffer.append(m_socket->readAll());
        }
        finishResponse();
    });
    m_timeout->start(kTimeoutMs);
    m_socket->connectToServer(m_socketPath, QIODevice::ReadWrite);
}

void HyprlandBackend::pump() {
    if (m_current.has_value() || m_queue.isEmpty()) {
        return;
    }
    if (m_socketPath.isEmpty()) {
        failAll(QStringLiteral("Hyprland IPC: socket inválido ou ausente"));
        return;
    }
    if (m_socket == nullptr || m_socket->state() != QLocalSocket::ConnectedState) {
        openSocket();
        return;
    }
    writeRequest();
}

void HyprlandBackend::request(QByteArray command, ResponseCallback callback) {
    m_queue.append({std::move(command), std::move(callback)});
    pump();
}

void HyprlandBackend::initialize(std::function<void(CapabilityStatus)> callback) {
    m_capabilities.clear();
    m_version.clear();
    m_lastError.clear();
    m_socketPath = socketPath();
    if (m_socketPath.isEmpty()) {
        failAll(QStringLiteral("HYPRLAND_INSTANCE_SIGNATURE/XDG_RUNTIME_DIR ausente ou inválido"));
        callback(CapabilityStatus::Unavailable);
        return;
    }
    request(QByteArrayLiteral("j/version"),
            [this, callback = std::move(callback)](bool ok, const QByteArray& payload) {
                if (!ok) {
                    callback(CapabilityStatus::Unavailable);
                    return;
                }
                QJsonParseError parseError;
                const QJsonDocument document = QJsonDocument::fromJson(payload, &parseError);
                const QJsonObject object = document.object();
                const QJsonValue major = object.value(QStringLiteral("major"));
                const QJsonValue minor = object.value(QStringLiteral("minor"));
                const QJsonValue patch = object.value(QStringLiteral("patch"));
                const bool patchOk =
                    patch.isUndefined() || patch.isNull() || saneVersionPart(patch);
                if (parseError.error != QJsonParseError::NoError || !document.isObject() ||
                    !saneVersionPart(major) || !saneVersionPart(minor) || !patchOk) {
                    m_lastError = QStringLiteral("versão Hyprland ilegível");
                    callback(CapabilityStatus::Unavailable);
                    return;
                }
                const QString tag = optionalText(object.value(QStringLiteral("tag")));
                const int patchNumber = patchOk && !patch.isUndefined() && !patch.isNull()
                                            ? static_cast<int>(patch.toDouble())
                                            : 0;
                m_version = tag.isEmpty() ? QStringLiteral("%1.%2.%3")
                                                .arg(static_cast<int>(major.toDouble()))
                                                .arg(static_cast<int>(minor.toDouble()))
                                                .arg(patchNumber)
                                          : tag;
                m_capabilities = {Capability::EnumerateWindows, Capability::IdentifyDisplays};
                callback(CapabilityStatus::Supported);
            });
}

void HyprlandBackend::listWindows(std::function<void(BackendResult)> callback) {
    if (!m_capabilities.contains(Capability::EnumerateWindows)) {
        callback({CapabilityStatus::Unavailable,
                  QStringLiteral("backend Hyprland não inicializado"),
                  {}});
        return;
    }
    request(QByteArrayLiteral("j/clients"),
            [callback = std::move(callback)](bool ok, const QByteArray& payload) {
                if (!ok) {
                    callback({CapabilityStatus::Failed,
                              QStringLiteral("Hyprland IPC: não foi possível ler clientes"),
                              {}});
                    return;
                }
                QString error;
                const QList<WindowInfo> windows = parseWindows(payload, &error);
                if (!error.isEmpty()) {
                    callback({CapabilityStatus::Failed, error, {}});
                    return;
                }
                callback({CapabilityStatus::Supported, {}, windows});
            });
}

void HyprlandBackend::listDisplays(std::function<void(BackendResult)> callback) {
    if (!m_capabilities.contains(Capability::IdentifyDisplays)) {
        callback({CapabilityStatus::Unavailable,
                  QStringLiteral("backend Hyprland não inicializado"),
                  {}});
        return;
    }
    request(QByteArrayLiteral("j/monitors"), [this, callback = std::move(callback)](
                                                 bool ok, const QByteArray& payload) {
        if (!ok) {
            callback({CapabilityStatus::Failed,
                      QStringLiteral("Hyprland IPC: não foi possível ler monitores"),
                      {}});
            return;
        }
        QString error;
        QList<DisplayInfo> displays = parseDisplays(payload, &error);
        if (!error.isEmpty()) {
            callback({CapabilityStatus::Failed, error, {}});
            return;
        }
        // Um pedido de cada vez: as workspaces só são pedidas depois dos monitores.
        request(QByteArrayLiteral("j/workspaces"),
                [callback = std::move(callback), displays](bool workspacesOk,
                                                           const QByteArray& workspaces) mutable {
                    if (!workspacesOk) {
                        callback({CapabilityStatus::Failed,
                                  QStringLiteral("Hyprland IPC: não foi possível ler workspaces"),
                                  {}});
                        return;
                    }
                    QString workspacesError;
                    if (!countWorkspaces(workspaces, displays, &workspacesError)) {
                        callback({CapabilityStatus::Failed, workspacesError, {}});
                        return;
                    }
                    callback({CapabilityStatus::Supported, {}, {}, displays});
                });
    });
}

void HyprlandBackend::diagnostics(const QString& message,
                                  std::function<void(BackendResult)> callback) {
    request(QByteArrayLiteral("j/clients"),
            [message, callback = std::move(callback)](bool ok, const QByteArray& payload) {
                const QList<WindowInfo> windows =
                    ok ? parseWindows(payload, nullptr) : QList<WindowInfo>{};
                callback({CapabilityStatus::Unsupported, message, windows});
            });
}

void HyprlandBackend::captureLayout(std::function<void(BackendResult)> callback) {
    diagnostics(
        QStringLiteral("Hyprland IPC: captura/restauro sem prova de conceito, apenas leitura"),
        std::move(callback));
}

void HyprlandBackend::restoreLayout(const WindowLayout& layout,
                                    std::function<void(BackendResult)> callback) {
    Q_UNUSED(layout)
    diagnostics(QStringLiteral("Hyprland IPC: restauro exigiria dispatch, não implementado"),
                std::move(callback));
}
