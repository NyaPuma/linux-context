import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Controls.Dialog {
    id: root

    title: i18n("Resultados da activação")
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
                Accessible.name: i18n("A activar contexto")
            }

            Controls.Label {
                Layout.fillWidth: true
                text: i18n("A activar as acções do contexto...")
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
            Accessible.name: i18n("Resultados da activação")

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
            text: i18n("Activação terminada. Cada linha indica sucesso ou falha.")
            color: Kirigami.Theme.disabledTextColor
            wrapMode: Text.WordWrap
            Accessible.name: text
        }

        Controls.Button {
            Layout.alignment: Qt.AlignRight
            text: i18n("Cancelar")
            icon.name: "dialog-cancel"
            enabled: activationService.active
            onClicked: activationService.cancelActivation()
            Accessible.name: text
        }
    }
}
