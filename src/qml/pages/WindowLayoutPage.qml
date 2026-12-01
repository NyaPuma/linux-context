import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

Kirigami.Page {
    id: root
    title: i18n("Editor de disposição")

    property string workspaceId: ""
    property int _modelRev: 0

    signal openContext(string contextId)
    signal navigateBackRequested()

    Connections {
        target: workspaceModel
        function onDataChanged() { root._modelRev += 1 }
        function onRowsRemoved() { root._modelRev += 1 }
        function onRowsInserted() { root._modelRev += 1 }
        function onModelReset() { root._modelRev += 1 }
    }

    function workspaceName() {
        const _rev = root._modelRev
        const id = root.workspaceId
        if (id.length === 0)
            return ""
        return String(workspaceModel.workspaceInfo(id).name || "")
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: AppTheme.spacing

        AppHeader {
            Layout.fillWidth: true
            title: root.title
            subtitle: root.workspaceId.length > 0
                      ? (root.workspaceName().length > 0 ? root.workspaceName() : i18n("Contexto seleccionado"))
                      : i18n("Sem contexto seleccionado")

            Controls.ToolButton {
                text: i18n("Voltar")
                icon.name: "go-previous"
                activeFocusOnTab: true
                onClicked: root.navigateBackRequested()
                Accessible.name: text
            }
        }

        Surface {
            Layout.fillWidth: true
            Layout.fillHeight: true

            LayoutEditor {
                id: editor
                Layout.fillWidth: true
                Layout.fillHeight: true
                title: ""
                workspaceId: root.workspaceId
                onCloseRequested: root.navigateBackRequested()
            }
        }
    }
}
