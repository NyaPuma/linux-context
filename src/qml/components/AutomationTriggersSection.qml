import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.linuxcontext.app

Controls.GroupBox {
    id: root
    required property var editor

    title: i18n("Trigger and consent")

    ColumnLayout {
        anchors.fill: parent
        spacing: AppTheme.tightSpacing

        RowLayout {
            Layout.fillWidth: true
            Controls.Label { text: i18n("Trigger type") }
            Controls.ComboBox {
                Layout.fillWidth: true
                model: root.editor.triggerTypes
                currentIndex: root.editor.automationTriggerIndex
                onActivated: root.editor.automationTriggerIndex = currentIndex
                Accessible.name: i18n("Automation trigger")
                activeFocusOnTab: true
            }
        }

        RowLayout {
            Layout.fillWidth: true
            visible: automationEngine.triggerRequiresConsent(root.editor.triggerValue())
                     && root.editor.triggerValue() === "fileAppeared"
            Controls.Label { text: i18n("File path") }
            Controls.TextField {
                Layout.fillWidth: true
                placeholderText: i18n("/path/to/file")
                text: root.editor.automationTriggerPath
                onTextEdited: root.editor.automationTriggerPath = text
                activeFocusOnTab: true
                Accessible.name: i18n("Trigger file path")
            }
        }

        RowLayout {
            Layout.fillWidth: true
            visible: root.editor.triggerValue() === "timer"
            Controls.Label { text: i18n("Intervalo (ms)") }
            Controls.SpinBox {
                Layout.fillWidth: true
                from: 60000
                to: 86400000
                stepSize: 60000
                value: root.editor.automationTriggerIntervalMs
                onValueModified: root.editor.automationTriggerIntervalMs = value
                activeFocusOnTab: true
                Accessible.name: i18n("Timer interval in milliseconds")
            }
        }

        Controls.CheckBox {
            visible: automationEngine.triggerRequiresConsent(root.editor.triggerValue())
            text: i18n("Authorize this trigger")
            checked: root.editor.automationConsentChecked
            onToggled: root.editor.automationConsentChecked = checked
            activeFocusOnTab: true
            Accessible.name: text
        }

        Controls.Label {
            Layout.fillWidth: true
            visible: !automationEngine.triggerRequiresConsent(root.editor.triggerValue())
            text: i18n("This trigger does not require additional consent.")
            color: AppTheme.textSecondary
            wrapMode: Text.WordWrap
            Accessible.name: text
        }
    }
}
