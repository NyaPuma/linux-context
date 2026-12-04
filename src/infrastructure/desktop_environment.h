#pragma once

// Compositors known by the application. The presence of a value does not imply support:
// only PlasmaWayland has a backend validated in a real session.
enum class Compositor { PlasmaWayland, PlasmaX11, GnomeWayland, Sway, Hyprland, Unknown };

class DesktopEnvironment final {
  public:
    // Detects only with local environment variables; no external commands or root.
    [[nodiscard]] static Compositor detect();
};
