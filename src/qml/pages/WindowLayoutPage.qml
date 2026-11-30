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

    ColumnLayout {
        anchors.fill: parent
        spacing: AppTheme.spacing

        AppHeader {
            Layout.fillWidth: true
            title: root.title
            subtitle: root.workspaceId.length > 0 ? i18n("Contexto seleccionado")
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
