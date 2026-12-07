#include "infrastructure/window_protocol.h"

#include <QDebug>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>
#include <QTimer>
#include <cmath>
#include <memory>

namespace {

constexpr int kMaxItems = 256;
constexpr int kMaxCoordinate = 100000;
constexpr int kMaxString = 256;
constexpr int kMaxTitle = 512;

bool reject(QString* error, const QString& message) {
    if (error != nullptr) {
        *error = message;
    }
    return false;
}

bool validId(const QString& value) {
    return !value.isEmpty() && value.size() <= 256;
}

bool validGeometry(const QRect& geometry) {
    return geometry.width() > 0 && geometry.height() > 0 &&
           std::abs(geometry.x()) <= kMaxCoordinate && std::abs(geometry.y()) <= kMaxCoordinate &&
           geometry.width() <= kMaxCoordinate && geometry.height() <= kMaxCoordinate;
}

QString boundedString(const QJsonValue& value, int limit) {
    return value.toString().left(limit);
}

QJsonObject targetToJson(const WindowProtocol::WindowTarget& target) {
    QJsonObject json;
    json.insert(QStringLiteral("windowId"), target.windowId);
    json.insert(QStringLiteral("x"), target.geometry.x());
    json.insert(QStringLiteral("y"), target.geometry.y());
    json.insert(QStringLiteral("width"), target.geometry.width());
    json.insert(QStringLiteral("height"), target.geometry.height());
    json.insert(QStringLiteral("desktop"), target.desktop);
    json.insert(QStringLiteral("screen"), target.screen);
    json.insert(QStringLiteral("outputName"), target.outputName);
    json.insert(QStringLiteral("outputSerial"), target.outputSerial);
    return json;
}

std::optional<WindowProtocol::WindowTarget> targetFromJson(const QJsonObject& json,
                                                           QString* error) {
    const QString windowId = json.value(QStringLiteral("windowId")).toString();
    const QRect geometry(json.value(QStringLiteral("x")).toInt(-100001),
                         json.value(QStringLiteral("y")).toInt(-100001),
                         json.value(QStringLiteral("width")).toInt(),
                         json.value(QStringLiteral("height")).toInt());
    const int desktop = json.value(QStringLiteral("desktop")).toInt(-1);
    const int screen = json.value(QStringLiteral("screen")).toInt(-1);
    const QJsonValue outputNameValue = json.value(QStringLiteral("outputName"));
    const QJsonValue outputSerialValue = json.value(QStringLiteral("outputSerial"));
    const auto isText = [](const QJsonValue& value) {
        return value.isUndefined() || value.isNull() || value.isString();
    };
    if (!isText(outputNameValue) || !isText(outputSerialValue)) {
        reject(error, QStringLiteral("target output name/serial must be strings"));
        return std::nullopt;
    }
    const QString outputName = outputNameValue.toString();
    const QString outputSerial = outputSerialValue.toString();
    if (!validId(windowId)) {
        reject(error, QStringLiteral("target windowId missing or too long"));
        return std::nullopt;
    }
    if (!validGeometry(geometry)) {
        reject(error, QStringLiteral("target geometry out of range"));
        return std::nullopt;
    }
    if (desktop < -1 || screen < -1) {
        reject(error, QStringLiteral("target desktop/screen out of range"));
        return std::nullopt;
    }
    if (outputName.size() > kMaxString || outputSerial.size() > kMaxString) {
        reject(error, QStringLiteral("target output name/serial too long"));
        return std::nullopt;
    }
    return WindowProtocol::WindowTarget{
        windowId, geometry, desktop, screen, outputName, outputSerial,
    };
}

QJsonObject windowToJson(const WindowInfo& window) {
    QJsonObject json;
    json.insert(QStringLiteral("id"), window.id);
    json.insert(QStringLiteral("appId"), boundedString(window.appId, kMaxString));
    json.insert(QStringLiteral("title"), boundedString(window.title, kMaxTitle));
    json.insert(QStringLiteral("desktopFileName"),
                boundedString(window.desktopFileName, kMaxString));
    json.insert(QStringLiteral("resourceClass"), boundedString(window.resourceClass, kMaxString));
    json.insert(QStringLiteral("resourceName"), boundedString(window.resourceName, kMaxString));
    json.insert(QStringLiteral("windowRole"), boundedString(window.windowRole, kMaxString));
    json.insert(QStringLiteral("x"), window.geometry.x());
    json.insert(QStringLiteral("y"), window.geometry.y());
    json.insert(QStringLiteral("width"), window.geometry.width());
    json.insert(QStringLiteral("height"), window.geometry.height());
    json.insert(QStringLiteral("desktop"), window.desktop);
    json.insert(QStringLiteral("screen"), window.screen);
    json.insert(QStringLiteral("normalWindow"), window.normalWindow);
    json.insert(QStringLiteral("transient"), window.transient);
    json.insert(QStringLiteral("pid"), window.pid);
    json.insert(QStringLiteral("outputName"), boundedString(window.outputName, kMaxString));
    json.insert(QStringLiteral("outputSerial"), boundedString(window.outputSerial, kMaxString));
    return json;
}

// Events may describe an already deleted window, so geometry is optional there.
std::optional<WindowInfo> windowFromJson(const QJsonObject& json, QString* error,
                                         bool requireGeometry = true) {
    const QString id = json.value(QStringLiteral("id")).toString();
    const QRect geometry(json.value(QStringLiteral("x")).toInt(-100001),
                         json.value(QStringLiteral("y")).toInt(-100001),
                         json.value(QStringLiteral("width")).toInt(),
                         json.value(QStringLiteral("height")).toInt());
    const int desktop = json.value(QStringLiteral("desktop")).toInt(-1);
    const int screen = json.value(QStringLiteral("screen")).toInt(-1);
    if (!validId(id)) {
        reject(error, QStringLiteral("window id missing or too long"));
        return std::nullopt;
    }
    if (requireGeometry && !validGeometry(geometry)) {
        reject(error, QStringLiteral("window geometry out of range"));
        return std::nullopt;
    }
    if (desktop < -1 || screen < -1) {
        reject(error, QStringLiteral("window desktop/screen out of range"));
        return std::nullopt;
    }
    WindowInfo window;
    window.id = id;
    window.appId = boundedString(json.value(QStringLiteral("appId")), kMaxString);
    window.title = boundedString(json.value(QStringLiteral("title")), kMaxTitle);
    window.desktopFileName =
        boundedString(json.value(QStringLiteral("desktopFileName")), kMaxString);
    window.resourceClass = boundedString(json.value(QStringLiteral("resourceClass")), kMaxString);
    window.resourceName = boundedString(json.value(QStringLiteral("resourceName")), kMaxString);
    window.windowRole = boundedString(json.value(QStringLiteral("windowRole")), kMaxString);
    window.geometry = requireGeometry || validGeometry(geometry) ? geometry : QRect{};
    window.desktop = desktop;
    window.screen = screen;
    window.normalWindow = json.value(QStringLiteral("normalWindow")).toBool(true);
    window.transient = json.value(QStringLiteral("transient")).toBool(false);
    window.pid = json.value(QStringLiteral("pid")).toInt(-1);
    window.outputName = boundedString(json.value(QStringLiteral("outputName")), kMaxString);
    window.outputSerial = boundedString(json.value(QStringLiteral("outputSerial")), kMaxString);
    return window;
}

QJsonObject displayToJson(const DisplayInfo& display) {
    QJsonObject json;
    json.insert(QStringLiteral("name"), boundedString(display.name, kMaxString));
    json.insert(QStringLiteral("serialNumber"), boundedString(display.serialNumber, kMaxString));
    json.insert(QStringLiteral("width"), display.width);
    json.insert(QStringLiteral("height"), display.height);
    json.insert(QStringLiteral("scale"), display.scale);
    json.insert(QStringLiteral("desktopCount"), display.desktopCount);
    json.insert(QStringLiteral("x"), display.logicalOriginX);
    json.insert(QStringLiteral("y"), display.logicalOriginY);
    json.insert(QStringLiteral("hasLogicalOrigin"), display.hasLogicalOrigin);
    return json;
}

std::optional<DisplayInfo> displayFromJson(const QJsonObject& json, QString* error) {
    const QJsonValue nameValue = json.value(QStringLiteral("name"));
    const QJsonValue serialValue = json.value(QStringLiteral("serialNumber"));
    const auto isText = [](const QJsonValue& value) {
        return value.isUndefined() || value.isNull() || value.isString();
    };
    if (!isText(nameValue) || !isText(serialValue)) {
        reject(error, QStringLiteral("display name/serial must be strings"));
        return std::nullopt;
    }
    // A truncated identity could match the wrong output, so reject instead of bounding.
    if (nameValue.toString().size() > kMaxString || serialValue.toString().size() > kMaxString) {
        reject(error, QStringLiteral("display name/serial too long"));
        return std::nullopt;
    }
    const QString name = nameValue.toString();
    const QString serial = serialValue.toString();
    if (name.isEmpty() && serial.isEmpty()) {
        reject(error, QStringLiteral("display name/serial missing"));
        return std::nullopt;
    }
    const int width = json.value(QStringLiteral("width")).toInt(0);
    const int height = json.value(QStringLiteral("height")).toInt(0);
    const double scale = json.value(QStringLiteral("scale")).toDouble(-1.0);
    const int desktopCount = json.value(QStringLiteral("desktopCount")).toInt(-1);
    if (width <= 0 || height <= 0 || width > kMaxCoordinate || height > kMaxCoordinate) {
        reject(error, QStringLiteral("display width/height out of range"));
        return std::nullopt;
    }
    if (!std::isfinite(scale) || scale <= 0.0 || scale > 100.0) {
        reject(error, QStringLiteral("display scale out of range"));
        return std::nullopt;
    }
    if (desktopCount < 0 || desktopCount > kMaxItems) {
        reject(error, QStringLiteral("display desktopCount out of range"));
        return std::nullopt;
    }
    const auto originCoordinate = [&json, error](const QString& key, int* out) -> bool {
        const QJsonValue value = json.value(key);
        if (value.isUndefined() || value.isNull() || value.isBool() || !value.isDouble()) {
            reject(error, QStringLiteral("display %1 must be a finite integer").arg(key));
            return false;
        }
        const double number = value.toDouble();
        if (!std::isfinite(number) || std::trunc(number) != number || number < -kMaxCoordinate ||
            number > kMaxCoordinate) {
            reject(error, QStringLiteral("display %1 out of range").arg(key));
            return false;
        }
        *out = static_cast<int>(number);
        return true;
    };
    int logicalOriginX = 0;
    int logicalOriginY = 0;
    if (!originCoordinate(QStringLiteral("x"), &logicalOriginX) ||
        !originCoordinate(QStringLiteral("y"), &logicalOriginY)) {
        return std::nullopt;
    }
    const QJsonValue hasOriginValue = json.value(QStringLiteral("hasLogicalOrigin"));
    if (!hasOriginValue.isBool()) {
        reject(error, QStringLiteral("display hasLogicalOrigin must be bool"));
        return std::nullopt;
    }
    return DisplayInfo{name,           serial,         width,
                       height,         scale,          desktopCount,
                       logicalOriginX, logicalOriginY, hasOriginValue.toBool()};
}

bool validEnvelope(const QJsonObject& json, QString* error) {
    if (json.value(QStringLiteral("protocol")).toString() != WindowProtocol::kName) {
        return reject(error, QStringLiteral("protocol name mismatch"));
    }
    if (json.value(QStringLiteral("version")).toInt(-1) != WindowProtocol::kVersion) {
        return reject(error, QStringLiteral("protocol version mismatch"));
    }
    if (!validId(json.value(QStringLiteral("id")).toString())) {
        return reject(error, QStringLiteral("request id missing or too long"));
    }
    return true;
}

QStringList stringListFromJson(const QJsonValue& value, QString* error, const QString& field) {
    QStringList result;
    if (value.isUndefined() || value.isNull()) {
        return result;
    }
    if (!value.isArray() || value.toArray().size() > kMaxItems) {
        reject(error, field + QStringLiteral(" must be an array of at most 256 items"));
        return {};
    }
    for (const QJsonValue& item : value.toArray()) {
        const QString text = item.toString();
        if (!validId(text)) {
            reject(error, field + QStringLiteral(" contains an invalid id"));
            return {};
        }
        result.append(text);
    }
    return result;
}

} // namespace

