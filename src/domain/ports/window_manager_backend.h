#pragma once

#include "domain/window_layout.h"

#include <QList>
#include <QRect>
#include <QSet>
#include <QString>
#include <functional>

enum class Capability {
    EnumerateWindows,
    MoveResizeWindows,
    SwitchVirtualDesktop,
    MoveWindowBetweenDesktops,
    IdentifyDisplays
};

enum class CapabilityStatus { Supported, Unsupported, Unavailable, PermissionRequired, Failed };

struct WindowInfo final {
    QString id;
    QString appId;
    QString title;
    QString desktopFileName;
    QString resourceClass;
    QString resourceName;
    QString windowRole;
    QRect geometry;
    int desktop = -1;
    int screen = -1;
    bool normalWindow = true;
    bool transient = false;
    int pid = -1;
    QString outputName;
    QString outputSerial;
};

// Passive output inventory: scale is the devicePixelRatio reported by the compositor;
// logicalOriginX/Y reflect the logical origin reported by the compositor; hasLogicalOrigin
// indica se a origem foi reportada explicitamente e validada.
struct DisplayInfo final {
    QString name;
    QString serialNumber;
    int width = 0;
    int height = 0;
    double scale = 1.0;
    int desktopCount = 0;
    int logicalOriginX = 0;
    int logicalOriginY = 0;
    bool hasLogicalOrigin = false;
};

struct BackendResult final {
    CapabilityStatus status = CapabilityStatus::Failed;
    QString message;
    QList<WindowInfo> windows;
    QList<DisplayInfo> displays = {};
};

class WindowManagerBackend {
  public:
    virtual ~WindowManagerBackend() = default;

    [[nodiscard]] virtual QString backendId() const = 0;
    [[nodiscard]] virtual QSet<Capability> capabilities() const = 0;
    // Version observed by the backend; empty when not probed yet or not verifiable.
    [[nodiscard]] virtual QString backendVersion() const {
        return {};
    }

    // A backend with no probe of its own is reported as unavailable, never as supported.
    virtual void initialize(std::function<void(CapabilityStatus)> callback) {
        if (callback) {
            callback(CapabilityStatus::Unavailable);
        }
    }

    [[nodiscard]] virtual QString lastError() const {
        return {};
    }

    virtual void listWindows(std::function<void(BackendResult)> callback) = 0;
    // Without a probe of its own the inventory is unavailable, never an inferred list.
    virtual void listDisplays(std::function<void(BackendResult)> callback) {
        if (callback) {
            callback({CapabilityStatus::Unavailable,
                      QStringLiteral("display inventory unavailable"),
                      {}});
        }
    }
    // Window lifecycle: by default the backend does not publish events.
    virtual void subscribeWindowEvents(std::function<void(WindowInfo, bool)>) {}
    virtual void captureLayout(std::function<void(BackendResult)> callback) = 0;
    virtual void restoreLayout(const WindowLayout& layout,
                               std::function<void(BackendResult)> callback) = 0;
};
