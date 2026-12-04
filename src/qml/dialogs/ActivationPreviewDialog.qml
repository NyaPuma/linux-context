import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Controls.Dialog {
    id: root

    property string workspaceId: ""
    property bool confirmActivation: false

    // The caller activates the context and opens the results dialog when it receives this signal.
    signal activationConfirmed(string workspaceId)

    title: root.confirmActivation ? i18n("Confirm actions")
                                  : i18n("Preview das actions")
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
            text: i18n("Could not preview actions: %1",
                       activationService.previewList.length > 0
                       ? activationService.previewList[0] : i18n("erro desconhecido"))
            color: Kirigami.Theme.negativeTextColor
            wrapMode: Text.WordWrap
            Accessible.name: text
        }

        Controls.Label {
            Layout.fillWidth: true
            visible: activationService.previewStatus === "empty"
            text: i18n("Este context not tem actions para preview.")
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
            Accessible.name: i18n("Context actions")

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
                text: i18n("Close")
                onClicked: root.close()
                Accessible.name: text
            }

            Controls.Button {
                visible: root.confirmActivation
                text: i18n("Cancel")
                onClicked: root.close()
                Accessible.name: text
            }

            Controls.Button {
                visible: root.confirmActivation
                text: i18n("Run actions")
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
