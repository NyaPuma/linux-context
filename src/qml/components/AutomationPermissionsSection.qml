import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.linuxcontext.app

Controls.GroupBox {
    id: root
    required property var editor

    title: i18n("Permissões concedidas")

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
                    Accessible.name: i18n("Conceder permissão %1", modelData)
                }
            }
        }

        Controls.Label {
            Layout.fillWidth: true
            text: i18n("Cada acção ainda precisa de declarar as permissões que exige.")
            color: AppTheme.textSecondary
            wrapMode: Text.WordWrap
            Accessible.name: text
        }
    }
}
