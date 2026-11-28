#include "infrastructure/compositor_backends.h"

QSet<Capability> CompositorBackends::capabilities(Compositor compositor) {
    switch (compositor) {
    case Compositor::PlasmaWayland:
        // Único backend provado em sessão real (KWin 6.8.3); ver docs/capability-matrix.md.
        return {Capability::EnumerateWindows, Capability::MoveResizeWindows,
                Capability::SwitchVirtualDesktop, Capability::MoveWindowBetweenDesktops,
                Capability::IdentifyDisplays};
    // Adaptadores de investigação (Sway/Hyprland somente leitura, GNOME Unsupported) não
    // activam capacidades: sem prova de conceito, nenhuma capacidade de janela é anunciada.
    case Compositor::PlasmaX11:
    case Compositor::GnomeWayland:
    case Compositor::Sway:
    case Compositor::Hyprland:
    case Compositor::Unknown:
        return {};
    }
    return {};
}
