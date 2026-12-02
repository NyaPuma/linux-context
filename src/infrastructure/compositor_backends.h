#pragma once

#include "domain/ports/window_manager_backend.h"
#include "infrastructure/desktop_environment.h"

#include <QSet>

class CompositorBackends final {
  public:
    // Capacidades anunciáveis/validadas por compositor (policy A1).
    // Vazio significa que não existe prova real validada: a interface deve dizer
    // "por validar", não "suportado". A deteção, init ou IPC falso nunca promovem capacidades.
    [[nodiscard]] static QSet<Capability> capabilities(Compositor compositor);
};
