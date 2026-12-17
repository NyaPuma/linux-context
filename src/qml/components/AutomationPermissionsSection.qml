pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.linuxcontext.app

AutoSection {
    id: root

    required property var editor

    title: i18n("Granted permissions")
    description: i18n("Each action declares what it needs; the automation has to grant it.")

    Repeater {
        model: root.editor.permissionNames

        delegate: ColumnLayout {
            id: permission

            required property string modelData

            readonly property var info: root.editor.permissionInfo(permission.modelData)
            readonly property bool granted: root.editor.grantedPermissions.indexOf(permission.modelData) >= 0
            readonly property int usage: root.editor.permissionUsage(permission.modelData)

            Layout.fillWidth: true
            spacing: 0

            AutoToggle {
                Layout.fillWidth: true
                text: permission.info.title
                description: permission.info.detail
                on: permission.granted
                onUserToggled: (value) => root.editor.setPermission(permission.modelData, value)
                Accessible.name: i18n("Grant permission %1", permission.modelData)
            }

            Controls.Label {
                visible: permission.usage > 0
                Layout.fillWidth: true
                Layout.topMargin: AppTheme.tightSpacing
                text: permission.granted
                      ? i18np("%1 action uses this.", "%1 actions use this.", permission.usage)
                      : i18np("%1 action needs this but it isn't granted, so it will fail.",
                              "%1 actions need this but it isn't granted, so they will fail.", permission.usage)
                color: permission.granted ? AppTheme.textSecondary : AppTheme.warning
                font.pixelSize: AppTheme.captionFontSize * 0.95
                wrapMode: Text.WordWrap
            }
        }
    }
}
