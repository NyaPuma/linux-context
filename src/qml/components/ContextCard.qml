import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

Surface {
    id: root

    property string workspaceId: ""
    property string name: ""
    property string description: ""
    property string iconName: ""
    property string accentColor: ""
    property var tags: []
    property bool favorite: false

    // As páginas injectam os itens de menu; o cartão não conhece acções de negócio.
    property alias menuItems: contextMenu.contentData

    interactive: true
    Accessible.name: i18n("Contexto %1", root.name)
    Accessible.description: root.description.length > 0 ? root.description : i18n("Sem descrição")

    RowLayout {
        Layout.fillWidth: true
        spacing: AppTheme.spacing

        Rectangle {
            Layout.fillHeight: true
            Layout.preferredWidth: AppTheme.tightSpacing
            color: root.accentColor.length > 0 ? root.accentColor : AppTheme.accent
            radius: AppTheme.radius / 2
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: AppTheme.tightSpacing

            RowLayout {
                Layout.fillWidth: true
                spacing: AppTheme.tightSpacing

                Kirigami.Icon {
                    source: root.iconName.length > 0 ? root.iconName : "folder"
                    Layout.preferredWidth: Kirigami.Units.iconSizes.medium
                    Layout.preferredHeight: Kirigami.Units.iconSizes.medium
                    Accessible.name: i18n("Ícone do contexto")
                }

                Controls.Label {
                    Layout.fillWidth: true
                    text: root.favorite ? "★ " + root.name : root.name
                    font.pixelSize: AppTheme.fontSize
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                    Accessible.name: text
                }
            }

            Controls.Label {
                Layout.fillWidth: true
                text: root.description.length > 0 ? root.description : i18n("Sem descrição")
                color: AppTheme.textSecondary
                font.pixelSize: AppTheme.captionFontSize
                wrapMode: Text.WordWrap
                Accessible.name: text
            }

            Controls.Label {
                Layout.fillWidth: true
                visible: root.tags.length > 0
                text: root.tags.join(", ")
                color: AppTheme.textSecondary
                font.pixelSize: AppTheme.captionFontSize
                elide: Text.ElideRight
                Accessible.name: i18n("Etiquetas: %1", text)
            }
        }

        Controls.ToolButton {
            id: menuButton
            text: i18n("Acções rápidas")
            icon.name: "application-menu"
            display: Controls.AbstractButton.IconOnly
            activeFocusOnTab: true
            Accessible.name: text
            Accessible.description: i18n("Abre o menu de acções do contexto")
            onClicked: contextMenu.popup(menuButton)
            Controls.ToolTip.visible: hovered
            Controls.ToolTip.text: text
        }
    }

    Controls.Menu {
        id: contextMenu
    }
}
