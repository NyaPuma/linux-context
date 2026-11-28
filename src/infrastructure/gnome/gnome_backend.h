#pragma once

#include "domain/ports/window_manager_backend.h"

#include <QSet>
#include <QString>
#include <functional>

// GNOME não expõe API documentada e estável para enumerar ou mover janelas sem uma extensão
// do Shell. Nenhuma operação é tentada e nenhum serviço D-Bus é registado ou chamado.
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
    void reportUnsupported(std::function<void(BackendResult)> callback);

    QString m_lastError;
};
