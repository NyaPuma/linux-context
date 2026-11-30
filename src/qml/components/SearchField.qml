import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

Controls.Frame {
    id: root

    property alias text: field.text
    property string placeholderText: i18n("Pesquisar...")

    signal cleared()

    padding: AppTheme.tightSpacing

    background: Rectangle {
        radius: AppTheme.radius
        color: AppTheme.surface
        border.color: AppTheme.border
        border.width: 1
    }

    Accessible.name: i18n("Pesquisar")
    Accessible.description: root.placeholderText

    RowLayout {
        anchors.fill: parent
        spacing: AppTheme.tightSpacing

        Kirigami.Icon {
            source: "search"
            Layout.preferredWidth: Kirigami.Units.iconSizes.small
            Layout.preferredHeight: Kirigami.Units.iconSizes.small
            Accessible.name: i18n("Pesquisar")
        }

        Controls.TextField {
            id: field
            Layout.fillWidth: true
            placeholderText: root.placeholderText
            font.pixelSize: AppTheme.fontSize
            background: null
            Accessible.name: i18n("Pesquisar")
            Accessible.description: root.placeholderText

            Keys.onEscapePressed: function(event) {
                if (text.length > 0) {
                    root.clear()
                    event.accepted = true
                }
            }
        }

        Controls.ToolButton {
            visible: field.text.length > 0
            icon.name: "edit-clear"
            display: Controls.AbstractButton.IconOnly
            activeFocusOnTab: true
            Accessible.name: i18n("Limpar pesquisa")
            onClicked: root.clear()
        }
    }

    function clear() {
        field.text = ""
        field.forceActiveFocus()
        root.cleared()
    }
}
