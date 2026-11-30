pragma Singleton

import QtQml
import QtQuick
import org.kde.kirigami as Kirigami

// Fonte única de tokens visuais. Os guardas permitem carregamento isolado em
// testes QuickTest sem settingsModel; em produção settingsModel está presente.
QtObject {
    id: root

    readonly property bool hasSettingsModel: typeof settingsModel !== "undefined" && settingsModel !== null
    readonly property var _sm: hasSettingsModel ? settingsModel : null

    readonly property bool dark: _sm ? (_sm.theme === "Dark"
        || (_sm.theme === "System" && _sm.backgroundColor.hslLightness < 0.5)) : false
    readonly property real densityScale: _sm && _sm.density === "Compact" ? 0.8 : 1.0

    readonly property color accent: dark ? "#4DD0E1" : "#0E7490"
    readonly property color surface: _sm ? _sm.backgroundColor : (dark ? "#232629" : "#eff0f1")
    readonly property color surfaceAlt: dark ? Qt.lighter(surface, 1.12) : Qt.darker(surface, 1.04)
    readonly property color surfaceHover: dark ? Qt.lighter(surface, 1.18) : Qt.darker(surface, 1.08)
    readonly property color surfacePressed: dark ? Qt.lighter(surface, 1.24) : Qt.darker(surface, 1.12)
    readonly property color border: dark ? Qt.rgba(1, 1, 1, 0.12) : Qt.rgba(0, 0, 0, 0.14)
    readonly property color focusRing: accent

    readonly property color textPrimary: _sm ? _sm.textColor : (dark ? "#eff0f1" : "#232629")
    readonly property color textSecondary: _sm ? _sm.disabledTextColor : (dark ? "#bdc3c7" : "#5a5e62")
    readonly property color highlight: _sm ? _sm.highlightColor : accent
    readonly property color highlightedText: _sm ? _sm.highlightedTextColor : (dark ? "#232629" : "#ffffff")
    readonly property color positive: _sm ? _sm.positiveTextColor : (dark ? "#27ae60" : "#1b7a43")
    readonly property color negative: _sm ? _sm.negativeTextColor : (dark ? "#e74c3c" : "#b3261e")
    // settingsModel não tem papel de aviso/info; valores centralizados aqui.
    readonly property color warning: dark ? "#F0B232" : "#8A5A00"
    readonly property color info: accent
    readonly property color success: positive
    readonly property color error: negative

    readonly property real radius: Kirigami.Units.smallSpacing
    readonly property real spacing: Kirigami.Units.largeSpacing * densityScale
    readonly property real mediumSpacing: Kirigami.Units.mediumSpacing * densityScale
    readonly property real tightSpacing: Kirigami.Units.smallSpacing * densityScale
    readonly property real sectionSpacing: Kirigami.Units.largeSpacing * 1.5 * densityScale

    readonly property real iconSizeSmall: Kirigami.Units.iconSizes.small
    readonly property real iconSizeMedium: Kirigami.Units.iconSizes.smallMedium
    readonly property real iconSizeLarge: Kirigami.Units.iconSizes.medium

    readonly property real fontSize: Kirigami.Units.gridUnit * 0.9 * densityScale
    readonly property real captionFontSize: Kirigami.Units.gridUnit * 0.75 * densityScale
    readonly property real titleFontSize: Kirigami.Units.gridUnit * 1.5 * densityScale
    readonly property real sectionFontSize: Kirigami.Units.gridUnit * 1.1 * densityScale

    function severityColor(kind) {
        switch (kind) {
        case "success":
        case "positive":
            return positive
        case "warning":
            return warning
        case "error":
        case "negative":
            return negative
        case "info":
            return info
        default:
            return textSecondary
        }
    }
}
