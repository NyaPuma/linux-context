import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

ColumnLayout {
    id: root
    required property var editor

    readonly property bool compactLayout: width < Kirigami.Units.gridUnit * 36

    spacing: AppTheme.spacing

    SectionHeader {
        Layout.fillWidth: true
        title: i18n("Action sequence")
        description: i18n("Define the order and parameters of the actions to run.")
    }

    Repeater {
        model: root.editor.actionModel
        delegate: Controls.GroupBox {
            required property int index
            required property string type
            required property string target
            required property int delayMs
            required property string conditions
            required property string requiredPermissions
            required property bool confirmBeforeRun
            property int actionIndex: index
            Layout.fillWidth: true
            title: i18n("Action %1", actionIndex + 1)

            ColumnLayout {
                anchors.fill: parent
                spacing: AppTheme.tightSpacing

                GridLayout {
                    Layout.fillWidth: true
                    columns: root.compactLayout ? 1 : 2
                    rowSpacing: AppTheme.tightSpacing
                    columnSpacing: AppTheme.tightSpacing

                    Controls.ComboBox {
                        Layout.fillWidth: true
                        model: root.editor.actionTypes
                        currentIndex: Math.max(0, root.editor.indexOf(root.editor.typeIds, type))
                        onActivated: root.editor.actionModel.setProperty(actionIndex, "type", root.editor.typeIds[currentIndex])
                        activeFocusOnTab: true
                        Accessible.name: i18n("Action type")
                    }
                    Controls.TextField {
                        visible: type !== "delay"
                        Layout.fillWidth: true
                        text: target
                        placeholderText: type === "launch" ? i18n("ID .desktop")
                                         : type === "openUrl" ? i18n("URL")
                                                              : i18n("Desktop")
                        onTextEdited: root.editor.actionModel.setProperty(index, "target", text)
                        activeFocusOnTab: true
                        Accessible.name: i18n("Action destination")
                    }
                    Controls.SpinBox {
                        visible: type === "delay"
                        Layout.fillWidth: true
                        from: 0
                        to: 300000
                        stepSize: 100
                        value: delayMs
                        onValueModified: root.editor.actionModel.setProperty(index, "delayMs", value)
                        activeFocusOnTab: true
                        Accessible.name: i18n("Atraso em milissegundos")
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: AppTheme.tightSpacing

                    Controls.ToolButton {
                        text: i18n("Move action up")
                        icon.name: "go-up"
                        display: Controls.AbstractButton.IconOnly
                        enabled: index > 0
                        onClicked: root.editor.actionModel.move(index, index - 1, 1)
                        activeFocusOnTab: true
                        Accessible.name: i18n("Move action %1 up", index + 1)
                        Accessible.description: i18n("Moves this action one position up in the sequence.")
                        Controls.ToolTip.visible: hovered
                        Controls.ToolTip.text: text
                    }

                    Controls.ToolButton {
                        text: i18n("Move action down")
                        icon.name: "go-down"
                        display: Controls.AbstractButton.IconOnly
                        enabled: index < root.editor.actionModel.count - 1
                        onClicked: root.editor.actionModel.move(index, index + 1, 1)
                        activeFocusOnTab: true
                        Accessible.name: i18n("Move action %1 down", index + 1)
                        Accessible.description: i18n("Moves this action one position down in the sequence.")
                        Controls.ToolTip.visible: hovered
                        Controls.ToolTip.text: text
                    }

                    Controls.ToolButton {
                        text: i18n("Remove action")
                        icon.name: "list-remove"
                        display: Controls.AbstractButton.IconOnly
                        onClicked: root.editor.actionModel.remove(index)
                        activeFocusOnTab: true
                        Accessible.name: text
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: AppTheme.tightSpacing

                    Controls.Label {
                        text: i18n("Conditions (IDs)")
                        Accessible.name: text
                    }

                    Controls.TextField {
                        Layout.fillWidth: true
                        text: conditions
                        placeholderText: i18n("Comma-separated IDs")
                        onTextEdited: root.editor.actionModel.setProperty(actionIndex, "conditions", text)
                        activeFocusOnTab: true
                        Accessible.name: i18n("Action condition identifiers")
                    }
                }

                GridLayout {
                    Layout.fillWidth: true
                    columns: root.compactLayout ? 1 : 4
                    rowSpacing: AppTheme.tightSpacing
                    columnSpacing: AppTheme.tightSpacing

                    Controls.Label {
                        text: i18n("Permissions exigidas")
                        Accessible.name: text
                    }

                    Repeater {
                        model: root.editor.permissionNames
                        delegate: Controls.CheckBox {
                            required property string modelData
                            text: modelData
                            checked: root.editor.hasId(requiredPermissions, modelData)
                            onToggled: root.editor.actionModel.setProperty(
                                actionIndex, "requiredPermissions",
                                root.editor.toggleId(requiredPermissions, modelData, checked))
                            activeFocusOnTab: true
                            Accessible.name: i18n("Require permission %1", modelData)
                        }
                    }
                }

                Controls.CheckBox {
                    text: i18n("Ask for confirmation before running")
                    checked: confirmBeforeRun
                    onToggled: root.editor.actionModel.setProperty(index, "confirmBeforeRun", checked)
                    activeFocusOnTab: true
                    Accessible.name: text
                }

                Controls.Label {
                    Layout.fillWidth: true
                    visible: type === "setDesktop"
                    text: i18n("Warning: changing the desktop requires confirmation and modifies the environment.")
                    color: AppTheme.negative
                    wrapMode: Text.WordWrap
                    Accessible.name: text
                }
            }
        }
    }

    Controls.Label {
        Layout.fillWidth: true
        visible: root.editor.actionModel.count === 0
        text: i18n("No actions yet. Add a delay or an action to get started.")
        color: AppTheme.textSecondary
        wrapMode: Text.WordWrap
        Accessible.name: text
    }

    GridLayout {
        Layout.fillWidth: true
        rowSpacing: AppTheme.tightSpacing
        columnSpacing: AppTheme.tightSpacing
        columns: root.compactLayout ? 2 : 5

        Controls.Button {
            Layout.fillWidth: root.compactLayout
            text: i18n("Add action")
            icon.name: "list-add"
            enabled: root.editor.hasUsableContext
            onClicked: root.editor.actionModel.append({type: "delay", target: "", delayMs: 1000,
                                                       conditions: "", requiredPermissions: "",
                                                       confirmBeforeRun: false})
            activeFocusOnTab: true
            Accessible.name: text
        }

        Controls.Button {
            Layout.fillWidth: root.compactLayout
            text: i18n("Save sequence")
            icon.name: "document-save"
            enabled: root.editor.hasUsableContext
                     && root.editor.automationName.trim().length > 0
                     && root.editor.actionModel.count > 0
            onClicked: root.editor.saveSequence()
            activeFocusOnTab: true
            Accessible.name: text
        }

        Controls.Button {
            Layout.fillWidth: root.compactLayout
            text: i18n("Preview")
            icon.name: "view-list-details"
            enabled: root.editor.hasUsableContext
            onClicked: {
                root.editor.previewLines = automationEngine.previewDraft(root.editor.encodedActions(),
                                                                         root.editor.triggerValue(),
                                                                         root.editor.automationConsentChecked)
                root.editor.statusMessage = ""
            }
            activeFocusOnTab: true
            Accessible.name: text
        }

        Controls.Button {
            Layout.fillWidth: root.compactLayout
            text: root.editor.savedId.length > 0 ? i18n("Run guardada")
                                                 : i18n("Run sequence")
            icon.name: "system-run"
            enabled: root.editor.hasUsableContext && !automationEngine.running
            onClicked: {
                if (!root.editor.validateDraft()) {
                    root.editor.statusMessage = ""
                    return
                }
                if (root.editor.savedId.length > 0) {
                    root.editor.lastRunId = automationEngine.runSaved(
                        root.editor.selectedWorkspaceId(), root.editor.savedId,
                        root.editor.automationConsentChecked)
                    return
                }
                root.editor.lastRunId = automationEngine.runDraft(root.editor.selectedWorkspaceId(),
                                                                 root.editor.automationName,
                                                                 root.editor.triggerValue(),
                                                                 root.editor.encodedActions(),
                                                                 root.editor.automationConsentChecked,
                                                                 root.editor.draftId)
            }
            activeFocusOnTab: true
            Accessible.name: text
        }

        Controls.Button {
            Layout.fillWidth: root.compactLayout
            text: i18n("Cancel")
            icon.name: "dialog-cancel"
            enabled: automationEngine.running && root.editor.lastRunId.length > 0
            onClicked: automationEngine.cancelRun(root.editor.lastRunId)
            activeFocusOnTab: true
            Accessible.name: text
        }
    }
}
