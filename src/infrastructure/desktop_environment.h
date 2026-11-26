#pragma once

// Compositores conhecidos pela aplicação. A presença de um valor não implica suporte:
// apenas PlasmaWayland tem um backend validado em sessão real.
enum class Compositor { PlasmaWayland, PlasmaX11, GnomeWayland, Sway, Hyprland, Unknown };

class DesktopEnvironment final {
  public:
    // Detecta apenas com variáveis de ambiente locais; sem comandos externos ou root.
    [[nodiscard]] static Compositor detect();
};
