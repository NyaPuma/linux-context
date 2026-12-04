import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.linuxcontext.app

Controls.GroupBox {
    id: root
    required property var editor

    title: i18n("Permissions concedidas")

    ColumnLayout {
        anchors.fill: parent
        spacing: AppTheme.tightSpacing

        RowLayout {
            Layout.fillWidth: true
            Repeater {
                model: root.editor.permissionNames
                delegate: Controls.CheckBox {
                    required property string modelData
                    text: modelData
                    checked: root.editor.grantedPermissions.indexOf(modelData) >= 0
                    onToggled: root.editor.setPermission(modelData, checked)
                    activeFocusOnTab: true
                    Accessible.name: i18n("Grant permission %1", modelData)
                }
            }
        }

        Controls.Label {
            Layout.fillWidth: true
            text: i18n("Each action still needs to declare the permissions it requires.")
            color: AppTheme.textSecondary
            wrapMode: Text.WordWrap
            Accessible.name: text
        }
    }
}
