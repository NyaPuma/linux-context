import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.linuxcontext.app

ColumnLayout {
    id: root
    required property var editor

    spacing: AppTheme.tightSpacing

    SectionHeader {
        Layout.fillWidth: true
        title: i18n("Pré-visualização e estado")
        description: i18n("Resultado da pré-visualização e mensagens da última acção.")
    }

    Repeater {
        model: root.editor.previewLines
        delegate: Controls.Label {
            Layout.fillWidth: true
            text: modelData
            color: AppTheme.textSecondary
            wrapMode: Text.WordWrap
            Accessible.name: text
        }
    }

    Controls.Label {
        Layout.fillWidth: true
        visible: root.editor.statusMessage.length > 0
        text: root.editor.statusMessage
        color: AppTheme.positive
        wrapMode: Text.WordWrap
        Accessible.name: text
    }

    Controls.Label {
        Layout.fillWidth: true
        visible: automationEngine.saveError.length > 0
        text: automationEngine.saveError
        color: AppTheme.negative
        wrapMode: Text.WordWrap
        Accessible.name: text
    }
}
