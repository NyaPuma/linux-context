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

struct BackendResult final {
    CapabilityStatus status = CapabilityStatus::Failed;
    QString message;
    QList<WindowInfo> windows;
};

class WindowManagerBackend {
  public:
    virtual ~WindowManagerBackend() = default;

    [[nodiscard]] virtual QString backendId() const = 0;
    [[nodiscard]] virtual QSet<Capability> capabilities() const = 0;

    // Um backend sem sondagem própria é reportado como indisponível, nunca como suportado.
    virtual void initialize(std::function<void(CapabilityStatus)> callback) {
        if (callback) {
            callback(CapabilityStatus::Unavailable);
        }
    }

    [[nodiscard]] virtual QString lastError() const {
        return {};
    }

    virtual void listWindows(std::function<void(BackendResult)> callback) = 0;
    // Ciclo de vida de janelas: por omissão o backend não publica eventos.
    virtual void subscribeWindowEvents(std::function<void(WindowInfo, bool)>) {}
    virtual void captureLayout(std::function<void(BackendResult)> callback) = 0;
    virtual void restoreLayout(const WindowLayout& layout,
                               std::function<void(BackendResult)> callback) = 0;
};
