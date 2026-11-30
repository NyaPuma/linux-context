import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.linuxcontext.app

Controls.Control {
    id: root

    property bool interactive: false
    property color surfaceColor: AppTheme.surface

    signal clicked()

    default property alias contentData: contentLayout.data

    activeFocusOnTab: root.interactive
    padding: AppTheme.spacing
    Accessible.name: i18n("Cartão")
    Accessible.description: root.interactive ? i18n("Prima Enter ou Espaço para abrir.") : ""

    background: Rectangle {
        id: surfaceBackground
        radius: AppTheme.radius
        color: surfaceMouse.containsMouse && root.interactive ? AppTheme.surfaceHover : root.surfaceColor
        border.color: root.activeFocus ? AppTheme.accent : AppTheme.border
        border.width: root.activeFocus ? 2 : 1

        MouseArea {
            id: surfaceMouse
            anchors.fill: parent
            enabled: root.interactive
            cursorShape: Qt.PointingHandCursor
            onClicked: root.clicked()
        }
    }

    contentItem: ColumnLayout {
        id: contentLayout
        spacing: AppTheme.tightSpacing
    }

    Keys.onReturnPressed: function(event) {
        if (root.interactive) {
            root.clicked()
            event.accepted = true
        }
    }

    Keys.onSpacePressed: function(event) {
        if (root.interactive) {
            root.clicked()
            event.accepted = true
        }
    }
}
