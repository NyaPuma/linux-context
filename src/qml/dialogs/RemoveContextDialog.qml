import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Controls.Dialog {
    id: root

    property string workspaceId: ""
    property string workspaceName: ""

    title: i18n("Remove context")
    modal: true
    standardButtons: Controls.Dialog.NoButton
    width: Math.min(parent.width - Kirigami.Units.largeSpacing * 4, 520)

    ColumnLayout {
        width: parent.width
        spacing: Kirigami.Units.mediumSpacing

        Controls.Label {
            Layout.fillWidth: true
            text: i18n("You are about to remove the context '%1' and all its actions, layouts, and automations. This action cannot be undone.",
                       root.workspaceName)
            wrapMode: Text.WordWrap
            Accessible.name: text
        }

        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }

            Controls.Button {
                text: i18n("Cancel")
                onClicked: root.close()
                Accessible.name: text
            }

            Controls.Button {
                text: i18n("Remove")
                icon.name: "edit-delete"
                onClicked: {
                    workspaceModel.removeWorkspace(root.workspaceId)
                    root.close()
                }
                Accessible.name: text
            }
        }
    }

    function openFor(id, name) {
        root.workspaceId = id
        root.workspaceName = name
        root.open()
    }
}
