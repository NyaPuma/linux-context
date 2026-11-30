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
        title: i18n("Gatilhos registados")
        description: i18n("Gatilhos automáticos actualmente registados.")
    }

    Repeater {
        model: automationTriggers.registeredTriggers
        delegate: Controls.Label {
            required property var modelData
            Layout.fillWidth: true
            text: modelData.name + " (" + modelData.workspaceId + ") — " + modelData.status
            color: AppTheme.textSecondary
            wrapMode: Text.WordWrap
            Accessible.name: text
        }
    }

    Controls.Label {
        Layout.fillWidth: true
        visible: automationTriggers.registeredTriggers.length === 0
        text: i18n("Nenhum gatilho automático registado.")
        color: AppTheme.textSecondary
        wrapMode: Text.WordWrap
        Accessible.name: text
    }

    SectionHeader {
        Layout.fillWidth: true
        title: i18n("Histórico de execuções")
        description: i18n("Execuções recentes e respetivos registos.")
    }

    Repeater {
        model: automationEngine.runHistory
        delegate: Controls.Frame {
            required property var modelData
            Layout.fillWidth: true

            ColumnLayout {
                anchors.fill: parent
                spacing: AppTheme.tightSpacing

                RowLayout {
                    Layout.fillWidth: true
                    Controls.Label {
                        Layout.fillWidth: true
                        text: modelData.status + " — " + modelData.startedAt
                        font.weight: Font.DemiBold
                        wrapMode: Text.WordWrap
                        Accessible.name: text
                    }
                    Controls.Button {
                        text: i18n("Repetir")
                        icon.name: "edit-undo"
                        enabled: modelData.repeatable && !automationEngine.running
                        onClicked: root.editor.repeatRun(modelData.id)
                        activeFocusOnTab: true
                        Accessible.name: i18n("Repetir execução de %1", modelData.startedAt)
                    }
                }

                Controls.Label {
                    Layout.fillWidth: true
                    visible: modelData.log.length > 0
                    text: modelData.log.join("\n")
                    color: AppTheme.textSecondary
                    wrapMode: Text.WordWrap
                    Accessible.name: text
                }
            }
        }
    }

    Controls.Label {
        Layout.fillWidth: true
        visible: automationEngine.runHistory.length === 0
        text: i18n("Sem execuções registadas.")
        color: AppTheme.textSecondary
        wrapMode: Text.WordWrap
        Accessible.name: text
    }
}
