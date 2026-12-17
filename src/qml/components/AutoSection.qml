import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.linuxcontext.app

// A section is a heading on a hairline, not a box. Hierarchy comes from space and type.
ColumnLayout {
    id: root

    property string title
    property string description
    property bool first: false
    property alias trailing: trailingRow.data
    default property alias content: body.data

    spacing: 0

    Accessible.role: Accessible.Grouping
    Accessible.name: root.title

    Rectangle {
        visible: !root.first
        Layout.fillWidth: true
        implicitHeight: 1
        color: AppTheme.border
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: root.first ? 0 : AppTheme.spacing * 3
        spacing: AppTheme.spacing * 2

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2

            Controls.Label {
                Layout.fillWidth: true
                text: root.title
                color: AppTheme.textPrimary
                font.pixelSize: AppTheme.fontSize * 1.1
                font.weight: Font.DemiBold
                wrapMode: Text.WordWrap
                Accessible.role: Accessible.Heading
            }

            Controls.Label {
                visible: root.description.length > 0
                Layout.fillWidth: true
                text: root.description
                color: AppTheme.textSecondary
                font.pixelSize: AppTheme.captionFontSize * 0.95
                wrapMode: Text.WordWrap
            }
        }

        RowLayout {
            id: trailingRow
            Layout.alignment: Qt.AlignTop
            spacing: AppTheme.tightSpacing
        }
    }

    ColumnLayout {
        id: body
        Layout.fillWidth: true
        Layout.topMargin: AppTheme.spacing * 2
        Layout.bottomMargin: AppTheme.spacing * 3
        spacing: AppTheme.spacing * 1.75
    }
}
