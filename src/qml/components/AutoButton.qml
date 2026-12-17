import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

// Button with four voices:
//   primary   - the one thing to do here
//   secondary - a peer action
//   ghost     - low emphasis (toolbars, list rows)
//   danger    - destructive
Controls.AbstractButton {
    id: root

    property string kind: "secondary"
    property string iconName
    property bool iconOnly: false
    property bool busy: false
    property string hint

    readonly property string tip: root.hint.length > 0 ? root.hint : (root.iconOnly ? root.text : "")
    readonly property color onAccent: root.luma(AppTheme.accent) > 0.5 ? "#10242a" : "#ffffff"
    readonly property color ink: {
        if (root.kind === "primary")
            return root.onAccent
        if (root.kind === "danger")
            return AppTheme.negative
        return AppTheme.textPrimary
    }
    readonly property color fill: {
        switch (root.kind) {
        case "primary":
            return root.down ? Qt.darker(AppTheme.accent, 1.2)
                             : root.hovered ? Qt.lighter(AppTheme.accent, 1.1) : AppTheme.accent
        case "secondary":
            return root.down ? AppTheme.surfacePressed
                             : root.hovered ? AppTheme.surfaceHover : AppTheme.surfaceAlt
        case "danger":
            return Qt.alpha(AppTheme.negative, root.down ? 0.22 : root.hovered ? 0.12 : 0)
        default:
            return root.down ? AppTheme.surfacePressed
                             : root.hovered ? AppTheme.surfaceAlt : Qt.alpha(AppTheme.surfaceAlt, 0)
        }
    }

    function luma(c) {
        return 0.299 * c.r + 0.587 * c.g + 0.114 * c.b
    }

    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    activeFocusOnTab: true
    implicitHeight: Math.round(AppTheme.fontSize * 2.15)
    implicitWidth: root.iconOnly ? implicitHeight
                                 : Math.max(implicitHeight, implicitContentWidth + leftPadding + rightPadding)
    leftPadding: root.iconOnly ? 0 : AppTheme.spacing * 1.75
    rightPadding: leftPadding
    opacity: root.enabled ? 1 : 0.45

    Accessible.role: Accessible.Button
    Accessible.name: root.text.length > 0 ? root.text : root.hint

    Controls.ToolTip.visible: root.hovered && root.tip.length > 0
    Controls.ToolTip.text: root.tip
    Controls.ToolTip.delay: Kirigami.Units.toolTipDelay

    contentItem: Item {
        implicitWidth: row.implicitWidth
        implicitHeight: row.implicitHeight

        RowLayout {
            id: row
            anchors.centerIn: parent
            spacing: AppTheme.tightSpacing * 1.5

            Controls.BusyIndicator {
                visible: root.busy
                running: visible
                padding: 0
                Layout.preferredWidth: AppTheme.iconSizeSmall
                Layout.preferredHeight: AppTheme.iconSizeSmall
            }

            Kirigami.Icon {
                visible: !root.busy && root.iconName.length > 0
                source: root.iconName
                color: root.ink
                isMask: true
                Layout.preferredWidth: AppTheme.iconSizeSmall
                Layout.preferredHeight: AppTheme.iconSizeSmall
            }

            Controls.Label {
                visible: !root.iconOnly && root.text.length > 0
                text: root.text
                color: root.ink
                font.pixelSize: AppTheme.captionFontSize * 1.05
                font.weight: Font.Medium
            }
        }
    }

    background: Rectangle {
        radius: AppTheme.radius * 2
        color: root.fill
        border.width: root.kind === "secondary" ? 1 : 0
        border.color: AppTheme.border

        Behavior on color {
            ColorAnimation { duration: Kirigami.Units.shortDuration }
        }

        Rectangle {
            anchors.fill: parent
            anchors.margins: -3
            radius: parent.radius + 3
            color: "transparent"
            border.width: 2
            border.color: AppTheme.focusRing
            visible: root.visualFocus
        }
    }
}
