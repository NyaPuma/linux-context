#include "infrastructure/compositor_backends.h"

QSet<Capability> CompositorBackends::capabilities(Compositor compositor) {
    switch (compositor) {
    case Compositor::PlasmaWayland:
        // Único backend provado em sessão real (KWin 6.8.3); ver docs/capability-matrix.md.
        return {Capability::EnumerateWindows, Capability::MoveResizeWindows,
                Capability::SwitchVirtualDesktop, Capability::MoveWindowBetweenDesktops,
                Capability::IdentifyDisplays};
    case Compositor::Sway:
        // A1 conservador: sem POC real validado neste ambiente, nenhuma capacidade é anunciada.
        // A ativação futura exige alteração explícita desta policy com evidência real; deteção,
        // init ou IPC falso nunca promovem capacidades.
        return {};
    case Compositor::Hyprland:
        // A1 conservador: sem POC real validado, Hyprland não anuncia capacidades em produção.
        // Deteção, inicialização ou IPC falso nunca promovem capacidades.
        return {};
    // Adaptadores de investigação sem prova real validada: nada anunciado.
    case Compositor::PlasmaX11:
    case Compositor::GnomeWayland:
    case Compositor::Unknown:
        return {};
    }
    return {};
}
