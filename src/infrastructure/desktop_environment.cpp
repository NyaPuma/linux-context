#include "infrastructure/desktop_environment.h"

#include <QString>
#include <QStringList>
#include <QtGlobal>

namespace {

bool hasDesktopToken(const QString& desktop, QLatin1String token) {
    for (const QString& entry : desktop.split(u':', Qt::SkipEmptyParts)) {
        if (entry.trimmed().compare(token, Qt::CaseInsensitive) == 0) {
            return true;
        }
    }
    return false;
}

} // namespace

Compositor DesktopEnvironment::detect() {
    // Compositor-specific signals first: Sway and Hyprland do not always publish a
    // canonical XDG_CURRENT_DESKTOP. A name never overrides a direct signal.
    if (!qEnvironmentVariableIsEmpty("HYPRLAND_INSTANCE_SIGNATURE")) {
        return Compositor::Hyprland;
    }
    if (!qEnvironmentVariableIsEmpty("SWAYSOCK")) {
        return Compositor::Sway;
    }

    const QString desktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP");
    const QString session = qEnvironmentVariable("XDG_SESSION_TYPE");
    // XDG_SESSION_TYPE is the authoritative source when recognized; a WAYLAND_DISPLAY
    // alone is only used as a fallback when the session does not declare wayland/x11.
    const bool sessionWayland = session.compare(u"wayland", Qt::CaseInsensitive) == 0;
    const bool sessionX11 = session.compare(u"x11", Qt::CaseInsensitive) == 0;
    const bool wayland =
        sessionWayland || (!sessionX11 && !qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY"));
    const bool x11 = sessionX11;

    if (hasDesktopToken(desktop, QLatin1String("hyprland"))) {
        return Compositor::Hyprland;
    }
    if (hasDesktopToken(desktop, QLatin1String("sway"))) {
        return Compositor::Sway;
    }
    if (hasDesktopToken(desktop, QLatin1String("kde")) ||
        hasDesktopToken(desktop, QLatin1String("plasma"))) {
        if (wayland) {
            return Compositor::PlasmaWayland;
        }
        if (x11) {
            return Compositor::PlasmaX11;
        }
    }
    if (hasDesktopToken(desktop, QLatin1String("gnome")) && wayland) {
        return Compositor::GnomeWayland;
    }
    // Without an identifiable session, do not guess the compositor.
    return Compositor::Unknown;
}
