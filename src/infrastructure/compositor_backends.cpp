#include "infrastructure/compositor_backends.h"

QSet<Capability> CompositorBackends::capabilities(Compositor compositor) {
    switch (compositor) {
    case Compositor::PlasmaWayland:
        // Only backend proven in a real session (KWin 6.8.3); see docs/capability-matrix.md.
        return {Capability::EnumerateWindows, Capability::MoveResizeWindows,
                Capability::SwitchVirtualDesktop, Capability::MoveWindowBetweenDesktops,
                Capability::IdentifyDisplays};
    case Compositor::Sway:
        // Conservative A1: without a validated real POC in this environment, no capability is announced.
        // Future activation requires an explicit policy change with real evidence; detection,
        // init ou IPC falso nunca promovem capacidades.
        return {};
    case Compositor::Hyprland:
        // Conservative A1: without a validated real POC, Hyprland announces no capabilities in production.
        // Detection, initialization, or fake IPC never promote capabilities.
        return {};
    // Research adapters with no validated real proof: nothing announced.
    case Compositor::PlasmaX11:
    case Compositor::GnomeWayland:
    case Compositor::Unknown:
        return {};
    }
    return {};
}
