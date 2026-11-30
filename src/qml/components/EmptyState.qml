import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

ColumnLayout {
    id: root

    // "empty" | "busy" | "error"
    property string mode: "empty"
    property string title: ""
    property string message: ""
    property string actionText: ""

    signal actionTriggered()

    spacing: AppTheme.spacing
    Accessible.name: root.title
    Accessible.description: root.message

    Controls.BusyIndicator {
        Layout.alignment: Qt.AlignHCenter
        visible: root.mode === "busy"
        running: visible
        Accessible.name: i18n("A carregar")
    }

    Kirigami.Icon {
        Layout.alignment: Qt.AlignHCenter
        Layout.preferredWidth: Kirigami.Units.iconSizes.huge
        Layout.preferredHeight: Kirigami.Units.iconSizes.huge
        visible: root.mode !== "busy"
        source: root.mode === "error" ? "dialog-warning" : "view-empty"
        color: root.mode === "error" ? AppTheme.negative : AppTheme.textSecondary
        Accessible.name: i18n("Estado vazio")
    }

    Controls.Label {
        Layout.fillWidth: true
        visible: root.mode !== "busy" && root.title.length > 0
        text: root.title
        font.pixelSize: AppTheme.titleFontSize
        font.weight: Font.DemiBold
        wrapMode: Text.WordWrap
        horizontalAlignment: Text.AlignHCenter
        Accessible.name: text
    }

    Controls.Label {
        Layout.fillWidth: true
        visible: root.mode !== "busy" && root.message.length > 0
        text: root.message
        color: root.mode === "error" ? AppTheme.negative : AppTheme.textSecondary
        font.pixelSize: AppTheme.fontSize
        wrapMode: Text.WordWrap
        horizontalAlignment: Text.AlignHCenter
        Accessible.name: text
    }

    Controls.Button {
        Layout.alignment: Qt.AlignHCenter
        visible: root.mode !== "busy" && root.actionText.length > 0
        text: root.actionText
        icon.name: "list-add"
        activeFocusOnTab: true
        Accessible.name: text
        onClicked: root.actionTriggered()
    }
}
