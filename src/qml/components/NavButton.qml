import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

Controls.AbstractButton {
    id: root

    property bool selected: false
    property bool compact: false
    property string badgeText: ""

    activeFocusOnTab: true
    implicitHeight: Math.max(Kirigami.Units.gridUnit * 2, 36)
    implicitWidth: compact ? implicitHeight : 200
    hoverEnabled: true

    Accessible.name: root.text
    Accessible.description: root.selected ? i18n("Active section") : ""

    background: Rectangle {
        radius: AppTheme.radius
        color: root.selected ? Qt.rgba(AppTheme.accent.r, AppTheme.accent.g, AppTheme.accent.b, 0.18)
              : root.hovered || root.activeFocus ? AppTheme.surfaceHover
                                                 : "transparent"
        border.color: root.activeFocus ? AppTheme.accent : "transparent"
        border.width: root.activeFocus ? 1 : 0
    }

    contentItem: RowLayout {
        spacing: AppTheme.tightSpacing
        anchors.fill: parent
        anchors.leftMargin: root.compact ? 0 : AppTheme.spacing
        anchors.rightMargin: root.compact ? 0 : AppTheme.tightSpacing

        Kirigami.Icon {
            Layout.alignment: Qt.AlignVCenter | (root.compact ? Qt.AlignHCenter : Qt.AlignLeft)
            Layout.preferredWidth: Kirigami.Units.iconSizes.smallMedium
            Layout.preferredHeight: Kirigami.Units.iconSizes.smallMedium
            source: root.icon.name
            color: root.selected ? AppTheme.accent : AppTheme.textPrimary
        }

        Controls.Label {
            Layout.fillWidth: true
            visible: !root.compact
            text: root.text
            color: root.selected ? AppTheme.accent : AppTheme.textPrimary
            font.weight: root.selected ? Font.DemiBold : Font.Normal
            elide: Text.ElideRight
        }

        Rectangle {
            visible: !root.compact && root.badgeText.length > 0
            radius: height / 2
            color: AppTheme.surfaceAlt
            border.color: AppTheme.border
            implicitHeight: badgeLabel.implicitHeight + 4
            implicitWidth: Math.max(implicitHeight, badgeLabel.implicitWidth + 10)

            Controls.Label {
                id: badgeLabel
                anchors.centerIn: parent
                text: root.badgeText
                font.pixelSize: AppTheme.captionFontSize
                color: AppTheme.textSecondary
            }
        }
    }
}
