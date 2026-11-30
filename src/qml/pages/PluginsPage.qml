import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

Kirigami.Page {
    id: root
    title: i18n("Plugins")

    property string workspaceId: ""

    signal openContext(string contextId)
    signal navigateBackRequested()

    ColumnLayout {
        anchors.fill: parent
        spacing: AppTheme.spacing

        AppHeader {
            Layout.fillWidth: true
            title: root.title
            subtitle: i18n("Metadados declarativos; nenhum código de plugin é executado")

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

            Plugins {
                id: editor
                Layout.fillWidth: true
                Layout.fillHeight: true
                title: ""
            }
        }
    }
}
