#pragma once

#include "domain/ports/window_manager_backend.h"
#include "infrastructure/desktop_environment.h"

#include <QSet>

class CompositorBackends final {
  public:
    // Announceable/validated capabilities per compositor (A1 policy).
    // Empty means there is no validated real proof: the UI must say
    // "to be validated", not "supported". Detection, init, or fake IPC never promote capabilities.
    [[nodiscard]] static QSet<Capability> capabilities(Compositor compositor);
};
