#pragma once

#include "domain/ports/window_manager_backend.h"

#include <QSet>
#include <QString>
#include <functional>

// GNOME does not expose a documented and stable API to enumerate or move windows without an
// extension of the Shell. No operation is attempted and no D-Bus service is registered or called.
class GnomeBackend final : public WindowManagerBackend {
  public:
    [[nodiscard]] QString backendId() const override;
    [[nodiscard]] QSet<Capability> capabilities() const override;
    [[nodiscard]] QString lastError() const override;

    void initialize(std::function<void(CapabilityStatus)> callback) override;
    void listWindows(std::function<void(BackendResult)> callback) override;
    void listDisplays(std::function<void(BackendResult)> callback) override;
    void captureLayout(std::function<void(BackendResult)> callback) override;
    void restoreLayout(const WindowLayout& layout,
                       std::function<void(BackendResult)> callback) override;

  private:
    void reportUnsupported(const std::function<void(BackendResult)>& callback);

    QString m_lastError;
};
