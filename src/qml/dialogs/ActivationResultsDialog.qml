import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Controls.Dialog {
    id: root

    title: i18n("Activation results")
    modal: true
    standardButtons: Controls.Dialog.Close
    width: Math.min(parent.width - Kirigami.Units.largeSpacing * 4, 600)
    height: Math.min(parent.height - Kirigami.Units.largeSpacing * 4, 480)

    ColumnLayout {
        anchors.fill: parent
        spacing: Kirigami.Units.smallSpacing

        RowLayout {
            Layout.fillWidth: true
            visible: activationService.active && activationService.resultList.length === 0

            Controls.BusyIndicator {
                running: visible
                Accessible.name: i18n("Activating context")
            }

            Controls.Label {
                Layout.fillWidth: true
                text: i18n("Activating context actions...")
                color: Kirigami.Theme.disabledTextColor
                wrapMode: Text.WordWrap
                Accessible.name: text
            }
        }

        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: activationService.resultList.length > 0
            model: activationService.resultList
            clip: true
            spacing: Kirigami.Units.smallSpacing
            focus: true
            keyNavigationEnabled: true
            Accessible.name: i18n("Activation results")

            delegate: Controls.Label {
                width: ListView.view.width
                text: modelData
                wrapMode: Text.WordWrap
                Accessible.name: text
            }
        }

        Controls.Label {
            Layout.fillWidth: true
            visible: !activationService.active && activationService.resultList.length > 0
            text: i18n("Activation finished. Each line indicates success or failure.")
            color: Kirigami.Theme.disabledTextColor
            wrapMode: Text.WordWrap
            Accessible.name: text
        }

        Controls.Button {
            Layout.alignment: Qt.AlignRight
            text: i18n("Cancel")
            icon.name: "dialog-cancel"
            enabled: activationService.active
            onClicked: activationService.cancelActivation()
            Accessible.name: text
        }
    }
}
