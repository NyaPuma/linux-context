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
#include <algorithm>
#include <cmath>
#include <memory>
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
        value |= static_cast<quint32>(static_cast<quint8>(data.at(offset + i)))
                 << static_cast<unsigned>(8 * i);
    }
    return value;
}

// Socket path is untrusted data: absolute, short, and with no directory traversal only.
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

// Explicit rule: finite fraction => qRound; never silent static_cast<int> on an arbitrary double.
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
        return std::ranges::all_of(id, [](const QChar character) { return character.isDigit(); });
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
    QString text = value.toString();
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

// reason: internal/protocol signature; parameter order is stable
// NOLINTNEXTLINE(readability-function-cognitive-complexity, bugprone-easily-swappable-parameters)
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
            // Sway container ID is valid only in this session; never used as a key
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
                // B1: Native Wayland without window_properties.class/instance uses app_id.
                appId = appIdValue.value_or(QString());
                resourceClass = appId;
                resourceName = appId;
            }
            // B1 fail-closed: without a usable app_id/class, identity is insufficient.
            if (!appId.isEmpty()) {
                info.resourceClass = std::move(resourceClass);
                info.resourceName = std::move(resourceName);
                info.appId = std::move(appId);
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
            *error = QStringLiteral("invalid Sway tree");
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
        setError(error, QStringLiteral("Sway window ID invalid or out of safe range"));
        return {};
    }
    if (invalidGeometry) {
        setError(error, QStringLiteral("Sway geometry invalid or out of safe range"));
        return {};
    }
    if (invalidWorkspace) {
        setError(error, QStringLiteral("invalid Sway workspace number"));
        return {};
    }
    return windows;
}

