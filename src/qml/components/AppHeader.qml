import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.linuxcontext.app

RowLayout {
    id: root

    property string title: ""
    property string subtitle: ""

    default property alias actions: actionsRow.data

    spacing: AppTheme.spacing
    Accessible.name: root.title
    Accessible.description: root.subtitle

    ColumnLayout {
        Layout.fillWidth: true
        spacing: AppTheme.tightSpacing

        Controls.Label {
            Layout.fillWidth: true
            text: root.title
            font.pixelSize: AppTheme.titleFontSize
            font.weight: Font.DemiBold
            wrapMode: Text.WordWrap
            Accessible.name: text
        }

        Controls.Label {
            Layout.fillWidth: true
            visible: root.subtitle.length > 0
            text: root.subtitle
            color: AppTheme.textSecondary
            font.pixelSize: AppTheme.fontSize
            wrapMode: Text.WordWrap
            Accessible.name: text
        }
    }

    // As acções injectadas são Controlos e mantêm a navegação por tabulação.
    RowLayout {
        id: actionsRow
        spacing: AppTheme.tightSpacing
    }
}
