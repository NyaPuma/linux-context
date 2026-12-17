import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

// Section index with a sliding underline. model: [{ icon, label }]
Item {
    id: root

    property var model: []
    property int currentIndex: 0
    property bool compact: false

    readonly property Item currentItem: {
        repeater.count
        return repeater.itemAt(root.currentIndex)
    }

    signal activated(int index)

    implicitHeight: Math.round(AppTheme.fontSize * 2.6)
    implicitWidth: row.implicitWidth

    Row {
        id: row
        spacing: AppTheme.spacing * 0.5

        Repeater {
            id: repeater
            model: root.model

            delegate: Controls.AbstractButton {
                id: tab

                required property int index
                required property var modelData
                readonly property bool current: root.currentIndex === tab.index

                height: root.height
                hoverEnabled: true
                focusPolicy: Qt.StrongFocus
                activeFocusOnTab: true
                leftPadding: AppTheme.spacing * 1.25
                rightPadding: AppTheme.spacing * 1.25
                onClicked: root.activated(tab.index)

                Accessible.role: Accessible.PageTab
                Accessible.name: tab.modelData.label
                Accessible.selected: tab.current

                Controls.ToolTip.visible: tab.hovered && root.compact
                Controls.ToolTip.text: tab.modelData.label
                Controls.ToolTip.delay: Kirigami.Units.toolTipDelay

                contentItem: RowLayout {
                    spacing: AppTheme.tightSpacing * 1.5

                    Kirigami.Icon {
                        source: tab.modelData.icon
                        isMask: true
                        color: tab.current ? AppTheme.accent : AppTheme.textSecondary
                        Layout.preferredWidth: AppTheme.iconSizeSmall
                        Layout.preferredHeight: AppTheme.iconSizeSmall
                    }

                    Controls.Label {
                        visible: !root.compact
                        text: tab.modelData.label
                        color: tab.current ? AppTheme.textPrimary : (tab.hovered ? AppTheme.textPrimary : AppTheme.textSecondary)
                        font.pixelSize: AppTheme.captionFontSize * 1.02
                        font.weight: tab.current ? Font.DemiBold : Font.Normal
                    }
                }

                background: Rectangle {
                    radius: AppTheme.radius * 2
                    color: "transparent"
                    border.width: 2
                    border.color: tab.visualFocus ? AppTheme.focusRing : "transparent"
                    anchors.margins: 3
                }
            }
        }
    }

    Rectangle {
        visible: root.currentItem !== null && root.currentIndex >= 0
        height: 2
        radius: 1
        color: AppTheme.accent
        y: root.height - height
        x: root.currentItem ? root.currentItem.x + AppTheme.spacing : 0
        width: root.currentItem ? Math.max(0, root.currentItem.width - AppTheme.spacing * 2) : 0

        Behavior on x {
            NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
        }

        Behavior on width {
            NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
        }
    }
}