// reason: complex validation/dispatch flow; extracted helpers would obscure behavior
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
QList<DisplayInfo> parseDisplays(const QByteArray& payload, QString* error) {
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(payload, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isArray()) {
        setError(error, QStringLiteral("invalid Sway outputs inventory"));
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
            setError(error, QStringLiteral("invalid Sway output"));
            return {};
        }
        const QJsonObject object = value.toObject();
        DisplayInfo display;
        if (!textOf(object.value(QStringLiteral("name")), display.name)) {
            setError(error, QStringLiteral("invalid Sway output name"));
            return {};
        }
        // A1: serial nunca inventado; identity serial not protocol-proven for persistence.
        display.serialNumber.clear();
        const QJsonValue activeValue = object.value(QStringLiteral("active"));
        if (!activeValue.isBool()) {
            setError(error, QStringLiteral("invalid Sway output active field"));
            return {};
        }
        const QJsonValue makeValue = object.value(QStringLiteral("make"));
        if (!makeValue.isString() || makeValue.toString().size() > kMaxTextBytes) {
            setError(error, QStringLiteral("invalid Sway output make field"));
            return {};
        }
        const QJsonValue modelValue = object.value(QStringLiteral("model"));
        if (!modelValue.isString() || modelValue.toString().size() > kMaxTextBytes) {
            setError(error, QStringLiteral("invalid Sway output model field"));
            return {};
        }
        const QJsonValue serialValue = object.value(QStringLiteral("serial"));
        if (!serialValue.isUndefined() && !serialValue.isNull() &&
            (!serialValue.isString() || serialValue.toString().size() > kMaxTextBytes)) {
            setError(error, QStringLiteral("invalid Sway output serial field"));
            return {};
        }
        const QJsonValue currentWs = object.value(QStringLiteral("current_workspace"));
        if (currentWs.isUndefined() ||
            (!currentWs.isNull() &&
             (!currentWs.isString() || currentWs.toString().size() > kMaxTextBytes))) {
            setError(error, QStringLiteral("invalid Sway output current_workspace field"));
            return {};
        }
        const QJsonValue rectValue = object.value(QStringLiteral("rect"));
        if (!rectValue.isObject()) {
            setError(error, QStringLiteral("invalid Sway output geometry"));
            return {};
        }
        const QJsonObject rect = rectValue.toObject();
        const auto width = readRoundedInt(rect.value(QStringLiteral("width")), 1, 1000000);
        const auto height = readRoundedInt(rect.value(QStringLiteral("height")), 1, 1000000);
        if (!width.has_value() || !height.has_value()) {
            setError(error, QStringLiteral("invalid Sway output geometry"));
            return {};
        }
        display.width = *width;
        display.height = *height;
        const auto scale = readFiniteNumber(object.value(QStringLiteral("scale")));
        if (!scale.has_value() || *scale <= 0.0 || *scale > 100.0) {
            setError(error, QStringLiteral("invalid Sway output scale"));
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
        setError(error, QStringLiteral("invalid Sway workspaces list"));
        return false;
    }
    const QJsonArray workspaces = document.array();
    if (workspaces.size() > kMaxItems) {
        setError(error, QStringLiteral("demasiadas workspaces Sway"));
        return false;
    }
    for (const QJsonValue value : workspaces) {
        if (!value.isObject()) {
            setError(error, QStringLiteral("invalid Sway workspace"));
            return false;
        }
        const QJsonObject object = value.toObject();
        const auto numNumber = readFiniteNumber(object.value(QStringLiteral("num")));
        if (!numNumber.has_value() || *numNumber != std::floor(*numNumber) || *numNumber < -1.0 ||
            *numNumber > 1000000.0) {
            setError(error, QStringLiteral("invalid Sway workspace number"));
            return false;
        }
        QString name;
        if (!textOf(object.value(QStringLiteral("name")), name)) {
            setError(error, QStringLiteral("invalid Sway workspace name"));
            return false;
        }
        QString output;
        if (!textOf(object.value(QStringLiteral("output")), output)) {
            setError(error, QStringLiteral("invalid Sway workspace output"));
            return false;
        }
        if (!object.value(QStringLiteral("visible")).isBool()) {
            setError(error, QStringLiteral("invalid Sway workspace visible field"));
            return false;
        }
        if (!object.value(QStringLiteral("focused")).isBool()) {
            setError(error, QStringLiteral("invalid Sway workspace focused field"));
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

struct PlannedSwayCommand {
    QByteArray payload;
    QString description;
};

QSet<QString> outputNameSet(const QList<DisplayInfo>& displays) {
    QSet<QString> names;
    names.reserve(displays.size());
    for (const DisplayInfo& display : displays) {
        names.insert(display.name);
    }
    return names;
}

bool parseKnownWorkspaces(const QByteArray& payload, QSet<QString>* knownWorkspaces,
                          QString* error) {
    QList<DisplayInfo> scratch;
    return countWorkspaces(payload, scratch, error, knownWorkspaces);
}

bool appendSwayGeometryCommands(const WindowRule& rule, int index, const QString& conId,
                                QList<PlannedSwayCommand>* commands, QString* error) {
    QString commandError;
    const auto moveCmd =
        SwayCommandBuilder::moveAbsolutePosition(conId, rule.x, rule.y, &commandError);
    if (!moveCmd.has_value()) {
        *error =
            QStringLiteral("Sway IPC: restore preflight rejected rule %1: invalid command (%2)")
                .arg(index)
                .arg(commandError);
        return false;
    }
    commands->append({*moveCmd, QStringLiteral("rule %1 move %2").arg(index).arg(conId)});

    const auto resizeCmd =
        SwayCommandBuilder::resizeSetPx(conId, rule.width, rule.height, &commandError);
    if (!resizeCmd.has_value()) {
        *error =
            QStringLiteral("Sway IPC: restore preflight rejected rule %1: invalid command (%2)")
                .arg(index)
                .arg(commandError);
        return false;
    }
    commands->append({*resizeCmd, QStringLiteral("rule %1 resize %2").arg(index).arg(conId)});
    return true;
}

// reason: internal/protocol signature; parameter order is stable
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
bool appendSwayPlacementCommands(const WindowRule& rule, int index, const QString& conId,
                                 const QSet<QString>& knownOutputs,
                                 const QSet<QString>& knownWorkspaces,
                                 QList<PlannedSwayCommand>* commands, QString* error) {
    QString commandError;
    if (!rule.selector.outputName.isEmpty()) {
        const auto outputCmd = SwayCommandBuilder::moveContainerToOutput(
            conId, rule.selector.outputName, knownOutputs, &commandError);
        if (!outputCmd.has_value()) {
            *error = QStringLiteral("Sway IPC: restore preflight rejected rule %1: %2")
                         .arg(index)
                         .arg(commandError);
            return false;
        }
        commands->append(
            {*outputCmd,
             QStringLiteral("rule %1 output %2").arg(index).arg(rule.selector.outputName)});
    }

    if (rule.desktop >= 0) {
        const QString workspace = QString::number(rule.desktop);
        const auto workspaceCmd = SwayCommandBuilder::moveContainerToWorkspace(
            conId, workspace, knownWorkspaces, &commandError);
        if (!workspaceCmd.has_value()) {
            *error = QStringLiteral("Sway IPC: restore preflight rejected rule %1: %2")
                         .arg(index)
                         .arg(commandError);
            return false;
        }
        commands->append(
            {*workspaceCmd, QStringLiteral("rule %1 workspace %2").arg(index).arg(workspace)});
    }
    return true;
}

bool buildSwayRestoreCommands(const WindowLayout& layout, const QList<WindowInfo>& currentWindows,
                              const QSet<QString>& knownOutputs,
                              const QSet<QString>& knownWorkspaces,
                              QList<PlannedSwayCommand>* commands, QString* error) {
    QHash<QString, const WindowInfo*> windowsById;
    windowsById.reserve(currentWindows.size());
    for (const WindowInfo& window : currentWindows) {
        windowsById.insert(window.id, &window);
    }

    commands->reserve(layout.windows.size() * 4);
    for (int i = 0; i < layout.windows.size(); ++i) {
        const WindowRule& rule = layout.windows.at(i);
        if (rule.windowId.isEmpty()) {
            *error = QStringLiteral(
                         "Sway IPC: restore preflight rejected rule %1: session target without "
                         "resolved window")
                         .arg(i);
            return false;
        }
        const auto windowIt = windowsById.constFind(rule.windowId);
        if (windowIt == windowsById.constEnd()) {
            *error = QStringLiteral(
                         "Sway IPC: restore preflight rejected rule %1: resolved window %2 missing "
                         "from inventory")
                         .arg(i)
                         .arg(rule.windowId);
            return false;
        }
        const QString conId = (*windowIt)->id;
        if (!appendSwayGeometryCommands(rule, i, conId, commands, error) ||
            !appendSwayPlacementCommands(rule, i, conId, knownOutputs, knownWorkspaces, commands,
                                         error)) {
            return false;
        }
    }
    return true;
}

} // namespace

SwayBackend::SwayBackend(QObject* parent) : QObject(parent) {
    auto timeout = std::make_unique<QTimer>(this);
    timeout->setSingleShot(true);
    m_timeout = timeout.release();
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
    // abort() may emit synchronous signals: disconnect them first to avoid re-entering failAll().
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
                failAll(QStringLiteral("Sway IPC: invalid framing"));
                return;
            }
            const quint32 length = readU32(m_buffer, 6);
            const quint32 type = readU32(m_buffer, 10);
            if (length == 0 || length > kMaxPayloadBytes ||
                type != static_cast<quint32>(m_current->type)) {
                failAll(QStringLiteral("Sway IPC: invalid header"));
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
        for (unsigned shift = 0; shift < 32; shift += 8) {
            frame.append(static_cast<char>((value >> shift) & 0xffU));
        }
    };
    appendU32(static_cast<quint32>(payload.size()));
    appendU32(static_cast<quint32>(m_current->type));
    frame.append(payload);
    if (m_socket->write(frame) != frame.size() || !m_socket->flush()) {
        failAll(QStringLiteral("Sway IPC: failed to write request"));
        return;
    }
    m_timeout->start(kTimeoutMs);
}

void SwayBackend::openSocket() {
    closeSocket();
    auto socket = std::make_unique<QLocalSocket>(this);
    m_socket = socket.release();
    connect(m_socket, &QLocalSocket::connected, this, [this] { writeRequest(); });
    connect(m_socket, &QLocalSocket::readyRead, this, [this] { readResponse(); });
    connect(m_socket, &QLocalSocket::errorOccurred, this, [this](QLocalSocket::LocalSocketError) {
        if (m_current.has_value() || !m_queue.isEmpty()) {
            failAll(QStringLiteral("Sway IPC: %1").arg(m_socket->errorString()));
        }
    });
    connect(m_socket, &QLocalSocket::disconnected, this, [this] {
        if (m_current.has_value() || !m_queue.isEmpty()) {
            failAll(QStringLiteral("Sway IPC: connection closed"));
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
        failAll(QStringLiteral("SWAYSOCK not set"));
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
        failAll(QStringLiteral("SWAYSOCK invalid or missing"));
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
                    m_lastError = QStringLiteral("unreadable Sway version");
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
            {CapabilityStatus::Unavailable, QStringLiteral("Sway backend not initialized"), {}});
        return;
    }
    request(RequestType::GetTree,
            [callback = std::move(callback)](bool ok, const QByteArray& payload) {
                if (!ok) {
                    callback({
                        CapabilityStatus::Failed,
                        QStringLiteral("Sway IPC: could not read the tree"),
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

void SwayBackend::listDisplays(std::function<void(BackendResult)> callback) {
    if (!m_capabilities.contains(Capability::IdentifyDisplays)) {
        callback(
            {CapabilityStatus::Unavailable, QStringLiteral("Sway backend not initialized"), {}});
        return;
    }
    request(RequestType::GetOutputs, [this, callback = std::move(callback)](
                                         bool ok, const QByteArray& payload) mutable {
        if (!ok) {
            callback(
                {CapabilityStatus::Failed, QStringLiteral("Sway IPC: could not read outputs"), {}});
            return;
        }
        QString error;
        QList<DisplayInfo> displays = parseDisplays(payload, &error);
        if (!error.isEmpty()) {
            callback({CapabilityStatus::Failed, error, {}});
            return;
        }
        // One request at a time: workspaces are only requested after outputs.
        request(RequestType::GetWorkspaces,
                [callback = std::move(callback), displays](bool workspacesOk,
                                                           const QByteArray& workspaces) mutable {
                    if (!workspacesOk) {
                        callback({
                            CapabilityStatus::Failed,
                            QStringLiteral("Sway IPC: could not read workspaces"),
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
        diagnostics(
            QStringLiteral("Sway IPC: capture unverified, no real POC proven on this compositor"),
            std::move(callback));
        return;
    }
    // POC enabled only by test seam: reuses the read inventory.
    listWindows(std::move(callback));
}

void SwayBackend::restoreLayout(const WindowLayout& layout,
                                std::function<void(BackendResult)> callback) {
    if (!m_writePocEnabledForTests) {
        diagnostics(
            QStringLiteral("Sway IPC: restore unverified, no real POC proven on this compositor"),
            std::move(callback));
        return;
    }
    restoreLayoutValidated(layout, std::move(callback));
}

// reason: complex validation/dispatch flow; extracted helpers would obscure behavior
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void SwayBackend::restoreLayoutValidated(const WindowLayout& layout,
                                         std::function<void(BackendResult)> callback) {
    if (!m_capabilities.contains(Capability::EnumerateWindows)) {
        callback({CapabilityStatus::Unavailable,
                  QStringLiteral("Sway IPC: backend not initialized for POC restore"),
                  {}});
        return;
    }

    // C1: full preflight before the first send - fetch current inventory.
    // reason: complex validation/dispatch flow; extracted helpers would obscure behavior
    // NOLINTNEXTLINE(readability-function-cognitive-complexity)
    request(RequestType::GetTree, [this, layout, callback = std::move(callback)](
                                      bool treeOk, const QByteArray& treePayload) mutable {
        if (!treeOk) {
            callback({CapabilityStatus::Failed,
                      QStringLiteral("Sway IPC: restore preflight failed to read tree"),
                      {}});
            return;
        }
        QString treeError;
        const QList<WindowInfo> currentWindows = parseWindows(treePayload, &treeError);
        if (!treeError.isEmpty()) {
            callback(
                {CapabilityStatus::Failed,
                 QStringLiteral("Sway IPC: restore preflight rejected tree: %1").arg(treeError),
                 {}});
            return;
        }

        request(RequestType::GetOutputs, [this, layout, currentWindows,
                                          callback = std::move(callback)](
                                             bool outputsOk,
                                             const QByteArray& outputsPayload) mutable {
            if (!outputsOk) {
                callback({CapabilityStatus::Failed,
                          QStringLiteral("Sway IPC: restore preflight failed to read outputs"),
                          {}});
                return;
            }
            QString outputsError;
            const QList<DisplayInfo> displays = parseDisplays(outputsPayload, &outputsError);
            if (!outputsError.isEmpty()) {
                callback({CapabilityStatus::Failed,
                          QStringLiteral("Sway IPC: restore preflight rejected outputs: %1")
                              .arg(outputsError),
                          {}});
                return;
            }
            const QSet<QString> knownOutputs = outputNameSet(displays);

            request(RequestType::GetWorkspaces, [this, layout, currentWindows, knownOutputs,
                                                 callback = std::move(callback)](
                                                    bool workspacesOk,
                                                    const QByteArray& workspacesPayload) mutable {
                if (!workspacesOk) {
                    callback(
                        {CapabilityStatus::Failed,
                         QStringLiteral("Sway IPC: restore preflight failed to read workspaces"),
                         {}});
                    return;
                }
                QSet<QString> knownWorkspaces;
                QString workspacesError;
                if (!parseKnownWorkspaces(workspacesPayload, &knownWorkspaces, &workspacesError)) {
                    callback({CapabilityStatus::Failed,
                              QStringLiteral("Sway IPC: restore preflight rejected workspaces: %1")
                                  .arg(workspacesError),
                              {}});
                    return;
                }

                QList<PlannedSwayCommand> commands;
                QString planError;
                if (!buildSwayRestoreCommands(layout, currentWindows, knownOutputs, knownWorkspaces,
                                              &commands, &planError)) {
                    callback({CapabilityStatus::Failed, planError, {}});
                    return;
                }
                if (commands.isEmpty()) {
                    callback({CapabilityStatus::Supported, {}, {}});
                    return;
                }

                auto completed = std::make_shared<int>(0);
                auto commandsPtr = std::make_shared<QList<PlannedSwayCommand>>(std::move(commands));
                auto sendNext = std::make_shared<std::function<void(int)>>();
                *sendNext = [this, callback, completed, commandsPtr, sendNext](int index) {
                    if (index >= commandsPtr->size()) {
                        callback({CapabilityStatus::Supported, {}, {}});
                        return;
                    }
                    const PlannedSwayCommand planned = commandsPtr->at(index);
                    runCommand(planned.payload, [callback, completed, commandsPtr, sendNext, index,
                                                 planned](bool ok, const QString& error) {
                        if (!ok) {
                            callback(
                                {CapabilityStatus::Failed,
                                 QStringLiteral("Sway IPC: POC restore partially failed, without "
                                                "rollback: %1 of %2 "
                                                "commands completed; command %3 (%4) failed: %5")
                                     .arg(*completed)
                                     .arg(commandsPtr->size())
                                     .arg(index + 1)
                                     .arg(planned.description)
                                     .arg(error.isEmpty() ? QStringLiteral("unknown error")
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
    return std::ranges::all_of(name, [](QChar character) {
        const ushort code = character.unicode();
        return (code >= 'A' && code <= 'Z') || (code >= 'a' && code <= 'z') ||
               (code >= '0' && code <= '9') || code == '_' || code == '-' || code == '.' ||
               code == ':';
    });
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
        setBuilderError(error, QStringLiteral("Sway IPC: invalid con_id"));
        return std::nullopt;
    }
    if (command.isEmpty()) {
        setBuilderError(error, QStringLiteral("Sway IPC: invalid command"));
        return std::nullopt;
    }
    return QByteArrayLiteral("[con_id=") + conId.toUtf8() + QByteArrayLiteral("] ") +
           command.toUtf8();
}

} // namespace

void SwayBackend::runCommand(const QByteArray& payload,
                             std::function<void(bool, QString)> callback) {
    if (payload.isEmpty()) {
        callback(false, QStringLiteral("Sway IPC: empty RUN_COMMAND command"));
        return;
    }
    request(
        RequestType::RunCommand,
        [callback = std::move(callback)](bool ok, const QByteArray& responsePayload) {
            if (!ok) {
                callback(false, QStringLiteral("Sway IPC: RUN_COMMAND failed"));
                return;
            }
            QJsonParseError parseError;
            const QJsonDocument document = QJsonDocument::fromJson(responsePayload, &parseError);
            if (parseError.error != QJsonParseError::NoError || !document.isArray()) {
                callback(false, QStringLiteral("Sway IPC: invalid RUN_COMMAND response"));
                return;
            }
            const QJsonArray results = document.array();
            if (results.isEmpty()) {
                callback(false, QStringLiteral("Sway IPC: empty RUN_COMMAND response"));
                return;
            }
            for (const QJsonValue value : results) {
                if (!value.isObject()) {
                    callback(false, QStringLiteral("Sway IPC: invalid RUN_COMMAND response"));
                    return;
                }
                const QJsonObject object = value.toObject();
                const QJsonValue successValue = object.value(QStringLiteral("success"));
                if (!successValue.isBool()) {
                    callback(false, QStringLiteral("Sway IPC: invalid RUN_COMMAND response"));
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
        setBuilderError(error, QStringLiteral("Sway IPC: non-finite geometry"));
        return std::nullopt;
    }
    if (value < static_cast<double>(min) || value > static_cast<double>(max)) {
        setBuilderError(error, QStringLiteral("Sway IPC: geometry is out of range"));
        return std::nullopt;
    }
    const int rounded = qRound(value);
    if (rounded < min || rounded > max) {
        setBuilderError(error, QStringLiteral("Sway IPC: geometry is out of range"));
        return std::nullopt;
    }
    return rounded;
}

std::optional<QByteArray> SwayCommandBuilder::moveAbsolutePosition(const QString& conId, int x,
                                                                   int y, QString* error) {
    if (!isSafeCoordinate(x) || !isSafeCoordinate(y)) {
        setBuilderError(error, QStringLiteral("Sway IPC: invalid geometry"));
        return std::nullopt;
    }
    const QString command = QStringLiteral("move absolute position %1 px %2 px").arg(x).arg(y);
    return buildConIdCommand(conId, command, error);
}

std::optional<QByteArray> SwayCommandBuilder::resizeSetPx(const QString& conId, int width,
                                                          int height, QString* error) {
    if (!isSafeDimension(width) || !isSafeDimension(height)) {
        setBuilderError(error, QStringLiteral("Sway IPC: invalid geometry"));
        return std::nullopt;
    }
    const QString command =
        QStringLiteral("resize set width %1 px height %2 px").arg(width).arg(height);
    return buildConIdCommand(conId, command, error);
}

// reason: internal/protocol signature; parameter order is stable
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
std::optional<QByteArray> SwayCommandBuilder::moveContainerToOutput(const QString& conId,
                                                                    const QString& output,
                                                                    QString* error) {
    if (!isSafeCommandName(output)) {
        setBuilderError(error, QStringLiteral("Sway IPC: invalid output"));
        return std::nullopt;
    }
    const QString command = QStringLiteral("move container to output %1").arg(output);
    return buildConIdCommand(conId, command, error);
}

// reason: internal/protocol signature; parameter order is stable
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
std::optional<QByteArray> SwayCommandBuilder::moveContainerToWorkspace(const QString& conId,
                                                                       const QString& workspace,
                                                                       QString* error) {
    if (!isSafeCommandName(workspace)) {
        setBuilderError(error, QStringLiteral("Sway IPC: invalid workspace"));
        return std::nullopt;
    }
    const QString command = QStringLiteral("move container to workspace %1").arg(workspace);
    return buildConIdCommand(conId, command, error);
}

// reason: internal/protocol signature; parameter order is stable
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
std::optional<QByteArray>
SwayCommandBuilder::moveContainerToOutput(const QString& conId, const QString& output,
                                          const QSet<QString>& knownOutputs, QString* error) {
    if (!knownOutputs.contains(output)) {
        setBuilderError(error, QStringLiteral("Sway IPC: output missing from preflight inventory"));
        return std::nullopt;
    }
    return moveContainerToOutput(conId, output, error);
}

std::optional<QByteArray>
SwayCommandBuilder::moveContainerToWorkspace(const QString& conId, const QString& workspace,
                                             const QSet<QString>& knownWorkspaces, QString* error) {
    if (!knownWorkspaces.contains(workspace)) {
        setBuilderError(error,
                        QStringLiteral("Sway IPC: workspace missing from preflight inventory"));
        return std::nullopt;
    }
    return moveContainerToWorkspace(conId, workspace, error);
}
