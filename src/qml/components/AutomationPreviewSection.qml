pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

AutoSection {
    id: root

    required property var editor

    title: i18n("Preview")
    description: i18n("What the engine will do, step by step. Updates as you edit.")

    Repeater {
        model: root.editor.previewLines

        delegate: RowLayout {
            id: line

            required property string modelData

            readonly property bool problem: /^(Refused|Invalid|Unknown|Failed)/.test(line.modelData)

            Layout.fillWidth: true
            spacing: AppTheme.spacing * 1.25

            Rectangle {
                Layout.fillHeight: true
                implicitWidth: 2
                radius: 1
                color: line.problem ? AppTheme.warning : AppTheme.border
            }

            Controls.Label {
                Layout.fillWidth: true
                text: line.modelData
                wrapMode: Text.Wrap
                color: line.problem ? AppTheme.warning : AppTheme.textPrimary
                font.family: Kirigami.Theme.fixedWidthFont.family
                font.pixelSize: AppTheme.captionFontSize
            }
        }
    }

    Controls.Label {
        visible: root.editor.previewLines.length === 0
        Layout.fillWidth: true
        text: i18n("Nothing to preview yet.")
        color: AppTheme.textSecondary
        font.pixelSize: AppTheme.captionFontSize
        wrapMode: Text.WordWrap
    }
}
