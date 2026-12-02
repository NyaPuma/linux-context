#include "infrastructure/sway/sway_backend.h"

#include <QByteArrayView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QLatin1Char>
#include <QLocalSocket>
#include <QRect>
#include <QStringList>
#include <QTimer>
#include <QtNumeric>
#include <cmath>
#include <optional>
#include <utility>

namespace {

constexpr int kTimeoutMs = 1500;
constexpr quint32 kMaxPayloadBytes = 4U * 1024U * 1024U;
constexpr int kMaxNodes = 5000;
constexpr int kMaxDepth = 32;
constexpr int kMaxItems = 2000;
constexpr qsizetype kMaxTextBytes = 4096;
constexpr qsizetype kHeaderSize = 14;
constexpr double kMaxSafeInteger = 9007199254740991.0; // 2^53 - 1
constexpr double kMaxVersionPart = 1000.0;

quint32 readU32(const QByteArray& data, qsizetype offset) {
    quint32 value = 0;
    for (int i = 0; i < 4; ++i) {
        value |= static_cast<quint32>(static_cast<quint8>(data.at(offset + i))) << (8 * i);
    }
    return value;
}

// Caminho de socket é dados não fiáveis: apenas absoluto, curto e sem travessia de directório.
bool validSocketPath(const QString& path) {
    if (path.isEmpty() || path.size() > 4096 || !path.startsWith(QLatin1Char('/')) ||
        path.contains(QChar(0))) {
        return false;
    }
    return !path.split(QLatin1Char('/'), Qt::SkipEmptyParts).contains(QStringLiteral(".."));
}

std::optional<double> readFiniteNumber(const QJsonValue& value) {
    if (!value.isDouble()) {
        return std::nullopt;
    }
    const double number = value.toDouble();
    if (!std::isfinite(number)) {
        return std::nullopt;
    }
    return number;
}

// Regra explícita: fração finita => qRound; nunca static_cast<int> silencioso em double arbitrário.
std::optional<int> readRoundedInt(const QJsonValue& value, int min, int max) {
    const auto number = readFiniteNumber(value);
    if (!number.has_value()) {
        return std::nullopt;
    }
    if (*number < static_cast<double>(min) || *number > static_cast<double>(max)) {
        return std::nullopt;
    }
    const int rounded = qRound(*number);
    if (rounded < min || rounded > max) {
        return std::nullopt;
    }
    return rounded;
}

bool saneVersionPart(const QJsonValue& value) {
    if (!value.isDouble()) {
        return false;
    }
    const double number = value.toDouble();
    return std::isfinite(number) && number >= 0.0 && number <= kMaxVersionPart &&
           number == std::floor(number);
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

bool idToString(const QJsonValue& value, QString& id) {
    if (value.isString()) {
        if (!textOf(value, id)) {
            return false;
        }
        for (const QChar character : id) {
            if (!character.isDigit()) {
                return false;
            }
        }
        return true;
    }
    if (!value.isDouble()) {
        return false;
    }
    const double number = value.toDouble();
    if (!std::isfinite(number) || number < 0.0 || number > kMaxSafeInteger ||
        number != std::floor(number)) {
        return false;
    }
    id = QString::number(static_cast<qint64>(number));
    return true;
}

void setError(QString* error, const QString& message) {
    if (error != nullptr) {
        *error = message;
    }
}

std::optional<QRect> rectOf(const QJsonObject& node) {
    const QJsonValue rectValue = node.value(QStringLiteral("rect"));
    if (!rectValue.isObject()) {
        return std::nullopt;
    }
    const QJsonObject rect = rectValue.toObject();
    const auto x = readRoundedInt(rect.value(QStringLiteral("x")), -1000000, 1000000);
    const auto y = readRoundedInt(rect.value(QStringLiteral("y")), -1000000, 1000000);
    const auto width = readRoundedInt(rect.value(QStringLiteral("width")), 1, 1000000);
    const auto height = readRoundedInt(rect.value(QStringLiteral("height")), 1, 1000000);
    if (!x.has_value() || !y.has_value() || !width.has_value() || !height.has_value()) {
        return std::nullopt;
    }
    return QRect(*x, *y, *width, *height);
}

std::optional<QString> nonEmptyString(const QJsonValue& value) {
    if (!value.isString()) {
        return std::nullopt;
    }
    const QString text = value.toString();
    if (text.isEmpty() || text.size() > kMaxTextBytes) {
        return std::nullopt;
    }
    return text;
}

int readPid(const QJsonValue& value) {
    const auto number = readFiniteNumber(value);
    if (!number.has_value() || *number != std::floor(*number) || *number < 1.0 ||
        *number > 2147483647.0) {
        return -1;
    }
    return static_cast<int>(*number);
}

bool isTransientValue(const QJsonValue& value) {
    if (value.isUndefined() || value.isNull()) {
        return false;
    }
    if (value.isDouble()) {
        return std::isfinite(value.toDouble());
    }
    if (value.isString()) {
        return !value.toString().isEmpty();
    }
    // protocol: bool false means not transient; bool true is transient when present.
    if (value.isBool()) {
        return value.toBool();
    }
    // non-scalar (object/array) presence is treated as transient (fail-closed/conservative).
    if (value.isObject() || value.isArray()) {
        return true;
    }
    return false;
}

bool isTransientNode(const QJsonObject& node, const QJsonObject& properties) {
    if (isTransientValue(node.value(QStringLiteral("transient_for"))) ||
        isTransientValue(properties.value(QStringLiteral("transient_for")))) {
        return true;
    }
    const QJsonValue windowType = node.value(QStringLiteral("window_type"));
    if (windowType.isUndefined() || windowType.isNull()) {
        return false;
    }
    if (!windowType.isString()) {
        return true;
    }
    // Strict allowlist: only "normal" is proven safe to manage/restore.
    // Unknown/future window_type values are excluded (fail-closed) until protocol-backed.
    const QString type = windowType.toString().toLower();
    return type != QStringLiteral("normal");
}

void collectWindows(const QJsonObject& node, int desktop, int screen, const QString& outputName,
                    QList<WindowInfo>& windows, int depth, int& visited, bool& invalidId,
                    bool& invalidGeometry, bool& invalidWorkspace) {
    if (depth > kMaxDepth || visited > kMaxNodes || invalidId || invalidGeometry ||
        invalidWorkspace) {
        return;
    }
    ++visited;

    const QString type = node.value(QStringLiteral("type")).toString();
    int nextDesktop = desktop;
    int nextScreen = screen;
    QString nextOutput = outputName;
    if (type == QStringLiteral("output")) {
        nextScreen = screen + 1;
        nextOutput = node.value(QStringLiteral("name")).toString();
    } else if (type == QStringLiteral("workspace")) {
        const QJsonValue numValue = node.value(QStringLiteral("num"));
        if (!numValue.isUndefined() && !numValue.isNull()) {
            if (!numValue.isDouble()) {
                invalidWorkspace = true;
                return;
            }
            const auto numNumber = readFiniteNumber(numValue);
            if (!numNumber.has_value() || *numNumber != std::floor(*numNumber) ||
                *numNumber < -1.0 || *numNumber > 1000000.0) {
                invalidWorkspace = true;
                return;
            }
            const int number = static_cast<int>(*numNumber);
            if (number >= 0) {
                nextDesktop = number;
            }
        }
        const QString workspaceOutput = node.value(QStringLiteral("output")).toString();
        if (!workspaceOutput.isEmpty()) {
            nextOutput = workspaceOutput;
        }
    }

    const bool isWindowNode =
        type == QStringLiteral("con") || type == QStringLiteral("floating_con");
    const QJsonValue windowValue = node.value(QStringLiteral("window"));
    const bool hasWindowSignal =
        (windowValue.isDouble() && std::isfinite(windowValue.toDouble())) ||
        node.value(QStringLiteral("window_properties")).isObject() ||
        node.value(QStringLiteral("app_id")).isString();
    if (isWindowNode && hasWindowSignal) {
        const QJsonObject properties =
            node.value(QStringLiteral("window_properties")).isObject()
                ? node.value(QStringLiteral("window_properties")).toObject()
                : QJsonObject{};
        const auto appIdValue = nonEmptyString(node.value(QStringLiteral("app_id")));
        const auto classValue = nonEmptyString(properties.value(QStringLiteral("class")));
        const auto instanceValue = nonEmptyString(properties.value(QStringLiteral("instance")));
        const bool hasUsefulIdentity =
            appIdValue.has_value() || classValue.has_value() || instanceValue.has_value();
        if (hasUsefulIdentity && !isTransientNode(node, properties)) {
            WindowInfo info;
            // ID do contentor Sway é válido apenas nesta sessão; nunca é usado como chave
            // persistida.
            if (!idToString(node.value(QStringLiteral("id")), info.id)) {
                invalidId = true;
                return;
            }
            const auto geometry = rectOf(node);
            if (!geometry.has_value()) {
                invalidGeometry = true;
                return;
            }
            const bool hasXwaylandIdentity = classValue.has_value() || instanceValue.has_value();
            QString appId;
            QString resourceClass;
            QString resourceName;
            if (hasXwaylandIdentity) {
                resourceClass = classValue.value_or(QString());
                resourceName = instanceValue.value_or(QString());
                appId = appIdValue.value_or(resourceClass);
            } else {
                // B1: Wayland nativo sem window_properties.class/instance usa app_id.
                appId = appIdValue.value_or(QString());
                resourceClass = appId;
                resourceName = appId;
            }
            // B1 fail-closed: sem app_id/class utilizável, identidade é insuficiente.
            if (!appId.isEmpty()) {
                info.resourceClass = resourceClass;
                info.resourceName = resourceName;
                info.appId = appId;
                if (const auto role =
                        nonEmptyString(properties.value(QStringLiteral("window_role")))) {
                    info.windowRole = *role;
                }
                if (const auto title = nonEmptyString(properties.value(QStringLiteral("title")))) {
                    info.title = *title;
                } else if (const auto name = nonEmptyString(node.value(QStringLiteral("name")))) {
                    info.title = *name;
                }
                info.geometry = *geometry;
                info.desktop = nextDesktop;
                info.screen = nextScreen;
                info.outputName = nextOutput;
                info.pid = readPid(node.value(QStringLiteral("pid")));
                if (!info.id.isEmpty()) {
                    windows.append(info);
                }
            }
        }
    }

    const auto descend = [&](const QJsonArray& children) {
        for (const QJsonValue child : children) {
            if (!child.isObject()) {
                continue;
            }
            collectWindows(child.toObject(), nextDesktop, nextScreen, nextOutput, windows,
                           depth + 1, visited, invalidId, invalidGeometry, invalidWorkspace);
        }
    };
    descend(node.value(QStringLiteral("nodes")).toArray());
    descend(node.value(QStringLiteral("floating_nodes")).toArray());
}

QList<WindowInfo> parseWindows(const QByteArray& payload, QString* error) {
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(payload, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        if (error != nullptr) {
            *error = QStringLiteral("árvore Sway inválida");
        }
        return {};
    }
    QList<WindowInfo> windows;
    int visited = 0;
    bool invalidId = false;
    bool invalidGeometry = false;
    bool invalidWorkspace = false;
    collectWindows(document.object(), -1, -1, {}, windows, 0, visited, invalidId, invalidGeometry,
                   invalidWorkspace);
    if (invalidId) {
        setError(error, QStringLiteral("ID de janela Sway inválido ou fora do intervalo seguro"));
        return {};
    }
    if (invalidGeometry) {
        setError(error, QStringLiteral("geometria Sway inválida ou fora do intervalo seguro"));
        return {};
    }
    if (invalidWorkspace) {
        setError(error, QStringLiteral("número de workspace Sway inválido"));
        return {};
    }
    return windows;
}

QList<DisplayInfo> parseDisplays(const QByteArray& payload, QString* error) {
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(payload, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isArray()) {
        setError(error, QStringLiteral("inventário de outputs Sway inválido"));
        return {};
    }
    const QJsonArray outputs = document.array();
    if (outputs.size() > kMaxItems) {
        setError(error, QStringLiteral("demasiados outputs Sway"));
        return {};
    }
    QList<DisplayInfo> displays;
    for (const QJsonValue value : outputs) {
        if (!value.isObject()) {
            setError(error, QStringLiteral("output Sway inválido"));
            return {};
        }
        const QJsonObject object = value.toObject();
        DisplayInfo display;
        if (!textOf(object.value(QStringLiteral("name")), display.name)) {
            setError(error, QStringLiteral("nome de output Sway inválido"));
            return {};
        }
        // A1: serial nunca inventado; identity serial not protocol-proven for persistence.
        display.serialNumber.clear();
        const QJsonValue activeValue = object.value(QStringLiteral("active"));
        if (!activeValue.isBool()) {
            setError(error, QStringLiteral("campo active de output Sway inválido"));
            return {};
        }
        const QJsonValue makeValue = object.value(QStringLiteral("make"));
        if (!makeValue.isString() || makeValue.toString().size() > kMaxTextBytes) {
            setError(error, QStringLiteral("campo make de output Sway inválido"));
            return {};
        }
        const QJsonValue modelValue = object.value(QStringLiteral("model"));
        if (!modelValue.isString() || modelValue.toString().size() > kMaxTextBytes) {
            setError(error, QStringLiteral("campo model de output Sway inválido"));
            return {};
        }
        const QJsonValue serialValue = object.value(QStringLiteral("serial"));
        if (!serialValue.isUndefined() && !serialValue.isNull() &&
            (!serialValue.isString() || serialValue.toString().size() > kMaxTextBytes)) {
            setError(error, QStringLiteral("campo serial de output Sway inválido"));
            return {};
        }
        const QJsonValue currentWs = object.value(QStringLiteral("current_workspace"));
        if (currentWs.isUndefined() ||
            (!currentWs.isNull() &&
             (!currentWs.isString() || currentWs.toString().size() > kMaxTextBytes))) {
            setError(error, QStringLiteral("campo current_workspace de output Sway inválido"));
            return {};
        }
        const QJsonValue rectValue = object.value(QStringLiteral("rect"));
        if (!rectValue.isObject()) {
            setError(error, QStringLiteral("geometria de output Sway inválida"));
            return {};
        }
        const QJsonObject rect = rectValue.toObject();
        const auto width = readRoundedInt(rect.value(QStringLiteral("width")), 1, 1000000);
        const auto height = readRoundedInt(rect.value(QStringLiteral("height")), 1, 1000000);
        if (!width.has_value() || !height.has_value()) {
            setError(error, QStringLiteral("geometria de output Sway inválida"));
            return {};
        }
        display.width = *width;
        display.height = *height;
        const auto scale = readFiniteNumber(object.value(QStringLiteral("scale")));
        if (!scale.has_value() || *scale <= 0.0 || *scale > 100.0) {
            setError(error, QStringLiteral("escala de output Sway inválida"));
            return {};
        }
        display.scale = *scale;
        displays.append(display);
    }
    return displays;
}

bool countWorkspaces(const QByteArray& payload, QList<DisplayInfo>& displays, QString* error,
                     QSet<QString>* workspaceNames = nullptr) {
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(payload, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isArray()) {
        setError(error, QStringLiteral("lista de workspaces Sway inválida"));
        return false;
    }
    const QJsonArray workspaces = document.array();
    if (workspaces.size() > kMaxItems) {
        setError(error, QStringLiteral("demasiadas workspaces Sway"));
        return false;
    }
    for (const QJsonValue value : workspaces) {
        if (!value.isObject()) {
            setError(error, QStringLiteral("workspace Sway inválida"));
            return false;
        }
        const QJsonObject object = value.toObject();
        const auto numNumber = readFiniteNumber(object.value(QStringLiteral("num")));
        if (!numNumber.has_value() || *numNumber != std::floor(*numNumber) || *numNumber < -1.0 ||
            *numNumber > 1000000.0) {
            setError(error, QStringLiteral("número de workspace Sway inválido"));
            return false;
        }
        QString name;
        if (!textOf(object.value(QStringLiteral("name")), name)) {
            setError(error, QStringLiteral("nome de workspace Sway inválido"));
            return false;
        }
        QString output;
        if (!textOf(object.value(QStringLiteral("output")), output)) {
            setError(error, QStringLiteral("output de workspace Sway inválido"));
            return false;
        }
        if (!object.value(QStringLiteral("visible")).isBool()) {
            setError(error, QStringLiteral("campo visible de workspace Sway inválido"));
            return false;
        }
        if (!object.value(QStringLiteral("focused")).isBool()) {
            setError(error, QStringLiteral("campo focused de workspace Sway inválido"));
            return false;
        }
        if (workspaceNames != nullptr) {
            workspaceNames->insert(name);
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

SwayBackend::SwayBackend(QObject* parent) : QObject(parent) {
    m_timeout = new QTimer(this);
    m_timeout->setSingleShot(true);
    connect(m_timeout, &QTimer::timeout, this,
            [this] { failAll(QStringLiteral("Sway IPC: tempo limite")); });
}

QString SwayBackend::backendId() const {
    return QStringLiteral("sway-ipc");
}

QSet<Capability> SwayBackend::capabilities() const {
    return m_capabilities;
}

QString SwayBackend::backendVersion() const {
    return m_version;
}

QString SwayBackend::lastError() const {
    return m_lastError;
}

void SwayBackend::closeSocket() {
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

void SwayBackend::failAll(const QString& error) {
    QList<Request> pending;
    if (m_current.has_value()) {
        pending.append(std::move(*m_current));
        m_current.reset();
    }
    pending.append(m_queue);
    m_queue.clear();
    m_timeout->stop();
    m_expectedLength.reset();
    m_buffer.clear();
    closeSocket();
    m_lastError = error;
    for (Request& request : pending) {
        request.callback(false, {});
    }
    pump();
}

void SwayBackend::complete(const QByteArray& payload) {
    if (!m_current.has_value()) {
        return;
    }
    Request current = std::move(*m_current);
    m_current.reset();
    m_expectedLength.reset();
    m_timeout->stop();
    current.callback(true, payload);
    pump();
}

void SwayBackend::readResponse() {
    if (m_socket == nullptr || !m_current.has_value()) {
        return;
    }
    m_buffer.append(m_socket->readAll());
    while (m_socket != nullptr && m_current.has_value()) {
        if (!m_expectedLength.has_value()) {
            if (m_buffer.size() < kHeaderSize) {
                return;
            }
            if (!m_buffer.startsWith(QByteArrayView("i3-ipc"))) {
                failAll(QStringLiteral("Sway IPC: framing inválido"));
                return;
            }
            const quint32 length = readU32(m_buffer, 6);
            const quint32 type = readU32(m_buffer, 10);
            if (length == 0 || length > kMaxPayloadBytes ||
                type != static_cast<quint32>(m_current->type)) {
                failAll(QStringLiteral("Sway IPC: cabeçalho inválido"));
                return;
            }
            m_buffer.remove(0, kHeaderSize);
            m_expectedLength = length;
        }
        if (m_buffer.size() < static_cast<qsizetype>(*m_expectedLength)) {
            return;
        }
        const QByteArray payload = m_buffer.left(static_cast<qsizetype>(*m_expectedLength));
        m_buffer.remove(0, static_cast<qsizetype>(*m_expectedLength));
        complete(payload);
    }
}

void SwayBackend::writeRequest() {
    if (!m_current.has_value() && !m_queue.isEmpty()) {
        m_current = m_queue.takeFirst();
    }
    if (m_socket == nullptr || m_socket->state() != QLocalSocket::ConnectedState ||
        !m_current.has_value()) {
        return;
    }
    QByteArray frame("i3-ipc", 6);
    const QByteArray& payload = m_current->payload;
    const auto appendU32 = [&frame](quint32 value) {
        for (int shift = 0; shift < 32; shift += 8) {
            frame.append(static_cast<char>((value >> shift) & 0xffU));
        }
    };
    appendU32(static_cast<quint32>(payload.size()));
    appendU32(static_cast<quint32>(m_current->type));
    frame.append(payload);
    if (m_socket->write(frame) != frame.size() || !m_socket->flush()) {
        failAll(QStringLiteral("Sway IPC: falha ao escrever pedido"));
        return;
    }
    m_timeout->start(kTimeoutMs);
}

void SwayBackend::openSocket() {
    closeSocket();
    m_socket = new QLocalSocket(this);
    connect(m_socket, &QLocalSocket::connected, this, [this] { writeRequest(); });
    connect(m_socket, &QLocalSocket::readyRead, this, [this] { readResponse(); });
    connect(m_socket, &QLocalSocket::errorOccurred, this, [this](QLocalSocket::LocalSocketError) {
        if (m_current.has_value() || !m_queue.isEmpty()) {
            failAll(QStringLiteral("Sway IPC: %1").arg(m_socket->errorString()));
        }
    });
    connect(m_socket, &QLocalSocket::disconnected, this, [this] {
        if (m_current.has_value() || !m_queue.isEmpty()) {
            failAll(QStringLiteral("Sway IPC: ligação fechada"));
        }
    });
    m_timeout->start(kTimeoutMs);
    m_socket->connectToServer(m_socketPath, QIODevice::ReadWrite);
}

void SwayBackend::pump() {
    if (m_current.has_value() || m_queue.isEmpty()) {
        return;
    }
    if (m_socketPath.isEmpty()) {
        failAll(QStringLiteral("SWAYSOCK não definido"));
        return;
    }
    if (m_socket == nullptr || m_socket->state() != QLocalSocket::ConnectedState) {
        openSocket();
        return;
    }
    writeRequest();
}

void SwayBackend::request(RequestType type, ResponseCallback callback, const QByteArray& payload) {
    m_queue.append({type, payload, std::move(callback)});
    pump();
}

void SwayBackend::initialize(std::function<void(CapabilityStatus)> callback) {
    m_capabilities.clear();
    m_version.clear();
    m_lastError.clear();
    m_socketPath = QString::fromLocal8Bit(qgetenv("SWAYSOCK"));
    if (!validSocketPath(m_socketPath)) {
        m_socketPath.clear();
        failAll(QStringLiteral("SWAYSOCK inválido ou ausente"));
        callback(CapabilityStatus::Unavailable);
        return;
    }
    request(RequestType::GetVersion,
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
                    m_lastError = QStringLiteral("versão Sway ilegível");
                    callback(CapabilityStatus::Unavailable);
                    return;
                }
                const QString readable = object.value(QStringLiteral("human_readable")).toString();
                const int patchNumber = patchOk && !patch.isUndefined() && !patch.isNull()
                                            ? static_cast<int>(patch.toDouble())
                                            : 0;
                m_version = readable.isEmpty() ? QStringLiteral("%1.%2.%3")
                                                     .arg(static_cast<int>(major.toDouble()))
                                                     .arg(static_cast<int>(minor.toDouble()))
                                                     .arg(patchNumber)
                                               : readable;
                m_capabilities = {Capability::EnumerateWindows, Capability::IdentifyDisplays};
                callback(CapabilityStatus::Supported);
            });
}

void SwayBackend::listWindows(std::function<void(BackendResult)> callback) {
    if (!m_capabilities.contains(Capability::EnumerateWindows)) {
        callback(
            {CapabilityStatus::Unavailable, QStringLiteral("backend Sway não inicializado"), {}});
        return;
    }
    request(RequestType::GetTree,
            [callback = std::move(callback)](bool ok, const QByteArray& payload) {
                if (!ok) {
                    callback({CapabilityStatus::Failed,
                              QStringLiteral("Sway IPC: não foi possível ler a árvore"),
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

void SwayBackend::listDisplays(std::function<void(BackendResult)> callback) {
    if (!m_capabilities.contains(Capability::IdentifyDisplays)) {
        callback(
            {CapabilityStatus::Unavailable, QStringLiteral("backend Sway não inicializado"), {}});
        return;
    }
    request(RequestType::GetOutputs,
            [this, callback = std::move(callback)](bool ok, const QByteArray& payload) {
                if (!ok) {
                    callback({CapabilityStatus::Failed,
                              QStringLiteral("Sway IPC: não foi possível ler outputs"),
                              {}});
                    return;
                }
                QString error;
                QList<DisplayInfo> displays = parseDisplays(payload, &error);
                if (!error.isEmpty()) {
                    callback({CapabilityStatus::Failed, error, {}});
                    return;
                }
                // Um pedido de cada vez: as workspaces só são pedidas depois dos outputs.
                request(RequestType::GetWorkspaces, [callback = std::move(callback), displays](
                                                        bool workspacesOk,
                                                        const QByteArray& workspaces) mutable {
                    if (!workspacesOk) {
                        callback({CapabilityStatus::Failed,
                                  QStringLiteral("Sway IPC: não foi possível ler workspaces"),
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

void SwayBackend::diagnostics(const QString& message, std::function<void(BackendResult)> callback) {
    request(RequestType::GetTree,
            [message, callback = std::move(callback)](bool ok, const QByteArray& payload) {
                const QList<WindowInfo> windows =
                    ok ? parseWindows(payload, nullptr) : QList<WindowInfo>{};
                callback({CapabilityStatus::Unsupported, message, windows});
            });
}

void SwayBackend::setWritePocEnabledForTests(bool enabled) {
    // TEST-ONLY seam (A1): fake IPC is never proof of real compositor capability.
    m_writePocEnabledForTests = enabled;
}

void SwayBackend::captureLayout(std::function<void(BackendResult)> callback) {
    if (!m_writePocEnabledForTests) {
        diagnostics(QStringLiteral(
                        "Sway IPC: captura unverified, sem POC real comprovado neste compositor"),
                    std::move(callback));
        return;
    }
    // POC habilitado apenas por seam de teste: reutiliza inventário de leitura.
    listWindows(std::move(callback));
}

void SwayBackend::restoreLayout(const WindowLayout& layout,
                                std::function<void(BackendResult)> callback) {
    if (!m_writePocEnabledForTests) {
        diagnostics(QStringLiteral(
                        "Sway IPC: restauro unverified, sem POC real comprovado neste compositor"),
                    std::move(callback));
        return;
    }
    restoreLayoutValidated(layout, std::move(callback));
}

void SwayBackend::restoreLayoutValidated(const WindowLayout& layout,
                                         std::function<void(BackendResult)> callback) {
    if (!m_capabilities.contains(Capability::EnumerateWindows)) {
        callback({CapabilityStatus::Unavailable,
                  QStringLiteral("Sway IPC: backend não inicializado para restauro POC"),
                  {}});
        return;
    }

    // C1: preflight completo antes do primeiro envio - obtém inventário atual.
    request(RequestType::GetTree, [this, layout, callback = std::move(callback)](
                                      bool treeOk, const QByteArray& treePayload) mutable {
        if (!treeOk) {
            callback({CapabilityStatus::Failed,
                      QStringLiteral("Sway IPC: preflight de restauro falhou ao ler árvore"),
                      {}});
            return;
        }
        QString treeError;
        const QList<WindowInfo> currentWindows = parseWindows(treePayload, &treeError);
        if (!treeError.isEmpty()) {
            callback({CapabilityStatus::Failed,
                      QStringLiteral("Sway IPC: preflight de restauro rejeitou árvore: %1")
                          .arg(treeError),
                      {}});
            return;
        }

        request(RequestType::GetOutputs, [this, layout, currentWindows,
                                          callback = std::move(callback)](
                                             bool outputsOk,
                                             const QByteArray& outputsPayload) mutable {
            if (!outputsOk) {
                callback({CapabilityStatus::Failed,
                          QStringLiteral("Sway IPC: preflight de restauro falhou ao ler outputs"),
                          {}});
                return;
            }
            QString outputsError;
            const QList<DisplayInfo> displays = parseDisplays(outputsPayload, &outputsError);
            if (!outputsError.isEmpty()) {
                callback({CapabilityStatus::Failed,
                          QStringLiteral("Sway IPC: preflight de restauro rejeitou outputs: %1")
                              .arg(outputsError),
                          {}});
                return;
            }
            QSet<QString> knownOutputs;
            knownOutputs.reserve(displays.size());
            for (const DisplayInfo& display : displays) {
                knownOutputs.insert(display.name);
            }

            request(RequestType::GetWorkspaces, [this, layout, currentWindows, knownOutputs,
                                                 callback = std::move(callback)](
                                                    bool workspacesOk,
                                                    const QByteArray& workspacesPayload) mutable {
                if (!workspacesOk) {
                    callback({CapabilityStatus::Failed,
                              QStringLiteral("Sway IPC: preflight de restauro "
                                             "falhou ao ler workspaces"),
                              {}});
                    return;
                }
                QSet<QString> knownWorkspaces;
                QList<DisplayInfo> displayScratch;
                QString workspacesError;
                if (!countWorkspaces(workspacesPayload, displayScratch, &workspacesError,
                                     &knownWorkspaces)) {
                    callback({CapabilityStatus::Failed,
                              QStringLiteral("Sway IPC: preflight de restauro "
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

                // C1: valida tudo e constrói todos os comandos antes do primeiro
                // envio. Qualquer falha => zero RUN_COMMAND.
                for (int i = 0; i < layout.windows.size(); ++i) {
                    const WindowRule& rule = layout.windows.at(i);
                    if (rule.windowId.isEmpty()) {
                        callback({CapabilityStatus::Failed,
                                  QStringLiteral("Sway IPC: preflight de restauro rejeitou regra "
                                                 "%1: target de sessão sem janela resolvida")
                                      .arg(i),
                                  {}});
                        return;
                    }
                    const auto windowIt = windowsById.constFind(rule.windowId);
                    if (windowIt == windowsById.constEnd()) {
                        callback({CapabilityStatus::Failed,
                                  QStringLiteral("Sway IPC: preflight de restauro rejeitou regra "
                                                 "%1: janela resolvida %2 ausente do inventário")
                                      .arg(i)
                                      .arg(rule.windowId),
                                  {}});
                        return;
                    }
                    const QString conId = (*windowIt)->id;

                    QString commandError;
                    const auto moveCmd = SwayCommandBuilder::moveAbsolutePosition(
                        conId, rule.x, rule.y, &commandError);
                    if (!moveCmd.has_value()) {
                        callback({CapabilityStatus::Failed,
                                  QStringLiteral("Sway IPC: preflight de restauro rejeitou "
                                                 "regra %1: comando inválido (%2)")
                                      .arg(i)
                                      .arg(commandError),
                                  {}});
                        return;
                    }
                    commands.append(
                        {*moveCmd, QStringLiteral("regra %1 move %2").arg(i).arg(conId)});

                    const auto resizeCmd = SwayCommandBuilder::resizeSetPx(
                        conId, rule.width, rule.height, &commandError);
                    if (!resizeCmd.has_value()) {
                        callback({CapabilityStatus::Failed,
                                  QStringLiteral("Sway IPC: preflight de restauro rejeitou "
                                                 "regra %1: comando inválido (%2)")
                                      .arg(i)
                                      .arg(commandError),
                                  {}});
                        return;
                    }
                    commands.append(
                        {*resizeCmd, QStringLiteral("regra %1 resize %2").arg(i).arg(conId)});

                    if (!rule.selector.outputName.isEmpty()) {
                        const auto outputCmd = SwayCommandBuilder::moveContainerToOutput(
                            conId, rule.selector.outputName, knownOutputs, &commandError);
                        if (!outputCmd.has_value()) {
                            callback({CapabilityStatus::Failed,
                                      QStringLiteral("Sway IPC: preflight de restauro "
                                                     "rejeitou regra %1: %2")
                                          .arg(i)
                                          .arg(commandError),
                                      {}});
                            return;
                        }
                        commands.append({*outputCmd, QStringLiteral("regra %1 output %2")
                                                         .arg(i)
                                                         .arg(rule.selector.outputName)});
                    }

                    if (rule.desktop >= 0) {
                        const QString workspace = QString::number(rule.desktop);
                        const auto workspaceCmd = SwayCommandBuilder::moveContainerToWorkspace(
                            conId, workspace, knownWorkspaces, &commandError);
                        if (!workspaceCmd.has_value()) {
                            callback({CapabilityStatus::Failed,
                                      QStringLiteral("Sway IPC: preflight de restauro "
                                                     "rejeitou regra %1: %2")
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
                    runCommand(planned.payload, [callback, completed, commandsPtr, sendNext, index,
                                                 planned](bool ok, QString error) {
                        if (!ok) {
                            callback({CapabilityStatus::Failed,
                                      QStringLiteral("Sway IPC: restauro POC falha "
                                                     "parcial, sem rollback: %1 de %2 "
                                                     "comandos concluídos; falhou %3 "
                                                     "(%4): %5")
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

namespace {

bool setBuilderError(QString* error, const QString& message) {
    if (error != nullptr) {
        *error = message;
    }
    return false;
}

bool isSafeConId(const QString& conId) {
    if (conId.isEmpty() || conId.size() > 20) {
        return false;
    }
    for (const QChar character : conId) {
        if (!character.isDigit()) {
            return false;
        }
    }
    if (conId.size() > 1 && conId.startsWith(QLatin1Char('0'))) {
        return false;
    }
    bool ok = false;
    const qulonglong value = conId.toULongLong(&ok);
    if (!ok || value == 0ULL) {
        return false;
    }
    constexpr qulonglong kMaxConId = 9007199254740991ULL; // 2^53 - 1
    return value <= kMaxConId;
}

bool isSafeCommandName(const QString& name) {
    if (name.isEmpty() || name.size() > 255) {
        return false;
    }
    if (name == QStringLiteral(".") || name == QStringLiteral("..")) {
        return false;
    }
    for (const QChar character : name) {
        const ushort code = character.unicode();
        const bool allowed = (code >= 'A' && code <= 'Z') || (code >= 'a' && code <= 'z') ||
                             (code >= '0' && code <= '9') || code == '_' || code == '-' ||
                             code == '.' || code == ':';
        if (!allowed) {
            return false;
        }
    }
    return true;
}

bool isSafeCoordinate(int value) {
    return value >= -1000000 && value <= 1000000;
}

bool isSafeDimension(int value) {
    return value >= 1 && value <= 1000000;
}

std::optional<QByteArray> buildConIdCommand(const QString& conId, const QString& command,
                                            QString* error) {
    if (!isSafeConId(conId)) {
        setBuilderError(error, QStringLiteral("Sway IPC: con_id inválido"));
        return std::nullopt;
    }
    if (command.isEmpty()) {
        setBuilderError(error, QStringLiteral("Sway IPC: comando inválido"));
        return std::nullopt;
    }
    return QByteArrayLiteral("[con_id=") + conId.toUtf8() + QByteArrayLiteral("] ") +
           command.toUtf8();
}

} // namespace

void SwayBackend::runCommand(const QByteArray& payload,
                             std::function<void(bool, QString)> callback) {
    if (payload.isEmpty()) {
        callback(false, QStringLiteral("Sway IPC: comando RUN_COMMAND vazio"));
        return;
    }
    request(
        RequestType::RunCommand,
        [callback = std::move(callback)](bool ok, const QByteArray& responsePayload) {
            if (!ok) {
                callback(false, QStringLiteral("Sway IPC: RUN_COMMAND falhou"));
                return;
            }
            QJsonParseError parseError;
            const QJsonDocument document = QJsonDocument::fromJson(responsePayload, &parseError);
            if (parseError.error != QJsonParseError::NoError || !document.isArray()) {
                callback(false, QStringLiteral("Sway IPC: resposta RUN_COMMAND inválida"));
                return;
            }
            const QJsonArray results = document.array();
            if (results.isEmpty()) {
                callback(false, QStringLiteral("Sway IPC: resposta RUN_COMMAND vazia"));
                return;
            }
            for (const QJsonValue value : results) {
                if (!value.isObject()) {
                    callback(false, QStringLiteral("Sway IPC: resposta RUN_COMMAND inválida"));
                    return;
                }
                const QJsonObject object = value.toObject();
                const QJsonValue successValue = object.value(QStringLiteral("success"));
                if (!successValue.isBool()) {
                    callback(false, QStringLiteral("Sway IPC: resposta RUN_COMMAND inválida"));
                    return;
                }
                if (!successValue.toBool()) {
                    const QString message = object.value(QStringLiteral("error")).toString();
                    callback(false, message.isEmpty()
                                        ? QStringLiteral("Sway IPC: RUN_COMMAND rejeitado")
                                        : message);
                    return;
                }
            }
            callback(true, {});
        },
        payload);
}

std::optional<int> SwayCommandBuilder::geometryIntFromDouble(double value, int min, int max,
                                                             QString* error) {
    if (!std::isfinite(value)) {
        setBuilderError(error, QStringLiteral("Sway IPC: geometria não-finita"));
        return std::nullopt;
    }
    if (value < static_cast<double>(min) || value > static_cast<double>(max)) {
        setBuilderError(error, QStringLiteral("Sway IPC: geometria fora do intervalo"));
        return std::nullopt;
    }
    const int rounded = qRound(value);
    if (rounded < min || rounded > max) {
        setBuilderError(error, QStringLiteral("Sway IPC: geometria fora do intervalo"));
        return std::nullopt;
    }
    return rounded;
}

std::optional<QByteArray> SwayCommandBuilder::moveAbsolutePosition(const QString& conId, int x,
                                                                   int y, QString* error) {
    if (!isSafeCoordinate(x) || !isSafeCoordinate(y)) {
        setBuilderError(error, QStringLiteral("Sway IPC: geometria inválida"));
        return std::nullopt;
    }
    const QString command = QStringLiteral("move absolute position %1 px %2 px").arg(x).arg(y);
    return buildConIdCommand(conId, command, error);
}

std::optional<QByteArray> SwayCommandBuilder::resizeSetPx(const QString& conId, int width,
                                                          int height, QString* error) {
    if (!isSafeDimension(width) || !isSafeDimension(height)) {
        setBuilderError(error, QStringLiteral("Sway IPC: geometria inválida"));
        return std::nullopt;
    }
    const QString command =
        QStringLiteral("resize set width %1 px height %2 px").arg(width).arg(height);
    return buildConIdCommand(conId, command, error);
}

std::optional<QByteArray> SwayCommandBuilder::moveContainerToOutput(const QString& conId,
                                                                    const QString& output,
                                                                    QString* error) {
    if (!isSafeCommandName(output)) {
        setBuilderError(error, QStringLiteral("Sway IPC: output inválido"));
        return std::nullopt;
    }
    const QString command = QStringLiteral("move container to output %1").arg(output);
    return buildConIdCommand(conId, command, error);
}

std::optional<QByteArray> SwayCommandBuilder::moveContainerToWorkspace(const QString& conId,
                                                                       const QString& workspace,
                                                                       QString* error) {
    if (!isSafeCommandName(workspace)) {
        setBuilderError(error, QStringLiteral("Sway IPC: workspace inválida"));
        return std::nullopt;
    }
    const QString command = QStringLiteral("move container to workspace %1").arg(workspace);
    return buildConIdCommand(conId, command, error);
}

std::optional<QByteArray>
SwayCommandBuilder::moveContainerToOutput(const QString& conId, const QString& output,
                                          const QSet<QString>& knownOutputs, QString* error) {
    if (!knownOutputs.contains(output)) {
        setBuilderError(error,
                        QStringLiteral("Sway IPC: output ausente do inventário de preflight"));
        return std::nullopt;
    }
    return moveContainerToOutput(conId, output, error);
}

std::optional<QByteArray>
SwayCommandBuilder::moveContainerToWorkspace(const QString& conId, const QString& workspace,
                                             const QSet<QString>& knownWorkspaces, QString* error) {
    if (!knownWorkspaces.contains(workspace)) {
        setBuilderError(error,
                        QStringLiteral("Sway IPC: workspace ausente do inventário de preflight"));
        return std::nullopt;
    }
    return moveContainerToWorkspace(conId, workspace, error);
}
