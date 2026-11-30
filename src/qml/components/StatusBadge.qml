import QtQuick
import QtQuick.Controls as Controls
import org.linuxcontext.app

Controls.Label {
    id: root

    property string severity: "info"

    font.pixelSize: AppTheme.captionFontSize
    font.weight: Font.Medium
    color: AppTheme.severityColor(root.severity)
    padding: AppTheme.tightSpacing
    background: Rectangle {
        radius: AppTheme.radius / 2
        color: AppTheme.surfaceAlt
    }

    Accessible.name: text
    Accessible.description: i18n("Estado: %1", root.severity)
}