namespace WindowProtocol {

QString commandName(CommandKind kind) {
    switch (kind) {
    case CommandKind::List:
        return QStringLiteral("list");
    case CommandKind::Capture:
        return QStringLiteral("capture");
    case CommandKind::Restore:
        return QStringLiteral("restore");
    case CommandKind::Move:
        return QStringLiteral("move");
    case CommandKind::SwitchDesktop:
        return QStringLiteral("switchDesktop");
    case CommandKind::ListDisplays:
        return QStringLiteral("listDisplays");
    }
    return {};
}

std::optional<CommandKind> commandKindFromString(const QString& value) {
    if (value == commandName(CommandKind::List)) {
        return CommandKind::List;
    }
    if (value == commandName(CommandKind::Capture)) {
        return CommandKind::Capture;
    }
    if (value == commandName(CommandKind::Restore)) {
        return CommandKind::Restore;
    }
    if (value == commandName(CommandKind::Move)) {
        return CommandKind::Move;
    }
    if (value == commandName(CommandKind::SwitchDesktop)) {
        return CommandKind::SwitchDesktop;
    }
    if (value == commandName(CommandKind::ListDisplays)) {
        return CommandKind::ListDisplays;
    }
    return std::nullopt;
}

QString statusName(CapabilityStatus status) {
    switch (status) {
    case CapabilityStatus::Supported:
        return QStringLiteral("ok");
    case CapabilityStatus::Unsupported:
        return QStringLiteral("unsupported");
    case CapabilityStatus::Unavailable:
        return QStringLiteral("unavailable");
    case CapabilityStatus::PermissionRequired:
        return QStringLiteral("permission-required");
    case CapabilityStatus::Failed:
        return QStringLiteral("failed");
    }
    return QStringLiteral("failed");
}

CapabilityStatus statusFromName(const QString& value) {
    if (value == statusName(CapabilityStatus::Supported)) {
        return CapabilityStatus::Supported;
    }
    if (value == statusName(CapabilityStatus::Unsupported)) {
        return CapabilityStatus::Unsupported;
    }
    if (value == statusName(CapabilityStatus::Unavailable)) {
        return CapabilityStatus::Unavailable;
    }
    if (value == statusName(CapabilityStatus::PermissionRequired)) {
        return CapabilityStatus::PermissionRequired;
    }
    return CapabilityStatus::Failed;
}

QJsonObject toJson(const Command& command) {
    QJsonArray targets;
    for (const WindowTarget& target : command.targets) {
        targets.append(targetToJson(target));
    }
    QJsonObject payload;
    payload.insert(QStringLiteral("targets"), targets);
    payload.insert(QStringLiteral("desktop"), command.desktop);
    payload.insert(QStringLiteral("screen"), command.screen);

    QJsonObject json;
    json.insert(QStringLiteral("protocol"), kName);
    json.insert(QStringLiteral("version"), kVersion);
    json.insert(QStringLiteral("id"), command.id);
    json.insert(QStringLiteral("command"), commandName(command.kind));
    json.insert(QStringLiteral("payload"), payload);
    return json;
}

std::optional<Command> commandFromJson(const QJsonObject& json, QString* error) {
    if (error != nullptr) {
        error->clear();
    }
    if (!validEnvelope(json, error)) {
        return std::nullopt;
    }
    const QString commandText = json.value(QStringLiteral("command")).toString();
    const std::optional<CommandKind> kind = commandKindFromString(commandText);
    if (!kind.has_value()) {
        reject(error, QStringLiteral("unknown command"));
        return std::nullopt;
    }
    const QJsonObject payload = json.value(QStringLiteral("payload")).toObject();
    Command command;
    command.id = json.value(QStringLiteral("id")).toString();
    command.kind = *kind;
    command.desktop = payload.value(QStringLiteral("desktop")).toInt(-1);
    command.screen = payload.value(QStringLiteral("screen")).toInt(-1);
    if (command.desktop < -1 || command.screen < -1) {
        reject(error, QStringLiteral("desktop/screen out of range"));
        return std::nullopt;
    }

    const QJsonValue targetsValue = payload.value(QStringLiteral("targets"));
    if (targetsValue.isUndefined() || targetsValue.isNull()) {
        if (*kind == CommandKind::Move || *kind == CommandKind::Restore) {
            reject(error, QStringLiteral("targets missing"));
            return std::nullopt;
        }
        return command;
    }
    if (!targetsValue.isArray() || targetsValue.toArray().size() > kMaxItems) {
        reject(error, QStringLiteral("targets must be an array of at most 256 items"));
        return std::nullopt;
    }
    for (const QJsonValue& value : targetsValue.toArray()) {
        const std::optional<WindowTarget> target = targetFromJson(value.toObject(), error);
        if (!target.has_value()) {
            return std::nullopt;
        }
        command.targets.append(*target);
    }
    if (*kind == CommandKind::Move && command.targets.size() != 1) {
        reject(error, QStringLiteral("move requires exactly one target"));
        return std::nullopt;
    }
    return command;
}

QJsonObject toJson(const Result& result) {
    QJsonArray windows;
    QJsonArray missing;
    QJsonArray immutable;
    for (const WindowInfo& window : result.windows) {
        windows.append(windowToJson(window));
    }
    for (const QString& id : result.missingWindows) {
        missing.append(id);
    }
    for (const QString& id : result.immutableWindows) {
        immutable.append(id);
    }
    QJsonArray unavailable;
    for (const QString& monitor : result.unavailableMonitors) {
        unavailable.append(monitor);
    }
    QJsonArray displays;
    for (const DisplayInfo& display : result.displays) {
        displays.append(displayToJson(display));
    }

    QJsonObject json;
    json.insert(QStringLiteral("protocol"), kName);
    json.insert(QStringLiteral("version"), kVersion);
    json.insert(QStringLiteral("id"), result.id);
    json.insert(QStringLiteral("status"), statusName(result.status));
    json.insert(QStringLiteral("message"), result.message.left(1024));
    json.insert(QStringLiteral("windows"), windows);
    json.insert(QStringLiteral("displays"), displays);
    json.insert(QStringLiteral("missingWindows"), missing);
    json.insert(QStringLiteral("immutableWindows"), immutable);
    json.insert(QStringLiteral("unavailableMonitors"), unavailable);
    return json;
}

std::optional<Result> resultFromJson(const QJsonObject& json, QString* error) {
    if (error != nullptr) {
        error->clear();
    }
    if (!validEnvelope(json, error)) {
        return std::nullopt;
    }
    const QString statusText = json.value(QStringLiteral("status")).toString();
    if (statusText != statusName(CapabilityStatus::Supported) &&
        statusText != statusName(CapabilityStatus::Unsupported) &&
        statusText != statusName(CapabilityStatus::Unavailable) &&
        statusText != statusName(CapabilityStatus::PermissionRequired) &&
        statusText != statusName(CapabilityStatus::Failed) &&
        statusText != QStringLiteral("timeout")) {
        reject(error, QStringLiteral("unknown status"));
        return std::nullopt;
    }
    const QJsonValue windowsValue = json.value(QStringLiteral("windows"));
    if (windowsValue.isUndefined() || windowsValue.isNull()) {
        reject(error, QStringLiteral("windows missing"));
        return std::nullopt;
    }
    if (!windowsValue.isArray() || windowsValue.toArray().size() > kMaxItems) {
        reject(error, QStringLiteral("windows must be an array of at most 256 items"));
        return std::nullopt;
    }

    Result result;
    result.id = json.value(QStringLiteral("id")).toString();
    result.status = statusText == QStringLiteral("timeout") ? CapabilityStatus::Failed
                                                            : statusFromName(statusText);
    result.message = json.value(QStringLiteral("message")).toString().left(1024);
    result.missingWindows = stringListFromJson(json.value(QStringLiteral("missingWindows")), error,
                                               QStringLiteral("missingWindows"));
    if (error != nullptr && !error->isEmpty()) {
        return std::nullopt;
    }
    result.immutableWindows = stringListFromJson(json.value(QStringLiteral("immutableWindows")),
                                                 error, QStringLiteral("immutableWindows"));
    if (error != nullptr && !error->isEmpty()) {
        return std::nullopt;
    }
    result.unavailableMonitors =
        stringListFromJson(json.value(QStringLiteral("unavailableMonitors")), error,
                           QStringLiteral("unavailableMonitors"));
    if (error != nullptr && !error->isEmpty()) {
        return std::nullopt;
    }
    for (const auto& value : windowsValue.toArray()) {
        const std::optional<WindowInfo> window = windowFromJson(value.toObject(), error);
        if (!window.has_value()) {
            return std::nullopt;
        }
        result.windows.append(*window);
    }

    // Scripts older than the inventory omit "displays": no display is invented.
    const QJsonValue displaysValue = json.value(QStringLiteral("displays"));
    if (!displaysValue.isUndefined() && !displaysValue.isNull()) {
        if (!displaysValue.isArray() || displaysValue.toArray().size() > kMaxItems) {
            reject(error, QStringLiteral("displays must be an array of at most 256 items"));
            return std::nullopt;
        }
        for (const auto& value : displaysValue.toArray()) {
            const std::optional<DisplayInfo> display = displayFromJson(value.toObject(), error);
            if (!display.has_value()) {
                return std::nullopt;
            }
            result.displays.append(*display);
        }
    }
    return result;
}

BackendResult toBackendResult(const Result& result) {
    BackendResult backend;
    backend.status = result.status;
    backend.message = result.message;
    backend.windows = result.windows;
    // An inventory is only credible when the command was accepted by the script.
    if (result.status == CapabilityStatus::Supported) {
        backend.displays = result.displays;
    }

    if (!result.missingWindows.isEmpty() || !result.immutableWindows.isEmpty()) {
        backend.status = CapabilityStatus::Failed;
        if (!result.missingWindows.isEmpty()) {
            backend.message += (backend.message.isEmpty() ? QString{} : QStringLiteral("; ")) +
                               QStringLiteral("window disappeared: ") +
                               result.missingWindows.join(QStringLiteral(", "));
        }
        if (!result.immutableWindows.isEmpty()) {
            backend.message += (backend.message.isEmpty() ? QString{} : QStringLiteral("; ")) +
                               QStringLiteral("window not movable: ") +
                               result.immutableWindows.join(QStringLiteral(", "));
        }
    }
    if (!result.unavailableMonitors.isEmpty()) {
        backend.status = CapabilityStatus::Unavailable;
        QStringList unnamed;
        for (const QString& monitor : result.unavailableMonitors) {
            if (!backend.message.contains(monitor)) {
                unnamed.append(monitor);
            }
        }
        if (!unnamed.isEmpty()) {
            const QString detail = QStringLiteral("target monitor does not exist: %1")
                                       .arg(unnamed.join(QStringLiteral(", ")));
            backend.message = backend.message.isEmpty()
                                  ? detail
                                  : backend.message + QStringLiteral("; ") + detail;
        }
    }
    if (backend.message.isEmpty()) {
        backend.message = statusName(backend.status);
    }
    return backend;
}

WindowTarget targetFromRule(const WindowRule& rule) {
    return WindowTarget{
        .windowId = rule.windowId,
        .geometry = QRect(rule.x, rule.y, rule.width, rule.height),
        .desktop = rule.desktop,
        .screen = rule.screen,
        .outputName = rule.selector.outputName,
        .outputSerial = rule.selector.outputSerial,
    };
}

// No caller in production: the KWin script resolves outputs in applyTargets(); here it only serves
// only to verify the serial/name > index precedence rule in tests.
int resolveOutputIndex(const QList<WindowInfo>& outputs, const WindowTarget& target) {
    if (!target.outputSerial.isEmpty()) {
        for (int i = 0; i < outputs.size(); ++i) {
            if (outputs.at(i).outputSerial == target.outputSerial) {
                return i;
            }
        }
        return -1;
    }
    if (!target.outputName.isEmpty()) {
        for (int i = 0; i < outputs.size(); ++i) {
            if (outputs.at(i).outputName == target.outputName) {
                return i;
            }
        }
        return -1;
    }
    return target.screen >= 0 && target.screen < outputs.size() ? target.screen : -1;
}

} // namespace WindowProtocol

