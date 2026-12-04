import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.linuxcontext.app

ColumnLayout {
    id: root
    required property var editor

    spacing: AppTheme.spacing

    SectionHeader {
        Layout.fillWidth: true
        title: i18n("Automations guardadas")
        description: i18n("Load, authorize, or run automations saved in this context.")
    }

    Repeater {
        model: root.editor.savedList

        delegate: Controls.GroupBox {
            required property var modelData
            property bool rowConsent: false
            Layout.fillWidth: true
            title: modelData.name + " (" + modelData.trigger + ")"

            ColumnLayout {
                anchors.fill: parent
                spacing: AppTheme.tightSpacing

                Controls.Label {
                    Layout.fillWidth: true
                    text: i18n("Consent review: %1 (authorized in revision %2).",
                               modelData.consentRevision, modelData.consentRevisionAtGrant)
                    color: AppTheme.textSecondary
                    wrapMode: Text.WordWrap
                    Accessible.name: text
                }

                RowLayout {
                    Layout.fillWidth: true
                    Controls.Button {
                        text: i18n("Edit")
                        icon.name: "document-edit"
                        onClicked: root.editor.loadSaved(modelData)
                        activeFocusOnTab: true
                        Accessible.name: text
                    }
                    Controls.CheckBox {
                        visible: automationEngine.triggerRequiresConsent(modelData.trigger)
                        text: i18n("Autorizar para executar")
                        checked: rowConsent
                        onToggled: rowConsent = checked
                        activeFocusOnTab: true
                        Accessible.name: text
                    }
                    Controls.Button {
                        text: i18n("Run")
                        icon.name: "system-run"
                        enabled: modelData.enabled && !automationEngine.running
                        onClicked: root.editor.lastRunId = automationEngine.runSaved(
                            root.editor.selectedWorkspaceId(), modelData.id,
                            automationEngine.triggerRequiresConsent(modelData.trigger)
                                ? rowConsent : false)
                        activeFocusOnTab: true
                        Accessible.name: text
                    }
                }
            }
        }
    }

    Controls.Label {
        Layout.fillWidth: true
        visible: root.editor.savedList.length === 0
        text: i18n("No automations saved in this context yet.")
        color: AppTheme.textSecondary
        wrapMode: Text.WordWrap
        Accessible.name: text
    }
}
