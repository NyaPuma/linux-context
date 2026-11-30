import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.linuxcontext.app

RowLayout {
    id: root

    property string title: ""
    property string description: ""

    default property alias actions: actionsRow.data

    spacing: AppTheme.spacing
    Accessible.name: root.title
    Accessible.description: root.description

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 0

        Controls.Label {
            Layout.fillWidth: true
            text: root.title
            font.pixelSize: AppTheme.fontSize
            font.weight: Font.DemiBold
            wrapMode: Text.WordWrap
            Accessible.name: text
        }

        Controls.Label {
            Layout.fillWidth: true
            visible: root.description.length > 0
            text: root.description
            color: AppTheme.textSecondary
            font.pixelSize: AppTheme.captionFontSize
            wrapMode: Text.WordWrap
            Accessible.name: text
        }
    }

    RowLayout {
        id: actionsRow
        spacing: AppTheme.tightSpacing
    }
}