WindowProtocolSession::WindowProtocolSession(int timeoutMs, QObject* parent)
    : QObject(parent), m_timeoutMs(timeoutMs) {}

WindowProtocolSession::~WindowProtocolSession() {
    cancelPending(QStringLiteral("protocolo terminado"));
}

void WindowProtocolSession::execute(const WindowProtocol::Command& command,
                                    std::function<void(BackendResult)> callback) {
    const QJsonObject json = toJson(command);
    QString error;
    if (!WindowProtocol::commandFromJson(json, &error).has_value()) {
        if (callback) {
            callback({
                CapabilityStatus::Failed,
                QStringLiteral("invalid command: %1").arg(error),
                {},
            });
        }
        return;
    }
    const QString encoded = QString::fromUtf8(QJsonDocument(json).toJson(QJsonDocument::Compact));
    m_outbox.append(encoded);

    auto timer = std::make_unique<QTimer>(this);
    timer->setSingleShot(true);
    auto* timerPtr = timer.get();
    connect(timerPtr, &QTimer::timeout, this, [this, id = command.id] {
        complete(id, {CapabilityStatus::Failed,
                      QStringLiteral("timeout: no response from KWin script for %1").arg(id),
                      {}});
    });
    timerPtr->start(m_timeoutMs);
    m_pending.insert(
        command.id, PendingRequest{std::move(callback), encoded, command.kind, timer.release(), 0});
}

