#include "infrastructure/gnome/gnome_backend.h"

#include <utility>

namespace {

QString unsupportedMessage() {
    return QStringLiteral("GNOME: nenhuma API documentada para enumerar ou mover janelas sem "
                          "extensão do Shell; nenhuma prova de conceito (POC) foi realizada");
}

} // namespace

QString GnomeBackend::backendId() const {
    return QStringLiteral("gnome-unsupported");
}

QSet<Capability> GnomeBackend::capabilities() const {
    return {};
}

QString GnomeBackend::lastError() const {
    return m_lastError;
}

void GnomeBackend::reportUnsupported(std::function<void(BackendResult)> callback) {
    m_lastError = unsupportedMessage();
    if (callback) {
        callback({CapabilityStatus::Unsupported, m_lastError, {}});
    }
}

void GnomeBackend::initialize(std::function<void(CapabilityStatus)> callback) {
    m_lastError = unsupportedMessage();
    if (callback) {
        callback(CapabilityStatus::Unsupported);
    }
}

void GnomeBackend::listWindows(std::function<void(BackendResult)> callback) {
    reportUnsupported(std::move(callback));
}

void GnomeBackend::listDisplays(std::function<void(BackendResult)> callback) {
    reportUnsupported(std::move(callback));
}

void GnomeBackend::captureLayout(std::function<void(BackendResult)> callback) {
    reportUnsupported(std::move(callback));
}

void GnomeBackend::restoreLayout(const WindowLayout& layout,
                                 std::function<void(BackendResult)> callback) {
    Q_UNUSED(layout)
    reportUnsupported(std::move(callback));
}
