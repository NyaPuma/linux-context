#include "infrastructure/compositor_backends.h"

QSet<Capability> CompositorBackends::capabilities(Compositor compositor) {
    switch (compositor) {
    case Compositor::PlasmaWayland:
        // Only backend proven in a real session (KWin 6.8.3); see docs/capability-matrix.md.
        return {
            Capability::EnumerateWindows,     Capability::MoveResizeWindows,
            Capability::SwitchVirtualDesktop, Capability::MoveWindowBetweenDesktops,
            Capability::IdentifyDisplays,
        };
    case Compositor::Sway:
    case Compositor::Hyprland:
    case Compositor::PlasmaX11:
    case Compositor::GnomeWayland:
    case Compositor::Unknown:
        // Conservative A1: no validated real POC in this environment. Detection/init/fake IPC
        // never promote capabilities.
        return {};
    }
    return {};
}