void WindowProtocolSession::handleMessage(const QJsonObject& message) {
    QString error;
    const std::optional<WindowProtocol::Result> result =
        WindowProtocol::resultFromJson(message, &error);
    if (!result.has_value()) {
        const QString id = message.value(QStringLiteral("id")).toString();
        if (!id.isEmpty()) {
            complete(
                id,
                {CapabilityStatus::Failed, QStringLiteral("invalid response (%1)").arg(error), {}});
        }
        return;
    }
    auto pending = m_pending.find(result->id);
    const bool retryable = pending != m_pending.end() &&
                           (pending->kind == WindowProtocol::CommandKind::Restore ||
                            pending->kind == WindowProtocol::CommandKind::Move) &&
                           result->status == CapabilityStatus::Failed &&
                           !result->missingWindows.isEmpty();
    if (retryable && pending->attempts < WindowProtocol::kMaxRestoreRetries) {
        ++pending->attempts;
        qInfo() << "window protocol: tentativa" << pending->attempts << "de"
                << WindowProtocol::kMaxRestoreRetries << "for missing windows in" << result->id
                << result->missingWindows;
        const QString id = result->id;
        const QString encoded = pending->commandJson;
        QTimer::singleShot(WindowProtocol::kRestoreRetryDelayMs, this, [this, id, encoded] {
            if (m_pending.contains(id)) {
                m_outbox.append(encoded);
            }
        });
        return;
    }
    BackendResult backend = toBackendResult(*result);
    if (retryable && pending->attempts >= WindowProtocol::kMaxRestoreRetries) {
        backend.message += QStringLiteral(" (%1 tentativas)").arg(pending->attempts + 1);
    }
    complete(result->id, std::move(backend));
}

