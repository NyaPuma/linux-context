import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Controls.Dialog {
    id: root

    property string workspaceId: ""
    property bool confirmActivation: false

    // O chamador activa o contexto e abre o diálogo de resultados ao receber este sinal.
    signal activationConfirmed(string workspaceId)

    title: root.confirmActivation ? i18n("Confirmar acções")
                                  : i18n("Pré-visualização das acções")
    modal: true
    standardButtons: Controls.Dialog.NoButton
    width: Math.min(parent.width - Kirigami.Units.largeSpacing * 4, 600)
    height: Math.min(parent.height - Kirigami.Units.largeSpacing * 4, 480)

    ColumnLayout {
        anchors.fill: parent
        spacing: Kirigami.Units.smallSpacing

        Controls.Label {
            Layout.fillWidth: true
            visible: activationService.previewStatus === "error"
            text: i18n("Não foi possível pré-visualizar as acções: %1",
                       activationService.previewList.length > 0
                       ? activationService.previewList[0] : i18n("erro desconhecido"))
            color: Kirigami.Theme.negativeTextColor
            wrapMode: Text.WordWrap
            Accessible.name: text
        }

        Controls.Label {
            Layout.fillWidth: true
            visible: activationService.previewStatus === "empty"
            text: i18n("Este contexto não tem acções para pré-visualizar.")
            color: Kirigami.Theme.disabledTextColor
            wrapMode: Text.WordWrap
            Accessible.name: text
        }

        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: activationService.previewStatus === "ready"
            model: activationService.previewList
            clip: true
            spacing: Kirigami.Units.smallSpacing
            focus: true
            keyNavigationEnabled: true
            Accessible.name: i18n("Acções do contexto")

            delegate: Controls.Label {
                width: ListView.view.width
                text: modelData
                wrapMode: Text.WordWrap
                Accessible.name: text
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }

            Controls.Button {
                visible: !root.confirmActivation
                text: i18n("Fechar")
                onClicked: root.close()
                Accessible.name: text
            }

            Controls.Button {
                visible: root.confirmActivation
                text: i18n("Cancelar")
                onClicked: root.close()
                Accessible.name: text
            }

            Controls.Button {
                visible: root.confirmActivation
                text: i18n("Executar acções")
                icon.name: "system-run"
                enabled: activationService.previewStatus === "ready" && !activationService.active
                Accessible.name: text
                onClicked: {
                    root.close()
                    root.activationConfirmed(root.workspaceId)
                }
            }
        }
    }

    function openFor(id, confirm) {
        root.workspaceId = id
        root.confirmActivation = confirm
        activationService.showPreview(id)
        root.open()
    }
}
