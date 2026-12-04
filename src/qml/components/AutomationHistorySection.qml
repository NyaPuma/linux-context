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
        title: i18n("Triggers registados")
        description: i18n("Automatic triggers currently registered.")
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
        text: i18n("No automatic trigger registered.")
        color: AppTheme.textSecondary
        wrapMode: Text.WordWrap
        Accessible.name: text
    }

    SectionHeader {
        Layout.fillWidth: true
        title: i18n("Execution history")
        description: i18n("Recent runs and their logs.")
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
                        Accessible.name: i18n("Repeat run from %1", modelData.startedAt)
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
        text: i18n("No runs recorded.")
        color: AppTheme.textSecondary
        wrapMode: Text.WordWrap
        Accessible.name: text
    }
}
