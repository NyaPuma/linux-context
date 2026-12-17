import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

// Compact status marker: [dot | icon] + short text.
// tone: "neutral" | "accent" | "positive" | "warning" | "negative"
Rectangle {
    id: root

    property string text
    property string iconName
    property bool dot: false
    property string tone: "neutral"

    readonly property color toneColor: {
        switch (root.tone) {
        case "accent":   return AppTheme.accent
        case "positive": return AppTheme.positive
        case "warning":  return AppTheme.warning
        case "negative": return AppTheme.negative
        default:         return AppTheme.textSecondary
        }
    }

    implicitWidth: row.implicitWidth + AppTheme.mediumSpacing * 2
    implicitHeight: row.implicitHeight + AppTheme.tightSpacing * 1.5
    radius: height / 2
    color: Qt.alpha(root.toneColor, 0.12)
    border.width: 1
    border.color: Qt.alpha(root.toneColor, 0.28)

    Accessible.role: Accessible.StaticText
    Accessible.name: root.text

    RowLayout {
        id: row
        anchors.centerIn: parent
        spacing: AppTheme.tightSpacing

        Rectangle {
            visible: root.dot
            implicitWidth: 6
            implicitHeight: 6
            radius: 3
            color: root.toneColor
        }

        Kirigami.Icon {
            visible: root.iconName.length > 0
            source: root.iconName
            color: root.toneColor
            isMask: true
            Layout.preferredWidth: AppTheme.iconSizeSmall
            Layout.preferredHeight: AppTheme.iconSizeSmall
        }

        Controls.Label {
            text: root.text
            color: root.toneColor
            font.pixelSize: AppTheme.captionFontSize * 0.92
            font.weight: Font.Medium
        }
    }
}
