import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

ColumnLayout {
    id: root
    required property var editor

    spacing: AppTheme.spacing

    SectionHeader {
        Layout.fillWidth: true
        title: i18n("Sequência de acções")
        description: i18n("Define a ordem e os parâmetros das acções a executar.")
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
            title: i18n("Acção %1", actionIndex + 1)

            ColumnLayout {
                anchors.fill: parent
                spacing: AppTheme.tightSpacing

                RowLayout {
                    Layout.fillWidth: true
                    Controls.ComboBox {
                        Layout.preferredWidth: Kirigami.Units.gridUnit * 11
                        model: root.editor.actionTypes
                        currentIndex: Math.max(0, root.editor.indexOf(root.editor.typeIds, type))
                        onActivated: root.editor.actionModel.setProperty(actionIndex, "type", root.editor.typeIds[currentIndex])
                        activeFocusOnTab: true
                        Accessible.name: i18n("Tipo de acção")
                    }
                    Controls.TextField {
                        visible: type !== "delay"
                        Layout.fillWidth: true
                        text: target
                        placeholderText: type === "launch" ? i18n("ID .desktop")
                                         : type === "openUrl" ? i18n("URL")
                                                              : i18n("Área de trabalho")
                        onTextEdited: root.editor.actionModel.setProperty(index, "target", text)
                        activeFocusOnTab: true
                        Accessible.name: i18n("Destino da acção")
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
                    Controls.ToolButton {
                        text: i18n("Remover acção")
                        icon.name: "list-remove"
                        display: Controls.AbstractButton.IconOnly
                        onClicked: root.editor.actionModel.remove(index)
                        activeFocusOnTab: true
                        Accessible.name: text
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    Controls.Label { text: i18n("Condições (IDs)") }
                    Controls.TextField {
                        Layout.fillWidth: true
                        text: conditions
                        placeholderText: i18n("IDs separados por vírgulas")
                        onTextEdited: root.editor.actionModel.setProperty(actionIndex, "conditions", text)
                        activeFocusOnTab: true
                        Accessible.name: i18n("Identificadores das condições da acção")
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    Controls.Label { text: i18n("Permissões exigidas") }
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
                            Accessible.name: i18n("Exigir permissão %1", modelData)
                        }
                    }
                }

                Controls.CheckBox {
                    text: i18n("Pedir confirmação antes de executar")
                    checked: confirmBeforeRun
                    onToggled: root.editor.actionModel.setProperty(index, "confirmBeforeRun", checked)
                    activeFocusOnTab: true
                    Accessible.name: text
                }

                Controls.Label {
                    Layout.fillWidth: true
                    visible: type === "setDesktop"
                    text: i18n("Aviso: alterar a área de trabalho exige confirmação e modifica o ambiente.")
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
        text: i18n("Ainda não existem acções. Adiciona um atraso ou uma acção para começar.")
        color: AppTheme.textSecondary
        wrapMode: Text.WordWrap
        Accessible.name: text
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: AppTheme.tightSpacing

        Controls.Button {
            text: i18n("Adicionar acção")
            icon.name: "list-add"
            enabled: workspaceModel.count > 0
            onClicked: root.editor.actionModel.append({type: "delay", target: "", delayMs: 1000,
                                                       conditions: "", requiredPermissions: "",
                                                       confirmBeforeRun: false})
            activeFocusOnTab: true
            Accessible.name: text
        }

        Controls.Button {
            text: i18n("Guardar sequência")
            icon.name: "document-save"
            enabled: workspaceModel.count > 0 && root.editor.automationName.trim().length > 0
                     && root.editor.actionModel.count > 0
            onClicked: root.editor.saveSequence()
            activeFocusOnTab: true
            Accessible.name: text
        }

        Controls.Button {
            text: i18n("Pré-visualizar")
            icon.name: "view-list-details"
            enabled: workspaceModel.count > 0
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
            text: root.editor.savedId.length > 0 ? i18n("Executar guardada")
                                                 : i18n("Executar sequência")
            icon.name: "system-run"
            enabled: workspaceModel.count > 0 && !automationEngine.running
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
            text: i18n("Cancelar")
            icon.name: "dialog-cancel"
            enabled: automationEngine.running && root.editor.lastRunId.length > 0
            onClicked: automationEngine.cancelRun(root.editor.lastRunId)
            activeFocusOnTab: true
            Accessible.name: text
        }
    }
}
