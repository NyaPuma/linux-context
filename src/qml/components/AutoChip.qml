import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

// Toggle / choice chip. State is owned by the parent (`on`), the chip only reports clicks,
// so declarative bindings on `on` are never broken.
Controls.AbstractButton {
    id: root

    property bool on: false
    property bool radio: false
    property string iconName
    property string tone: "accent"     // accent | warning
    property string hint

    readonly property color toneColor: root.tone === "warning" ? AppTheme.warning : AppTheme.accent

    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    activeFocusOnTab: true
    implicitHeight: Math.round(AppTheme.fontSize * 1.85)
    implicitWidth: implicitContentWidth + leftPadding + rightPadding
    leftPadding: AppTheme.spacing * 1.5
    rightPadding: AppTheme.spacing * 1.5

    Accessible.role: root.radio ? Accessible.RadioButton : Accessible.CheckBox
    Accessible.checkable: true
    Accessible.checked: root.on
    Accessible.name: root.text

    Controls.ToolTip.visible: root.hovered && root.hint.length > 0
    Controls.ToolTip.text: root.hint
    Controls.ToolTip.delay: Kirigami.Units.toolTipDelay

    contentItem: RowLayout {
        spacing: AppTheme.tightSpacing * 1.5

        Kirigami.Icon {
            readonly property string glyph: root.iconName.length > 0 ? root.iconName : (root.on ? "checkmark" : "")
            visible: glyph.length > 0
            source: glyph
            isMask: true
            color: root.on ? root.toneColor : AppTheme.textSecondary
            Layout.preferredWidth: AppTheme.iconSizeSmall
            Layout.preferredHeight: AppTheme.iconSizeSmall
        }

        Controls.Label {
            text: root.text
            color: root.on ? root.toneColor : AppTheme.textPrimary
            font.pixelSize: AppTheme.captionFontSize
            font.weight: root.on ? Font.DemiBold : Font.Normal
        }
    }

    background: Rectangle {
        radius: height / 2
        color: root.on ? Qt.alpha(root.toneColor, 0.14)
                       : root.hovered ? AppTheme.surfaceAlt : Qt.alpha(AppTheme.surfaceAlt, 0)
        border.width: root.on ? 2 : 1
        border.color: root.on ? Qt.alpha(root.toneColor, 0.65) : AppTheme.border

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
