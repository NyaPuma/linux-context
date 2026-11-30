pragma Singleton

import QtQml
import QtQuick
import org.kde.kirigami as Kirigami

// Tokens partilhados apenas pelas páginas e componentes novos.
// Os editores existentes não importam este singleton, para manter o QuickTest actual isolado.
QtObject {
    readonly property bool dark: settingsModel.theme === "Dark"
        || (settingsModel.theme === "System" && settingsModel.backgroundColor.hslLightness < 0.5)
    readonly property real densityScale: settingsModel.density === "Compact" ? 0.8 : 1

    readonly property color accent: dark ? "#4DD0E1" : "#0E7490"
    readonly property color surface: settingsModel.backgroundColor
    readonly property color surfaceAlt: dark ? Qt.lighter(surface, 1.12) : Qt.darker(surface, 1.04)
    readonly property color surfaceHover: dark ? Qt.lighter(surface, 1.18) : Qt.darker(surface, 1.08)
    readonly property color border: dark ? Qt.rgba(1, 1, 1, 0.12) : Qt.rgba(0, 0, 0, 0.14)

    readonly property color textPrimary: settingsModel.textColor
    readonly property color textSecondary: settingsModel.disabledTextColor
    readonly property color highlight: settingsModel.highlightColor
    readonly property color highlightedText: settingsModel.highlightedTextColor
    readonly property color positive: settingsModel.positiveTextColor
    readonly property color negative: settingsModel.negativeTextColor
    // settingsModel não tem papel de aviso; o valor fica centralizado aqui.
    readonly property color warning: dark ? "#F0B232" : "#8A5A00"

    readonly property real radius: Kirigami.Units.smallSpacing
    readonly property real spacing: Kirigami.Units.largeSpacing * densityScale
    readonly property real tightSpacing: Kirigami.Units.smallSpacing * densityScale
    readonly property real fontSize: Kirigami.Units.gridUnit * 0.9 * densityScale
    readonly property real captionFontSize: Kirigami.Units.gridUnit * 0.75 * densityScale
    readonly property real titleFontSize: Kirigami.Units.gridUnit * 1.5 * densityScale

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
        default:
            return textSecondary
        }
    }
}