void WindowProtocolSession::handleStateMessage(const QJsonObject& message) {
    QString error;
    if (!validEnvelope(message, &error)) {
        return;
    }
    const QString kind = message.value(QStringLiteral("kind")).toString();
    if (kind != QStringLiteral("windowAdded") && kind != QStringLiteral("windowRemoved")) {
        return;
    }
    const QJsonValue windowValue = message.value(QStringLiteral("window"));
    if (!windowValue.isObject()) {
        return;
    }
    const std::optional<WindowInfo> window = windowFromJson(windowValue.toObject(), &error, false);
    if (!window.has_value()) {
        return;
    }
    Q_EMIT windowEvents(*window, kind == QStringLiteral("windowAdded"));
}

QString WindowProtocolSession::nextCommand() {
    return m_outbox.isEmpty() ? QString{} : m_outbox.takeFirst();
}

int WindowProtocolSession::pendingCount() const {
    return static_cast<int>(m_pending.size());
}

void WindowProtocolSession::cancelPending(const QString& message) {
    const QList<QString> ids = m_pending.keys();
    for (const QString& id : ids) {
        complete(id, {CapabilityStatus::Failed, message, {}});
    }
}

void WindowProtocolSession::complete(const QString& id, BackendResult result) {
    if (!m_pending.contains(id)) {
        return;
    }
    const PendingRequest pending = m_pending.take(id);
    if (pending.timer != nullptr) {
        pending.timer->stop();
        pending.timer->deleteLater();
    }
    if (pending.callback) {
        pending.callback(std::move(result));
    }
}

#include "moc_window_protocol.cpp" // NOLINT(bugprone-suspicious-include) -- Qt moc source include pattern
