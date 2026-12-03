#include "infrastructure/hyprland/hyprland_backend.h"

#include "infrastructure/hyprland/hyprland_command_builder.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QLatin1Char>
#include <QLocalSocket>
#include <QRect>
#include <QSet>
#include <QTimer>
#include <array>
#include <cmath>
#include <memory>
#include <unistd.h>
#include <utility>

namespace {

constexpr int kTimeoutMs = 1500;
constexpr qsizetype kMaxPayloadBytes = 4 * 1024 * 1024;
constexpr qsizetype kMaxTextBytes = 4096;
constexpr qsizetype kMaxItems = 2000;
constexpr int kMaxCoordinate = 1000000;
constexpr int kMaxVersionPart = 1000;
constexpr int kMinDispatchMinor = 57;
const QByteArray kDispatchPrefix = QByteArrayLiteral("dispatch hl.dsp.window.");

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

bool readInt(const QJsonValue& value, int min, int max, int* out) {
    if (!value.isDouble()) {
        return false;
    }
    const double number = value.toDouble();
    if (!std::isfinite(number) || number < min || number > max || number != std::floor(number)) {
        return false;
    }
    *out = static_cast<int>(number);
    return true;
}

bool readText(const QJsonValue& value, QString* out) {
    if (!value.isString()) {
        return false;
    }
    const QString text = value.toString();
    if (text.isEmpty() || text.size() > kMaxTextBytes) {
        return false;
    }
    *out = text;
    return true;
}

QString optionalText(const QJsonValue& value) {
    if (!value.isString()) {
        return {};
    }
    const QString text = value.toString();
    return text.size() > kMaxTextBytes ? QString{} : text;
}

// Endereço Hyprland: "0x" seguido de 1 a 16 dígitos hexadecimais.
bool validAddress(const QString& address) {
    if (!address.startsWith(QStringLiteral("0x")) || address.size() < 3 || address.size() > 18) {
        return false;
    }
    for (int i = 2; i < address.size(); ++i) {
        const ushort code = address.at(i).unicode();
        const bool hex = (code >= '0' && code <= '9') || (code >= 'a' && code <= 'f') ||
                         (code >= 'A' && code <= 'F');
        if (!hex) {
            return false;
        }
    }
    return true;
}

bool readGeometry(const QJsonObject& client, QRect* out) {
    const QJsonValue atValue = client.value(QStringLiteral("at"));
    const QJsonValue sizeValue = client.value(QStringLiteral("size"));
    if (!atValue.isArray() || !sizeValue.isArray()) {
        return false;
    }
    const QJsonArray at = atValue.toArray();
    const QJsonArray size = sizeValue.toArray();
    if (at.size() != 2 || size.size() != 2) {
        return false;
    }
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    if (!readInt(at.at(0), -kMaxCoordinate, kMaxCoordinate, &x) ||
        !readInt(at.at(1), -kMaxCoordinate, kMaxCoordinate, &y) ||
        !readInt(size.at(0), 1, kMaxCoordinate, &width) ||
        !readInt(size.at(1), 1, kMaxCoordinate, &height)) {
        return false;
    }
    *out = QRect(x, y, width, height);
    return true;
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
    QSet<QString> addresses;
    QList<WindowInfo> windows;
    for (const QJsonValue value : clients) {
        if (!value.isObject()) {
            setError(error, QStringLiteral("cliente Hyprland inválido"));
            return {};
        }
        const QJsonObject client = value.toObject();
        WindowInfo info;
        // O endereço identifica a janela apenas nesta sessão; nunca é persistido como chave.
        if (!readText(client.value(QStringLiteral("address")), &info.id) ||
            !validAddress(info.id)) {
            setError(error, QStringLiteral("endereço de janela Hyprland inválido"));
            return {};
        }
        if (addresses.contains(info.id)) {
            setError(error, QStringLiteral("endereço de janela Hyprland duplicado"));
            return {};
        }
        addresses.insert(info.id);

        QString className;
        if (!readText(client.value(QStringLiteral("class")), &className) ||
            !readText(client.value(QStringLiteral("title")), &info.title)) {
            setError(error, QStringLiteral("identidade de janela Hyprland inválida"));
            return {};
        }
        // Hyprland expõe apenas "class": não inventar instance nem desktopFileName.
        info.resourceClass = className;
        info.resourceName = className;
        info.appId = className;

        const QJsonValue workspace = client.value(QStringLiteral("workspace"));
        if (!workspace.isObject() || !readInt(workspace.toObject().value(QStringLiteral("id")), 0,
                                              kMaxCoordinate, &info.desktop)) {
            setError(error, QStringLiteral("workspace de janela Hyprland inválida"));
            return {};
        }
        if (!readText(client.value(QStringLiteral("monitorName")), &info.outputName)) {
            setError(error, QStringLiteral("monitor de janela Hyprland inválido"));
            return {};
        }
        const QJsonValue mapped = client.value(QStringLiteral("mapped"));
        const QJsonValue hidden = client.value(QStringLiteral("hidden"));
        if (!mapped.isBool() || !hidden.isBool()) {
            setError(error, QStringLiteral("estado de janela Hyprland inválido"));
            return {};
        }
        if (!readGeometry(client, &info.geometry)) {
            setError(error, QStringLiteral("geometria de janela Hyprland inválida"));
            return {};
        }
        const QJsonValue monitor = client.value(QStringLiteral("monitor"));
        if (!monitor.isUndefined() && !monitor.isNull() &&
            !readInt(monitor, 0, kMaxCoordinate, &info.screen)) {
            setError(error, QStringLiteral("índice de monitor Hyprland inválido"));
            return {};
        }
        const QJsonValue pid = client.value(QStringLiteral("pid"));
        if (!pid.isUndefined() && !pid.isNull() && !readInt(pid, 0, 100000000, &info.pid)) {
            setError(error, QStringLiteral("PID de janela Hyprland inválido"));
            return {};
        }
        // Janelas não mapeadas/escondidas não são elegíveis para captura.
        info.normalWindow = mapped.toBool() && !hidden.toBool();
        info.transient = !info.normalWindow;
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
    QSet<QString> names;
    QList<DisplayInfo> displays;
    for (const QJsonValue value : monitors) {
        if (!value.isObject()) {
            setError(error, QStringLiteral("monitor Hyprland inválido"));
            return {};
        }
        const QJsonObject monitor = value.toObject();
        DisplayInfo display;
        if (!readText(monitor.value(QStringLiteral("name")), &display.name)) {
            setError(error, QStringLiteral("nome de monitor Hyprland inválido"));
            return {};
        }
        if (names.contains(display.name)) {
            setError(error, QStringLiteral("nome de monitor Hyprland duplicado"));
            return {};
        }
        names.insert(display.name);
        // Sem prova de identidade do monitor, serial fica vazio.
        if (!readInt(monitor.value(QStringLiteral("width")), 1, kMaxCoordinate, &display.width) ||
            !readInt(monitor.value(QStringLiteral("height")), 1, kMaxCoordinate, &display.height)) {
            setError(error, QStringLiteral("dimensões de monitor Hyprland inválidas"));
            return {};
        }
        const QJsonValue scale = monitor.value(QStringLiteral("scale"));
        if (!scale.isDouble()) {
            setError(error, QStringLiteral("escala de monitor Hyprland inválida"));
            return {};
        }
        display.scale = scale.toDouble();
        if (!std::isfinite(display.scale) || display.scale <= 0.0 || display.scale > 100.0) {
            setError(error, QStringLiteral("escala de monitor Hyprland inválida"));
            return {};
        }
        displays.append(display);
    }
    return displays;
}

std::optional<std::array<int, 3>> parseVersion(const QByteArray& payload, QString* error) {
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(payload, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        setError(error, QStringLiteral("versão Hyprland ilegível"));
        return std::nullopt;
    }
    const QJsonObject object = document.object();
    int major = 0;
    int minor = 0;
    int patch = 0;
    if (!readInt(object.value(QStringLiteral("major")), 0, kMaxVersionPart, &major) ||
        !readInt(object.value(QStringLiteral("minor")), 0, kMaxVersionPart, &minor)) {
        setError(error, QStringLiteral("versão Hyprland ilegível"));
        return std::nullopt;
    }
    const QJsonValue patchValue = object.value(QStringLiteral("patch"));
    if (!patchValue.isUndefined() && !patchValue.isNull() &&
        !readInt(patchValue, 0, kMaxVersionPart, &patch)) {
        setError(error, QStringLiteral("versão Hyprland ilegível"));
        return std::nullopt;
    }
    return std::array<int, 3>{major, minor, patch};
}

bool countWorkspaces(const QByteArray& payload, QList<DisplayInfo>& displays, QString* error,
                     QSet<QString>* workspaceNames = nullptr) {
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
    QSet<int> ids;
    for (const QJsonValue value : workspaces) {
        if (!value.isObject()) {
            setError(error, QStringLiteral("workspace Hyprland inválida"));
            return false;
        }
        const QJsonObject workspace = value.toObject();
        int id = -1;
        if (!readInt(workspace.value(QStringLiteral("id")), 0, kMaxCoordinate, &id)) {
            setError(error, QStringLiteral("id de workspace Hyprland inválido"));
            return false;
        }
        if (ids.contains(id)) {
            setError(error, QStringLiteral("id de workspace Hyprland duplicado"));
            return false;
        }
        ids.insert(id);
        QString name;
        QString output;
        if (!readText(workspace.value(QStringLiteral("name")), &name) ||
            !readText(workspace.value(QStringLiteral("monitor")), &output)) {
            setError(error, QStringLiteral("workspace Hyprland inválida"));
            return false;
        }
        bool known = false;
        for (DisplayInfo& display : displays) {
            if (display.name == output) {
                ++display.desktopCount;
                known = true;
            }
        }
        if (!known) {
            setError(error, QStringLiteral("workspace Hyprland sem monitor conhecido"));
            return false;
        }
        if (workspaceNames != nullptr) {
            workspaceNames->insert(name);
            workspaceNames->insert(QString::number(id));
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

bool HyprlandBackend::supportsDispatch() const {
    // Política documentada e conservadora: >= 0.57, sem afirmar a primeira versão real.
    const int major = m_versionNumbers[0];
    const int minor = m_versionNumbers[1];
    return major > 0 || (major == 0 && minor >= kMinDispatchMinor);
}

void HyprlandBackend::dispatch(const QByteArray& payload, DispatchCallback callback) {
    if (!callback) {
        return;
    }
    if (!supportsDispatch()) {
        callback(CapabilityStatus::Unsupported,
                 QStringLiteral("Hyprland IPC: dispatch exige versão >= 0.57"));
        return;
    }
    // Caminho interno: só aceita a forma do builder, nunca Lua ou dispatcher arbitrário.
    if (payload.isEmpty() || !payload.startsWith(kDispatchPrefix) || payload.contains(';') ||
        payload.contains('\n') || payload.contains('\r')) {
        callback(CapabilityStatus::Failed,
                 QStringLiteral("Hyprland IPC: comando de dispatch inválido"));
        return;
    }
    request(payload, [this, callback = std::move(callback)](bool ok, const QByteArray& response) {
        if (!ok) {
            callback(CapabilityStatus::Failed, m_lastError.isEmpty()
                                                   ? QStringLiteral("Hyprland IPC: dispatch falhou")
                                                   : m_lastError);
            return;
        }
        const QByteArray trimmed = response.trimmed();
        if (trimmed.toLower().startsWith(QByteArrayLiteral("ok"))) {
            callback(CapabilityStatus::Supported, {});
            return;
        }
        const QString detail = QString::fromUtf8(trimmed.left(256));
        callback(
            CapabilityStatus::Failed,
            detail.isEmpty()
                ? QStringLiteral("Hyprland IPC: resposta de dispatch vazia")
                : QStringLiteral("Hyprland IPC: resposta de dispatch inesperada: %1").arg(detail));
    });
}

void HyprlandBackend::initialize(std::function<void(CapabilityStatus)> callback) {
    m_capabilities.clear();
    m_version.clear();
    m_versionNumbers = {-1, -1, 0};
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
                QString error;
                const std::optional<std::array<int, 3>> numbers = parseVersion(payload, &error);
                if (!numbers.has_value()) {
                    m_lastError = error;
                    callback(CapabilityStatus::Unavailable);
                    return;
                }
                m_versionNumbers = *numbers;
                const QJsonObject object = QJsonDocument::fromJson(payload).object();
                const QString tag = optionalText(object.value(QStringLiteral("tag")));
                m_version = tag.isEmpty() ? QStringLiteral("%1.%2.%3")
                                                .arg((*numbers)[0])
                                                .arg((*numbers)[1])
                                                .arg((*numbers)[2])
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
                QList<WindowInfo> eligible;
                if (ok) {
                    for (const WindowInfo& window : parseWindows(payload, nullptr)) {
                        if (window.normalWindow && !window.transient) {
                            eligible.append(window);
                        }
                    }
                }
                callback({CapabilityStatus::Unsupported, message, eligible});
            });
}

void HyprlandBackend::setWritePocEnabledForTests(bool enabled) {
    // TEST-ONLY seam (A1): fake IPC is never proof of real compositor capability.
    m_writePocEnabledForTests = enabled;
}

void HyprlandBackend::captureLayout(std::function<void(BackendResult)> callback) {
    if (!m_writePocEnabledForTests) {
        diagnostics(QStringLiteral("Hyprland IPC: captura unverified, sem POC real comprovado "
                                   "neste compositor"),
                    std::move(callback));
        return;
    }
    // Mesmo com o seam de teste, a captura exige a versão documentada (>= 0.57).
    if (!supportsDispatch()) {
        callback({CapabilityStatus::Unsupported,
                  QStringLiteral("Hyprland IPC: captura POC exige versão >= 0.57"),
                  {}});
        return;
    }
    captureValidated(std::move(callback));
}

void HyprlandBackend::captureValidated(std::function<void(BackendResult)> callback) {
    listWindows([this, callback = std::move(callback)](BackendResult result) mutable {
        if (result.status != CapabilityStatus::Supported) {
            callback(std::move(result));
            return;
        }
        QList<WindowInfo> eligible;
        for (const WindowInfo& window : result.windows) {
            if (!window.normalWindow || window.transient) {
                continue;
            }
            WindowInfo mapped = window;
            // PID e índice de monitor são dados de sessão: não são identidade persistível.
            mapped.pid = -1;
            mapped.screen = -1;
            eligible.append(std::move(mapped));
        }
        result.windows = std::move(eligible);
        listDisplays([result, callback = std::move(callback)](BackendResult displays) mutable {
            if (displays.status != CapabilityStatus::Supported) {
                callback(std::move(displays));
                return;
            }
            result.displays = std::move(displays.displays);
            callback(std::move(result));
        });
    });
}

void HyprlandBackend::restoreLayout(const WindowLayout& layout,
                                    std::function<void(BackendResult)> callback) {
    if (!m_writePocEnabledForTests) {
        diagnostics(QStringLiteral("Hyprland IPC: restauro unverified, sem POC real comprovado "
                                   "neste compositor"),
                    std::move(callback));
        return;
    }
    if (!supportsDispatch()) {
        callback({CapabilityStatus::Unsupported,
                  QStringLiteral("Hyprland IPC: restauro POC exige versão >= 0.57"),
                  {}});
        return;
    }
    restoreValidated(layout, std::move(callback));
}

void HyprlandBackend::restoreValidated(const WindowLayout& layout,
                                       std::function<void(BackendResult)> callback) {
    if (!m_capabilities.contains(Capability::EnumerateWindows)) {
        callback({CapabilityStatus::Unavailable,
                  QStringLiteral("Hyprland IPC: backend não inicializado para restauro POC"),
                  {}});
        return;
    }

    // C1: preflight completo antes do primeiro envio - inventário atual.
    request(QByteArrayLiteral("j/clients"), [this, layout, callback = std::move(callback)](
                                                bool clientsOk,
                                                const QByteArray& clientsPayload) mutable {
        if (!clientsOk) {
            callback({CapabilityStatus::Failed,
                      QStringLiteral("Hyprland IPC: preflight de restauro falhou ao ler clientes"),
                      {}});
            return;
        }
        QString clientsError;
        const QList<WindowInfo> currentWindows = parseWindows(clientsPayload, &clientsError);
        if (!clientsError.isEmpty()) {
            callback({CapabilityStatus::Failed,
                      QStringLiteral("Hyprland IPC: preflight de restauro rejeitou clientes: %1")
                          .arg(clientsError),
                      {}});
            return;
        }

        request(QByteArrayLiteral("j/monitors"), [this, layout, currentWindows,
                                                  callback = std::move(callback)](
                                                     bool monitorsOk,
                                                     const QByteArray& monitorsPayload) mutable {
            if (!monitorsOk) {
                callback(
                    {CapabilityStatus::Failed,
                     QStringLiteral("Hyprland IPC: preflight de restauro falhou ao ler monitores"),
                     {}});
                return;
            }
            QString monitorsError;
            const QList<DisplayInfo> displays = parseDisplays(monitorsPayload, &monitorsError);
            if (!monitorsError.isEmpty()) {
                callback(
                    {CapabilityStatus::Failed,
                     QStringLiteral("Hyprland IPC: preflight de restauro rejeitou monitores: %1")
                         .arg(monitorsError),
                     {}});
                return;
            }
            QSet<QString> knownOutputs;
            knownOutputs.reserve(displays.size());
            for (const DisplayInfo& display : displays) {
                knownOutputs.insert(display.name);
            }

            request(QByteArrayLiteral("j/workspaces"), [this, layout, currentWindows, knownOutputs,
                                                        displays, callback = std::move(callback)](
                                                           bool workspacesOk,
                                                           const QByteArray&
                                                               workspacesPayload) mutable {
                if (!workspacesOk) {
                    callback({CapabilityStatus::Failed,
                              QStringLiteral("Hyprland IPC: preflight de restauro "
                                             "falhou ao ler workspaces"),
                              {}});
                    return;
                }
                QSet<QString> knownWorkspaces;
                QList<DisplayInfo> displayScratch = displays;
                QString workspacesError;
                if (!countWorkspaces(workspacesPayload, displayScratch, &workspacesError,
                                     &knownWorkspaces)) {
                    callback({CapabilityStatus::Failed,
                              QStringLiteral("Hyprland IPC: preflight de restauro "
                                             "rejeitou workspaces: %1")
                                  .arg(workspacesError),
                              {}});
                    return;
                }

                QHash<QString, const WindowInfo*> windowsById;
                windowsById.reserve(currentWindows.size());
                for (const WindowInfo& window : currentWindows) {
                    windowsById.insert(window.id, &window);
                }

                struct PlannedCommand {
                    QByteArray payload;
                    QString description;
                };
                QList<PlannedCommand> commands;
                commands.reserve(layout.windows.size() * 4);
                QSet<QString> targetedAddresses;

                // C1: valida tudo e constrói todos os comandos antes do primeiro
                // envio. Qualquer falha => zero dispatch.
                for (int i = 0; i < layout.windows.size(); ++i) {
                    const WindowRule& rule = layout.windows.at(i);
                    if (rule.windowId.isEmpty()) {
                        callback(
                            {CapabilityStatus::Failed,
                             QStringLiteral("Hyprland IPC: preflight de restauro rejeitou regra "
                                            "%1: janela não resolvida no inventário")
                                 .arg(i),
                             {}});
                        return;
                    }
                    const auto windowIt = windowsById.constFind(rule.windowId);
                    if (windowIt == windowsById.constEnd()) {
                        callback(
                            {CapabilityStatus::Failed,
                             QStringLiteral("Hyprland IPC: preflight de restauro rejeitou regra "
                                            "%1: janela resolvida %2 ausente do inventário")
                                 .arg(i)
                                 .arg(rule.windowId),
                             {}});
                        return;
                    }
                    const QString address = (*windowIt)->id; // endereço do inventário atual
                    if (targetedAddresses.contains(address)) {
                        callback(
                            {CapabilityStatus::Failed,
                             QStringLiteral("Hyprland IPC: preflight de restauro rejeitou regra "
                                            "%1: alvo duplicado %2")
                                 .arg(i)
                                 .arg(address),
                             {}});
                        return;
                    }
                    targetedAddresses.insert(address);

                    if (!rule.selector.outputName.isEmpty() &&
                        !knownOutputs.contains(rule.selector.outputName)) {
                        callback(
                            {CapabilityStatus::Failed,
                             QStringLiteral("Hyprland IPC: preflight de restauro rejeitou regra "
                                            "%1: monitor %2 ausente do inventário")
                                 .arg(i)
                                 .arg(rule.selector.outputName),
                             {}});
                        return;
                    }

                    if (rule.desktop >= 0) {
                        const QString workspace = QString::number(rule.desktop);
                        if (!knownWorkspaces.contains(workspace)) {
                            callback({CapabilityStatus::Failed,
                                      QStringLiteral("Hyprland IPC: preflight de restauro rejeitou "
                                                     "regra %1: workspace %2 ausente do inventário")
                                          .arg(i)
                                          .arg(workspace),
                                      {}});
                            return;
                        }
                    }

                    QString commandError;
                    const auto moveCmd = HyprlandCommandBuilder::moveAbsolute(
                        address, rule.x, rule.y, &commandError);
                    if (!moveCmd.has_value()) {
                        callback(
                            {CapabilityStatus::Failed,
                             QStringLiteral("Hyprland IPC: preflight de restauro rejeitou regra "
                                            "%1: geometria/comando inválido (%2)")
                                 .arg(i)
                                 .arg(commandError),
                             {}});
                        return;
                    }
                    commands.append(
                        {*moveCmd, QStringLiteral("regra %1 move %2").arg(i).arg(address)});

                    const auto resizeCmd = HyprlandCommandBuilder::resizePx(
                        address, rule.width, rule.height, &commandError);
                    if (!resizeCmd.has_value()) {
                        callback(
                            {CapabilityStatus::Failed,
                             QStringLiteral("Hyprland IPC: preflight de restauro rejeitou regra "
                                            "%1: geometria/comando inválido (%2)")
                                 .arg(i)
                                 .arg(commandError),
                             {}});
                        return;
                    }
                    commands.append(
                        {*resizeCmd, QStringLiteral("regra %1 resize %2").arg(i).arg(address)});

                    if (!rule.selector.outputName.isEmpty()) {
                        const auto monitorCmd = HyprlandCommandBuilder::moveToMonitor(
                            address, rule.selector.outputName, &commandError);
                        if (!monitorCmd.has_value()) {
                            callback({CapabilityStatus::Failed,
                                      QStringLiteral("Hyprland IPC: preflight de restauro rejeitou "
                                                     "regra %1: monitor inválido (%2)")
                                          .arg(i)
                                          .arg(commandError),
                                      {}});
                            return;
                        }
                        commands.append({*monitorCmd, QStringLiteral("regra %1 monitor %2")
                                                          .arg(i)
                                                          .arg(rule.selector.outputName)});
                    }

                    if (rule.desktop >= 0) {
                        const QString workspace = QString::number(rule.desktop);
                        const auto workspaceCmd = HyprlandCommandBuilder::moveToWorkspace(
                            address, workspace, &commandError);
                        if (!workspaceCmd.has_value()) {
                            callback({CapabilityStatus::Failed,
                                      QStringLiteral("Hyprland IPC: preflight de restauro rejeitou "
                                                     "regra %1: workspace inválida (%2)")
                                          .arg(i)
                                          .arg(commandError),
                                      {}});
                            return;
                        }
                        commands.append(
                            {*workspaceCmd,
                             QStringLiteral("regra %1 workspace %2").arg(i).arg(workspace)});
                    }
                }

                if (commands.isEmpty()) {
                    callback({CapabilityStatus::Supported, {}, {}});
                    return;
                }

                // C1: execução sequencial após preflight completo. Falha após
                // primeiro envio => parar, reportar parcial, sem rollback.
                auto completed = std::make_shared<int>(0);
                auto commandsPtr = std::make_shared<QList<PlannedCommand>>(std::move(commands));
                auto sendNext = std::make_shared<std::function<void(int)>>();
                *sendNext = [this, callback, completed, commandsPtr, sendNext](int index) {
                    if (index >= commandsPtr->size()) {
                        callback({CapabilityStatus::Supported, {}, {}});
                        return;
                    }
                    const PlannedCommand planned = commandsPtr->at(index);
                    dispatch(planned.payload, [callback, completed, commandsPtr, sendNext, index,
                                               planned](CapabilityStatus status,
                                                        const QString& error) {
                        if (status != CapabilityStatus::Supported) {
                            callback({CapabilityStatus::Failed,
                                      QStringLiteral("Hyprland IPC: restauro POC falha parcial, "
                                                     "sem rollback: %1 de %2 comandos concluídos; "
                                                     "falhou %3 (%4): %5")
                                          .arg(*completed)
                                          .arg(commandsPtr->size())
                                          .arg(index + 1)
                                          .arg(planned.description)
                                          .arg(error.isEmpty() ? QStringLiteral("erro desconhecido")
                                                               : error),
                                      {}});
                            return;
                        }
                        ++(*completed);
                        (*sendNext)(index + 1);
                    });
                };
                (*sendNext)(0);
            });
        });
    });
}
