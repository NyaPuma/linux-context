import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

// Switch or checkbox row with an optional explanation underneath.
// State is owned by the parent (`on`); the row reports userToggled(value).
Controls.AbstractButton {
    id: root

    property bool on: false
    property string description
    property string kind: "switch"      // switch | check

    readonly property color onAccent: (0.299 * AppTheme.accent.r + 0.587 * AppTheme.accent.g
                                       + 0.114 * AppTheme.accent.b) > 0.5 ? "#10242a" : "#ffffff"

    signal userToggled(bool value)

    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    activeFocusOnTab: true
    topPadding: AppTheme.tightSpacing
    bottomPadding: AppTheme.tightSpacing
    onClicked: root.userToggled(!root.on)

    Accessible.role: Accessible.CheckBox
    Accessible.checkable: true
    Accessible.checked: root.on
    Accessible.name: root.text
    Accessible.description: root.description

    contentItem: RowLayout {
        spacing: AppTheme.spacing * 1.5

        Rectangle {
            visible: root.kind === "check"
            Layout.alignment: Qt.AlignTop
            implicitWidth: Math.round(AppTheme.fontSize * 1.15)
            implicitHeight: implicitWidth
            radius: AppTheme.radius * 1.5
            color: root.on ? AppTheme.accent : "transparent"
            border.width: 1
            border.color: root.on ? AppTheme.accent : AppTheme.textSecondary

            Kirigami.Icon {
                anchors.centerIn: parent
                width: parent.width * 0.8
                height: width
                visible: root.on
                source: "checkmark"
                isMask: true
                color: root.onAccent
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2

            Controls.Label {
                Layout.fillWidth: true
                text: root.text
                color: AppTheme.textPrimary
                font.pixelSize: AppTheme.captionFontSize * 1.05
                wrapMode: Text.WordWrap
            }

            Controls.Label {
                visible: root.description.length > 0
                Layout.fillWidth: true
                text: root.description
                color: AppTheme.textSecondary
                font.pixelSize: AppTheme.captionFontSize * 0.92
                wrapMode: Text.WordWrap
            }
        }

        Item {
            visible: root.kind === "switch"
            Layout.alignment: Qt.AlignTop
            implicitWidth: Math.round(AppTheme.fontSize * 2.3)
            implicitHeight: Math.round(AppTheme.fontSize * 1.3)

            Rectangle {
                anchors.fill: parent
                radius: height / 2
                color: root.on ? AppTheme.accent : AppTheme.surfaceAlt
                border.width: 1
                border.color: root.on ? AppTheme.accent : AppTheme.textSecondary

                Behavior on color {
                    ColorAnimation { duration: Kirigami.Units.shortDuration }
                }
            }

            Rectangle {
                readonly property real inset: 3
                width: parent.height - inset * 2
                height: width
                radius: width / 2
                y: inset
                x: root.on ? parent.width - width - inset : inset
                color: root.on ? root.onAccent : AppTheme.textSecondary

                Behavior on x {
                    NumberAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic }
                }
            }
        }
    }

    background: Rectangle {
        radius: AppTheme.radius * 2
        color: "transparent"
        border.width: 2
        border.color: root.visualFocus ? AppTheme.focusRing : "transparent"
    }
}
