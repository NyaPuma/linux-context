#pragma once

#include "domain/ports/window_manager_backend.h"
#include "infrastructure/desktop_environment.h"

#include <QSet>

class CompositorBackends final {
  public:
    // Conjunto explícito de capacidades validadas por compositor. Vazio significa que
    // não existe backend validado: a interface deve dizer "por validar", não "suportado".
    [[nodiscard]] static QSet<Capability> capabilities(Compositor compositor);
};
