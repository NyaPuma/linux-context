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
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <unistd.h>
#include <utility>

namespace {

constexpr int kTimeoutMs = 1500;
constexpr qsizetype kMaxPayloadBytes = static_cast<qsizetype>(4) * 1024 * 1024;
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

// Hyprland address: "0x" followed by 1 to 16 hexadecimal digits.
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

// reason: complex validation/dispatch flow; extracted helpers would obscure behavior
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
QList<WindowInfo> parseWindows(const QByteArray& payload, QString* error) {
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(payload, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isArray()) {
        setError(error, QStringLiteral("invalid Hyprland clients list"));
        return {};
    }
    const QJsonArray clients = document.array();
    if (clients.size() > kMaxItems) {
        setError(error, QStringLiteral("too many Hyprland clients"));
        return {};
    }
    QSet<QString> addresses;
    QList<WindowInfo> windows;
    for (const QJsonValue value : clients) {
        if (!value.isObject()) {
            setError(error, QStringLiteral("invalid Hyprland client"));
            return {};
        }
        const QJsonObject client = value.toObject();
        WindowInfo info;
        // The address identifies the window only in this session; never persisted as a key.
        if (!readText(client.value(QStringLiteral("address")), &info.id) ||
            !validAddress(info.id)) {
            setError(error, QStringLiteral("invalid Hyprland window address"));
            return {};
        }
        if (addresses.contains(info.id)) {
            setError(error, QStringLiteral("duplicate Hyprland window address"));
            return {};
        }
        addresses.insert(info.id);

        QString className;
        if (!readText(client.value(QStringLiteral("class")), &className) ||
            !readText(client.value(QStringLiteral("title")), &info.title)) {
            setError(error, QStringLiteral("invalid Hyprland window identity"));
            return {};
        }
        // Hyprland exposes only "class": do not invent instance or desktopFileName.
        info.resourceClass = className;
        info.resourceName = className;
        info.appId = className;

        const QJsonValue workspace = client.value(QStringLiteral("workspace"));
        if (!workspace.isObject() || !readInt(workspace.toObject().value(QStringLiteral("id")), 0,
                                              kMaxCoordinate, &info.desktop)) {
            setError(error, QStringLiteral("invalid Hyprland window workspace"));
            return {};
        }
        if (!readText(client.value(QStringLiteral("monitorName")), &info.outputName)) {
            setError(error, QStringLiteral("invalid Hyprland window monitor"));
            return {};
        }
        const QJsonValue mapped = client.value(QStringLiteral("mapped"));
        const QJsonValue hidden = client.value(QStringLiteral("hidden"));
        if (!mapped.isBool() || !hidden.isBool()) {
            setError(error, QStringLiteral("invalid Hyprland window state"));
            return {};
        }
        if (!readGeometry(client, &info.geometry)) {
            setError(error, QStringLiteral("invalid Hyprland window geometry"));
            return {};
        }
        const QJsonValue monitor = client.value(QStringLiteral("monitor"));
        if (!monitor.isUndefined() && !monitor.isNull() &&
            !readInt(monitor, 0, kMaxCoordinate, &info.screen)) {
            setError(error, QStringLiteral("invalid Hyprland monitor index"));
            return {};
        }
        const QJsonValue pid = client.value(QStringLiteral("pid"));
        if (!pid.isUndefined() && !pid.isNull() && !readInt(pid, 0, 100000000, &info.pid)) {
            setError(error, QStringLiteral("invalid Hyprland window PID"));
            return {};
        }
        // Unmapped/hidden windows are not eligible for capture.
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
        setError(error, QStringLiteral("invalid Hyprland monitors inventory"));
        return {};
    }
    const QJsonArray monitors = document.array();
    if (monitors.size() > kMaxItems) {
        setError(error, QStringLiteral("too many Hyprland monitors"));
        return {};
    }
    QSet<QString> names;
    QList<DisplayInfo> displays;
    for (const QJsonValue value : monitors) {
        if (!value.isObject()) {
            setError(error, QStringLiteral("invalid Hyprland monitor"));
            return {};
        }
        const QJsonObject monitor = value.toObject();
        DisplayInfo display;
        if (!readText(monitor.value(QStringLiteral("name")), &display.name)) {
            setError(error, QStringLiteral("invalid Hyprland monitor name"));
            return {};
        }
        if (names.contains(display.name)) {
            setError(error, QStringLiteral("duplicate Hyprland monitor name"));
            return {};
        }
        names.insert(display.name);
        // Without proof of monitor identity, serial stays empty.
        if (!readInt(monitor.value(QStringLiteral("width")), 1, kMaxCoordinate, &display.width) ||
            !readInt(monitor.value(QStringLiteral("height")), 1, kMaxCoordinate, &display.height)) {
            setError(error, QStringLiteral("invalid Hyprland monitor dimensions"));
            return {};
        }
        const QJsonValue scale = monitor.value(QStringLiteral("scale"));
        if (!scale.isDouble()) {
            setError(error, QStringLiteral("invalid Hyprland monitor scale"));
            return {};
        }
        display.scale = scale.toDouble();
        if (!std::isfinite(display.scale) || display.scale <= 0.0 || display.scale > 100.0) {
            setError(error, QStringLiteral("invalid Hyprland monitor scale"));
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
        setError(error, QStringLiteral("unreadable Hyprland version"));
        return std::nullopt;
    }
    const QJsonObject object = document.object();
    int major = 0;
    int minor = 0;
    int patch = 0;
    if (!readInt(object.value(QStringLiteral("major")), 0, kMaxVersionPart, &major) ||
        !readInt(object.value(QStringLiteral("minor")), 0, kMaxVersionPart, &minor)) {
        setError(error, QStringLiteral("unreadable Hyprland version"));
        return std::nullopt;
    }
    const QJsonValue patchValue = object.value(QStringLiteral("patch"));
    if (!patchValue.isUndefined() && !patchValue.isNull() &&
        !readInt(patchValue, 0, kMaxVersionPart, &patch)) {
        setError(error, QStringLiteral("unreadable Hyprland version"));
        return std::nullopt;
    }
    return std::array<int, 3>{major, minor, patch};
}

bool countWorkspaces(const QByteArray& payload, QList<DisplayInfo>& displays, QString* error,
                     QSet<QString>* workspaceNames = nullptr) {
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(payload, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isArray()) {
        setError(error, QStringLiteral("invalid Hyprland workspaces list"));
        return false;
    }
    const QJsonArray workspaces = document.array();
    if (workspaces.size() > kMaxItems) {
        setError(error, QStringLiteral("too many Hyprland workspaces"));
        return false;
    }
    QSet<int> ids;
    for (const QJsonValue value : workspaces) {
        if (!value.isObject()) {
            setError(error, QStringLiteral("invalid Hyprland workspace"));
            return false;
        }
        const QJsonObject workspace = value.toObject();
        int id = -1;
        if (!readInt(workspace.value(QStringLiteral("id")), 0, kMaxCoordinate, &id)) {
            setError(error, QStringLiteral("invalid Hyprland workspace id"));
            return false;
        }
        if (ids.contains(id)) {
            setError(error, QStringLiteral("duplicate Hyprland workspace id"));
            return false;
        }
        ids.insert(id);
        QString name;
        QString output;
        if (!readText(workspace.value(QStringLiteral("name")), &name) ||
            !readText(workspace.value(QStringLiteral("monitor")), &output)) {
            setError(error, QStringLiteral("invalid Hyprland workspace"));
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
            setError(error, QStringLiteral("Hyprland workspace has no known monitor"));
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
        signature.contains(QStringLiteral(".."))) { // '.' is allowed, but '..' traverses the path.
        return false;
    }
    return std::ranges::all_of(signature, [](const QChar ch) {
        const ushort code = ch.unicode();
        return (code >= 'A' && code <= 'Z') || (code >= 'a' && code <= 'z') ||
               (code >= '0' && code <= '9') || code == '_' || code == '.' || code == '-';
    });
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
    auto timeout = std::make_unique<QTimer>(this);
    timeout->setSingleShot(true);
    m_timeout = timeout.release();
    connect(m_timeout, &QTimer::timeout, this,
            [this] { failAll(QStringLiteral("Hyprland IPC: timeout")); });
}

HyprlandBackend::~HyprlandBackend() {
    cancelAll(QStringLiteral("Hyprland IPC: backend destroyed"));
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
    // abort() may emit synchronous signals: disconnect them first to avoid re-entering failAll().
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
    // The payload may be m_buffer itself: move before clearing so it is not emptied.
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
        failAll(QStringLiteral("Hyprland IPC: response too large"));
        return;
    }
    m_buffer.append(chunk);
}

void HyprlandBackend::finishResponse() {
    if (!m_current.has_value()) {
        return;
    }
    if (m_buffer.isEmpty()) {
        failAll(QStringLiteral("Hyprland IPC: connection closed without response"));
        return;
    }
    // hyprctl treats any response starting with "error:" as a failure.
    if (m_buffer.startsWith("error:")) {
        const QByteArray detail = m_buffer.mid(6).trimmed();
        failAll(
            QStringLiteral("Hyprland IPC: %1")
                .arg(QString::fromUtf8(detail.isEmpty() ? QByteArrayLiteral("error") : detail)));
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
        failAll(QStringLiteral("Hyprland IPC: failed to write request"));
        return;
    }
    m_timeout->start(kTimeoutMs);
}

void HyprlandBackend::openSocket() {
    closeSocket();
    m_buffer.clear();
    auto socket = std::make_unique<QLocalSocket>(this);
    m_socket = socket.release();
    connect(m_socket, &QLocalSocket::connected, this, [this] { writeRequest(); });
    connect(m_socket, &QLocalSocket::readyRead, this, [this] { readResponse(); });
    connect(m_socket, &QLocalSocket::errorOccurred, this,
            [this](QLocalSocket::LocalSocketError error) {
                if (error == QLocalSocket::PeerClosedError) {
                    return; // fim de fluxo normal: tratado em disconnected()
                }
                // The connection may fail before connected(): m_current is still empty.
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
        failAll(QStringLiteral("Hyprland IPC: socket is invalid or missing"));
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
    // Documented and conservative policy: >= 0.57, without claiming the first real version.
    const int major = m_versionNumbers.at(0);
    const int minor = m_versionNumbers.at(1);
    return major > 0 || (major == 0 && minor >= kMinDispatchMinor);
}

void HyprlandBackend::dispatch(const QByteArray& payload, DispatchCallback callback) {
    if (!callback) {
        return;
    }
    if (!supportsDispatch()) {
        callback(CapabilityStatus::Unsupported,
                 QStringLiteral("Hyprland IPC: dispatch requires version >= 0.57"));
        return;
    }
    // Internal path: accepts only the builder form, never Lua or an arbitrary dispatcher.
    if (payload.isEmpty() || !payload.startsWith(kDispatchPrefix) || payload.contains(';') ||
        payload.contains('\n') || payload.contains('\r')) {
        callback(CapabilityStatus::Failed,
                 QStringLiteral("Hyprland IPC: invalid dispatch command"));
        return;
    }
    request(payload, [this, callback = std::move(callback)](bool ok, const QByteArray& response) {
        if (!ok) {
            callback(CapabilityStatus::Failed, m_lastError.isEmpty()
                                                   ? QStringLiteral("Hyprland IPC: dispatch failed")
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
                ? QStringLiteral("Hyprland IPC: empty dispatch response")
                : QStringLiteral("Hyprland IPC: unexpected dispatch response: %1").arg(detail));
    });
}

void HyprlandBackend::initialize(std::function<void(CapabilityStatus)> callback) {
    m_capabilities.clear();
    m_version.clear();
    m_versionNumbers = {-1, -1, 0};
    m_lastError.clear();
    m_socketPath = socketPath();
    if (m_socketPath.isEmpty()) {
        failAll(QStringLiteral("HYPRLAND_INSTANCE_SIGNATURE/XDG_RUNTIME_DIR missing or invalid"));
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
                    m_lastError = std::move(error);
                    callback(CapabilityStatus::Unavailable);
                    return;
                }
                m_versionNumbers = *numbers;
                const QJsonObject object = QJsonDocument::fromJson(payload).object();
                const QString tag = optionalText(object.value(QStringLiteral("tag")));
                m_version = tag.isEmpty() ? QStringLiteral("%1.%2.%3")
                                                .arg(numbers->at(0))
                                                .arg(numbers->at(1))
                                                .arg(numbers->at(2))
                                          : tag;
                m_capabilities = {Capability::EnumerateWindows, Capability::IdentifyDisplays};
                callback(CapabilityStatus::Supported);
            });
}

void HyprlandBackend::listWindows(std::function<void(BackendResult)> callback) {
    if (!m_capabilities.contains(Capability::EnumerateWindows)) {
        callback({
            CapabilityStatus::Unavailable,
            QStringLiteral("Hyprland backend not initialized"),
            {},
        });
        return;
    }
    request(QByteArrayLiteral("j/clients"),
            [callback = std::move(callback)](bool ok, const QByteArray& payload) {
                if (!ok) {
                    callback({
                        CapabilityStatus::Failed,
                        QStringLiteral("Hyprland IPC: could not ler clientes"),
                        {},
                    });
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
        callback({
            CapabilityStatus::Unavailable,
            QStringLiteral("Hyprland backend not initialized"),
            {},
        });
        return;
    }
    request(QByteArrayLiteral("j/monitors"),
            [this, callback = std::move(callback)](bool ok, const QByteArray& payload) mutable {
                if (!ok) {
                    callback({
                        CapabilityStatus::Failed,
                        QStringLiteral("Hyprland IPC: could not ler monitores"),
                        {},
                    });
                    return;
                }
                QString error;
                QList<DisplayInfo> displays = parseDisplays(payload, &error);
                if (!error.isEmpty()) {
                    callback({CapabilityStatus::Failed, error, {}});
                    return;
                }
                // One request at a time: workspaces are only requested after monitors.
                request(QByteArrayLiteral("j/workspaces"),
                        [callback = std::move(callback),
                         displays](bool workspacesOk, const QByteArray& workspaces) mutable {
                            if (!workspacesOk) {
                                callback({
                                    CapabilityStatus::Failed,
                                    QStringLiteral("Hyprland IPC: could not ler workspaces"),
                                    {},
                                });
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
        diagnostics(QStringLiteral("Hyprland IPC: capture unverified, no real POC proven "
                                   "on this compositor"),
                    std::move(callback));
        return;
    }
    // Even with the test seam, capture requires the documented version (>= 0.57).
    if (!supportsDispatch()) {
        callback({
            CapabilityStatus::Unsupported,
            QStringLiteral("Hyprland IPC: POC capture requires version >= 0.57"),
            {},
        });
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
            // PID and monitor index are session data: not persistent identity.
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
        diagnostics(QStringLiteral("Hyprland IPC: restore unverified, no real POC proven "
                                   "on this compositor"),
                    std::move(callback));
        return;
    }
    if (!supportsDispatch()) {
        callback({
            CapabilityStatus::Unsupported,
            QStringLiteral("Hyprland IPC: POC restore requires version >= 0.57"),
            {},
        });
        return;
    }
    restoreValidated(layout, std::move(callback));
}

namespace {

struct PlannedHyprlandCommand {
    QByteArray payload;
    QString description;
};

bool appendHyprlandGeometryCommands(const WindowRule& rule, int index, const QString& address,
                                    QList<PlannedHyprlandCommand>* commands, QString* error) {
    QString commandError;
    const auto moveCmd =
        HyprlandCommandBuilder::moveAbsolute(address, rule.x, rule.y, &commandError);
    if (!moveCmd.has_value()) {
        *error =
            QStringLiteral(
                "Hyprland IPC: restore preflight rejected rule %1: invalid geometry/command (%2)")
                .arg(index)
                .arg(commandError);
        return false;
    }
    commands->append({*moveCmd, QStringLiteral("rule %1 move %2").arg(index).arg(address)});

    const auto resizeCmd =
        HyprlandCommandBuilder::resizePx(address, rule.width, rule.height, &commandError);
    if (!resizeCmd.has_value()) {
        *error =
            QStringLiteral(
                "Hyprland IPC: restore preflight rejected rule %1: invalid geometry/command (%2)")
                .arg(index)
                .arg(commandError);
        return false;
    }
    commands->append({*resizeCmd, QStringLiteral("rule %1 resize %2").arg(index).arg(address)});
    return true;
}

// reason: internal helper/signature order is stable
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
bool appendHyprlandPlacementCommands(const WindowRule& rule, int index, const QString& address,
                                     [[maybe_unused]] const QSet<QString>& knownOutputs,
                                     [[maybe_unused]] const QSet<QString>& knownWorkspaces,
                                     QList<PlannedHyprlandCommand>* commands, QString* error) {
    QString commandError;
    if (!rule.selector.outputName.isEmpty()) {
        const auto monitorCmd =
            HyprlandCommandBuilder::moveToMonitor(address, rule.selector.outputName, &commandError);
        if (!monitorCmd.has_value()) {
            *error = QStringLiteral(
                         "Hyprland IPC: restore preflight rejected rule %1: monitor invalid (%2)")
                         .arg(index)
                         .arg(commandError);
            return false;
        }
        commands->append({
            *monitorCmd,
            QStringLiteral("rule %1 monitor %2").arg(index).arg(rule.selector.outputName),
        });
    }

    if (rule.desktop >= 0) {
        const QString workspace = QString::number(rule.desktop);
        const auto workspaceCmd =
            HyprlandCommandBuilder::moveToWorkspace(address, workspace, &commandError);
        if (!workspaceCmd.has_value()) {
            *error = QStringLiteral(
                         "Hyprland IPC: restore preflight rejected rule %1: workspace invalid (%2)")
                         .arg(index)
                         .arg(commandError);
            return false;
        }
        commands->append(
            {*workspaceCmd, QStringLiteral("rule %1 workspace %2").arg(index).arg(workspace)});
    }
    return true;
}

bool validateHyprlandRuleTarget(const WindowRule& rule, int index,
                                const QHash<QString, const WindowInfo*>& windowsById,
                                const QSet<QString>& knownOutputs,
                                const QSet<QString>& knownWorkspaces,
                                QSet<QString>* targetedAddresses, QString* address,
                                QString* error) {
    if (rule.windowId.isEmpty()) {
        *error = QStringLiteral("Hyprland IPC: restore preflight rejected rule %1: window not "
                                "resolved in inventory")
                     .arg(index);
        return false;
    }
    const auto windowIt = windowsById.constFind(rule.windowId);
    if (windowIt == windowsById.constEnd()) {
        *error = QStringLiteral("Hyprland IPC: restore preflight rejected rule %1: resolved window "
                                "%2 missing from inventory")
                     .arg(index)
                     .arg(rule.windowId);
        return false;
    }
    *address = (*windowIt)->id;
    if (targetedAddresses->contains(*address)) {
        *error =
            QStringLiteral("Hyprland IPC: restore preflight rejected rule %1: duplicate target %2")
                .arg(index)
                .arg(*address);
        return false;
    }
    targetedAddresses->insert(*address);

    if (!rule.selector.outputName.isEmpty() && !knownOutputs.contains(rule.selector.outputName)) {
        *error = QStringLiteral("Hyprland IPC: restore preflight rejected rule %1: monitor %2 "
                                "missing from inventory")
                     .arg(index)
                     .arg(rule.selector.outputName);
        return false;
    }
    if (rule.desktop >= 0) {
        const QString workspace = QString::number(rule.desktop);
        if (!knownWorkspaces.contains(workspace)) {
            *error = QStringLiteral("Hyprland IPC: restore preflight rejected rule %1: workspace "
                                    "%2 missing from inventory")
                         .arg(index)
                         .arg(workspace);
            return false;
        }
    }
    return true;
}

bool buildHyprlandRestoreCommands(const WindowLayout& layout,
                                  const QList<WindowInfo>& currentWindows,
                                  const QSet<QString>& knownOutputs,
                                  const QSet<QString>& knownWorkspaces,
                                  QList<PlannedHyprlandCommand>* commands, QString* error) {
    QHash<QString, const WindowInfo*> windowsById;
    windowsById.reserve(currentWindows.size());
    for (const WindowInfo& window : currentWindows) {
        windowsById.insert(window.id, &window);
    }

    commands->reserve(layout.windows.size() * 4);
    QSet<QString> targetedAddresses;
    for (int i = 0; i < layout.windows.size(); ++i) {
        const WindowRule& rule = layout.windows.at(i);
        QString address;
        if (!validateHyprlandRuleTarget(rule, i, windowsById, knownOutputs, knownWorkspaces,
                                        &targetedAddresses, &address, error) ||
            !appendHyprlandGeometryCommands(rule, i, address, commands, error) ||
            !appendHyprlandPlacementCommands(rule, i, address, knownOutputs, knownWorkspaces,
                                             commands, error)) {
            return false;
        }
    }
    return true;
}

} // namespace

// reason: complex validation/dispatch flow; extracted helpers would obscure behavior
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void HyprlandBackend::restoreValidated(const WindowLayout& layout,
                                       std::function<void(BackendResult)> callback) {
    if (!m_capabilities.contains(Capability::EnumerateWindows)) {
        callback({
            CapabilityStatus::Unavailable,
            QStringLiteral("Hyprland IPC: backend not initialized for POC restore"),
            {},
        });
        return;
    }

    // C1: full preflight before the first send - current inventory.
    // reason: complex validation/dispatch flow; extracted helpers would obscure behavior
    // NOLINTNEXTLINE(readability-function-cognitive-complexity)
    request(QByteArrayLiteral("j/clients"), [this, layout, callback = std::move(callback)](
                                                bool clientsOk,
                                                const QByteArray& clientsPayload) mutable {
        if (!clientsOk) {
            callback({
                CapabilityStatus::Failed,
                QStringLiteral("Hyprland IPC: restore preflight failed to read clients"),
                {},
            });
            return;
        }
        QString clientsError;
        const QList<WindowInfo> currentWindows = parseWindows(clientsPayload, &clientsError);
        if (!clientsError.isEmpty()) {
            callback({
                CapabilityStatus::Failed,
                QStringLiteral("Hyprland IPC: restore preflight rejected clients: %1")
                    .arg(clientsError),
                {},
            });
            return;
        }

        request(QByteArrayLiteral("j/monitors"), [this, layout, currentWindows,
                                                  callback = std::move(callback)](
                                                     bool monitorsOk,
                                                     const QByteArray& monitorsPayload) mutable {
            if (!monitorsOk) {
                callback({
                    CapabilityStatus::Failed,
                    QStringLiteral("Hyprland IPC: restore preflight failed to read monitors"),
                    {},
                });
                return;
            }
            QString monitorsError;
            const QList<DisplayInfo> displays = parseDisplays(monitorsPayload, &monitorsError);
            if (!monitorsError.isEmpty()) {
                callback({
                    CapabilityStatus::Failed,
                    QStringLiteral("Hyprland IPC: restore preflight rejected monitors: %1")
                        .arg(monitorsError),
                    {},
                });
                return;
            }
            QSet<QString> knownOutputs;
            knownOutputs.reserve(displays.size());
            for (const DisplayInfo& display : displays) {
                knownOutputs.insert(display.name);
            }

            request(QByteArrayLiteral("j/workspaces"),
                    [this, layout, currentWindows, knownOutputs, displays,
                     callback = std::move(callback)](bool workspacesOk,
                                                     const QByteArray& workspacesPayload) mutable {
                        if (!workspacesOk) {
                            callback({
                                CapabilityStatus::Failed,
                                QStringLiteral("Hyprland IPC: restore preflight "
                                               "failed to read workspaces"),
                                {},
                            });
                            return;
                        }
                        QSet<QString> knownWorkspaces;
                        QList<DisplayInfo> displayScratch = displays;
                        QString workspacesError;
                        if (!countWorkspaces(workspacesPayload, displayScratch, &workspacesError,
                                             &knownWorkspaces)) {
                            callback({
                                CapabilityStatus::Failed,
                                QStringLiteral("Hyprland IPC: restore preflight "
                                               "rejected workspaces: %1")
                                    .arg(workspacesError),
                                {},
                            });
                            return;
                        }

                        QList<PlannedHyprlandCommand> commands;
                        QString planError;
                        if (!buildHyprlandRestoreCommands(layout, currentWindows, knownOutputs,
                                                          knownWorkspaces, &commands, &planError)) {
                            callback({CapabilityStatus::Failed, planError, {}});
                            return;
                        }

                        if (commands.isEmpty()) {
                            callback({CapabilityStatus::Supported, {}, {}});
                            return;
                        }

                        // C1: sequential execution after full preflight. Failed after
                        // first dispatch => stop, report partial, no rollback.
                        auto completed = std::make_shared<int>(0);
                        auto commandsPtr =
                            std::make_shared<QList<PlannedHyprlandCommand>>(std::move(commands));
                        auto sendNext = std::make_shared<std::function<void(int)>>();
                        *sendNext = [this, callback, completed, commandsPtr, sendNext](int index) {
                            if (index >= commandsPtr->size()) {
                                callback({CapabilityStatus::Supported, {}, {}});
                                return;
                            }
                            const PlannedHyprlandCommand planned = commandsPtr->at(index);
                            dispatch(planned.payload, [callback, completed, commandsPtr, sendNext,
                                                       index, planned](CapabilityStatus status,
                                                                       const QString& error) {
                                if (status != CapabilityStatus::Supported) {
                                    callback({
                                        CapabilityStatus::Failed,
                                        QStringLiteral("Hyprland IPC: restore POC partial failure, "
                                                       "no rollback: %1 of %2 commands completed; "
                                                       "command %3 (%4) failed: %5")
                                            .arg(*completed)
                                            .arg(commandsPtr->size())
                                            .arg(index + 1)
                                            .arg(planned.description)
                                            .arg(error.isEmpty() ? QStringLiteral("unknown error")
                                                                 : error),
                                        {},
                                    });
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
