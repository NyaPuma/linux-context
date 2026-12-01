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
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: AppTheme.tightSpacing

                    Controls.ToolButton {
                        text: i18n("Mover acção para cima")
                        icon.name: "go-up"
                        display: Controls.AbstractButton.IconOnly
                        enabled: index > 0
                        onClicked: root.editor.actionModel.move(index, index - 1, 1)
                        activeFocusOnTab: true
                        Accessible.name: i18n("Mover acção %1 para cima", index + 1)
                        Accessible.description: i18n("Move esta acção uma posição para cima na sequência.")
                        Controls.ToolTip.visible: hovered
                        Controls.ToolTip.text: text
                    }

                    Controls.ToolButton {
                        text: i18n("Mover acção para baixo")
                        icon.name: "go-down"
                        display: Controls.AbstractButton.IconOnly
                        enabled: index < root.editor.actionModel.count - 1
                        onClicked: root.editor.actionModel.move(index, index + 1, 1)
                        activeFocusOnTab: true
                        Accessible.name: i18n("Mover acção %1 para baixo", index + 1)
                        Accessible.description: i18n("Move esta acção uma posição para baixo na sequência.")
                        Controls.ToolTip.visible: hovered
                        Controls.ToolTip.text: text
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

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: AppTheme.tightSpacing

                    Controls.Label {
                        text: i18n("Condições (IDs)")
                        Accessible.name: text
                    }

                    Controls.TextField {
                        Layout.fillWidth: true
                        text: conditions
                        placeholderText: i18n("IDs separados por vírgulas")
                        onTextEdited: root.editor.actionModel.setProperty(actionIndex, "conditions", text)
                        activeFocusOnTab: true
                        Accessible.name: i18n("Identificadores das condições da acção")
                    }
                }

                GridLayout {
                    Layout.fillWidth: true
                    columns: root.compactLayout ? 1 : 4
                    rowSpacing: AppTheme.tightSpacing
                    columnSpacing: AppTheme.tightSpacing

                    Controls.Label {
                        text: i18n("Permissões exigidas")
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

    GridLayout {
        Layout.fillWidth: true
        rowSpacing: AppTheme.tightSpacing
        columnSpacing: AppTheme.tightSpacing
        columns: root.compactLayout ? 2 : 5

        Controls.Button {
            Layout.fillWidth: root.compactLayout
            text: i18n("Adicionar acção")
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
            text: i18n("Guardar sequência")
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
            text: i18n("Pré-visualizar")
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
            text: root.editor.savedId.length > 0 ? i18n("Executar guardada")
                                                 : i18n("Executar sequência")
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
            text: i18n("Cancelar")
            icon.name: "dialog-cancel"
            enabled: automationEngine.running && root.editor.lastRunId.length > 0
            onClicked: automationEngine.cancelRun(root.editor.lastRunId)
            activeFocusOnTab: true
            Accessible.name: text
        }
    }
}
