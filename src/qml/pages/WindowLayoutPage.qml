import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

Kirigami.Page {
    id: root
    title: i18n("Editor de disposição")

    property string workspaceId: ""

    signal openContext(string contextId)
    signal navigateBackRequested()

    function workspaceName() {
        const id = root.workspaceId
        if (id.length === 0)
            return ""
        for (let i = 0; i < workspaceModel.rowCount(); ++i) {
            const idx = workspaceModel.index(i, 0)
            if (String(workspaceModel.data(idx, Qt.UserRole + 1)) === id)
                return String(workspaceModel.data(idx, Qt.UserRole + 2) || "")
        }
        return ""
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
