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
        title: i18n("Automatizações guardadas")
        description: i18n("Carrega, autoriza ou executa automatizações guardadas neste contexto.")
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
                    text: i18n("Revisão de consentimento: %1 (autorizada na revisão %2).",
                               modelData.consentRevision, modelData.consentRevisionAtGrant)
                    color: AppTheme.textSecondary
                    wrapMode: Text.WordWrap
                    Accessible.name: text
                }

                RowLayout {
                    Layout.fillWidth: true
                    Controls.Button {
                        text: i18n("Editar")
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
                        text: i18n("Executar")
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
        text: i18n("Ainda não existem automatizações guardadas neste contexto.")
        color: AppTheme.textSecondary
        wrapMode: Text.WordWrap
        Accessible.name: text
    }
}
