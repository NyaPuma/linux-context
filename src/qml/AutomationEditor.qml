import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.Page {
    id: editor
    title: i18n("Automatizações")

    property var actionTypes: [i18n("Atraso"), i18n("Lançar aplicação"), i18n("Abrir URL"),
                               i18n("Área de trabalho")]
    property var typeIds: ["delay", "launch", "openUrl", "setDesktop"]
    property var triggerTypes: [i18n("Manual"), i18n("Início de sessão"),
                                i18n("Ficheiro criado"), i18n("Temporizador")]
    property var triggerIds: ["manual", "sessionStart", "fileAppeared", "timer"]
    property string lastRunId: ""
    property string savedId: ""
    property var previewLines: []
    property var savedList: []

    function encodedActions() {
        const result = []
        for (let index = 0; index < actionModel.count; ++index) {
            const item = actionModel.get(index)
            result.push(item.type + "|" + item.target + "|" + item.delayMs)
        }
        return result
    }

    function selectedWorkspaceId() {
        return workspaceCombo.currentValue !== undefined ? workspaceCombo.currentValue : ""
    }

    function triggerValue() {
        return editor.triggerIds[triggerCombo.currentIndex]
    }

    function needsConsent() {
        return editor.triggerNeedsConsent(editor.triggerValue())
    }

    function triggerNeedsConsent(trigger) {
        return trigger === "fileAppeared" || trigger === "timer"
    }

    function refreshSaved() {
        editor.savedList = automationEngine.savedAutomations(editor.selectedWorkspaceId())
    }

    function saveSequence() {
        const id = automationEngine.saveAutomation(editor.selectedWorkspaceId(), editor.savedId,
                                                   nameField.text, editor.triggerValue(),
                                                   editor.encodedActions())
        if (id.length > 0) {
            editor.savedId = id
            editor.refreshSaved()
        }
    }

    ListModel {
        id: actionModel
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: Kirigami.Units.smallSpacing

        Controls.ComboBox {
            id: workspaceCombo
            Layout.fillWidth: true
            model: workspaceModel
            textRole: "name"
            valueRole: "workspaceId"
            enabled: workspaceModel.count > 0
            onActivated: {
                editor.savedId = ""
                editor.refreshSaved()
            }
            Accessible.name: i18n("Contexto da automatização")
        }

        Controls.Label {
            Layout.fillWidth: true
            visible: workspaceModel.count === 0
            text: i18n("Cria primeiro um contexto para definir automatizações.")
            color: Kirigami.Theme.disabledTextColor
            wrapMode: Text.WordWrap
        }

        Controls.TextField {
            id: nameField
            Layout.fillWidth: true
            placeholderText: i18n("Nome da sequência")
            enabled: workspaceModel.count > 0
            Accessible.name: i18n("Nome da sequência")
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing

            Controls.Label {
                text: i18n("Gatilho")
            }

            Controls.ComboBox {
                id: triggerCombo
                Layout.fillWidth: true
                model: editor.triggerTypes
                Accessible.name: i18n("Gatilho da automatização")
            }

            Controls.CheckBox {
                id: consentCheck
                visible: editor.needsConsent()
                text: i18n("Autorizar este gatilho")
                checked: false
                Accessible.name: text
            }
        }

        Controls.Label {
            Layout.fillWidth: true
            visible: editor.needsConsent() && !consentCheck.checked
            text: i18n("Gatilhos de ficheiro e temporizador exigem consentimento explícito.")
            color: Kirigami.Theme.negativeTextColor
            wrapMode: Text.WordWrap
        }

        Controls.Label {
            Layout.fillWidth: true
            text: i18n("Sequência de acções")
            font.weight: Font.DemiBold
        }

        ListView {
            id: actionList
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(contentHeight, Kirigami.Units.gridUnit * 14)
            model: actionModel
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            delegate: Controls.Frame {
                id: actionRow
                required property int index
                required property string type
                required property string target
                required property int delayMs
                width: actionList.width

                RowLayout {
                    anchors.fill: parent
                    spacing: Kirigami.Units.smallSpacing

                    Controls.ComboBox {
                        id: typeCombo
                        model: editor.actionTypes
                        currentIndex: Math.max(0, editor.typeIds.indexOf(actionRow.type))
                        onActivated: actionModel.setProperty(actionRow.index, "type",
                                                            editor.typeIds[currentIndex])
                        Accessible.name: i18n("Tipo de acção")
                    }

                    Controls.TextField {
                        visible: actionRow.type !== "delay"
                        Layout.fillWidth: true
                        text: actionRow.target
                        placeholderText: actionRow.type === "launch" ? i18n("ID .desktop")
                                         : actionRow.type === "openUrl" ? i18n("URL")
                                                                        : i18n("Área de trabalho")
                        onTextEdited: actionModel.setProperty(actionRow.index, "target", text)
                        Accessible.name: i18n("Destino da acção")
                    }

                    Controls.SpinBox {
                        visible: actionRow.type === "delay"
                        Layout.fillWidth: true
                        from: 0
                        to: 300000
                        stepSize: 100
                        value: actionRow.delayMs
                        onValueModified: actionModel.setProperty(actionRow.index, "delayMs", value)
                        Accessible.name: i18n("Atraso em milissegundos")
                    }

                    Controls.ToolButton {
                        text: i18n("Remover")
                        icon.name: "list-remove"
                        display: Controls.AbstractButton.IconOnly
                        onClicked: actionModel.remove(actionRow.index)
                        Accessible.name: text
                    }
                }
            }
        }

        Controls.Label {
            Layout.fillWidth: true
            visible: actionModel.count === 0
            text: i18n("Ainda não existem acções. Adiciona um atraso ou uma acção para começar.")
            color: Kirigami.Theme.disabledTextColor
            wrapMode: Text.WordWrap
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing

            Controls.Button {
                text: i18n("Adicionar acção")
                icon.name: "list-add"
                enabled: workspaceModel.count > 0
                onClicked: actionModel.append({type: "delay", target: "", delayMs: 1000})
                Accessible.name: text
            }

            Controls.Button {
                text: i18n("Guardar sequência")
                icon.name: "document-save"
                enabled: workspaceModel.count > 0 && nameField.text.trim().length > 0
                         && actionModel.count > 0
                onClicked: editor.saveSequence()
                Accessible.name: text
            }

            Controls.Button {
                text: i18n("Pré-visualizar")
                icon.name: "view-list-details"
                enabled: workspaceModel.count > 0
                onClicked: editor.previewLines = automationEngine.previewDraft(
                    editor.encodedActions(), editor.triggerValue(), consentCheck.checked)
                Accessible.name: text
            }

            Controls.Button {
                text: i18n("Executar sequência")
                icon.name: "system-run"
                enabled: workspaceModel.count > 0 && !automationEngine.running
                onClicked: editor.lastRunId = automationEngine.runDraft(
                    editor.selectedWorkspaceId(), nameField.text, editor.triggerValue(),
                    editor.encodedActions(), consentCheck.checked)
                Accessible.name: text
            }

            Controls.Button {
                text: i18n("Cancelar")
                icon.name: "dialog-cancel"
                enabled: automationEngine.running && editor.lastRunId.length > 0
                onClicked: automationEngine.cancelRun(editor.lastRunId)
                Accessible.name: text
            }
        }

        Repeater {
            model: editor.previewLines

            delegate: Controls.Label {
                width: editor.width
                text: modelData
                color: Kirigami.Theme.disabledTextColor
                wrapMode: Text.WordWrap
                Accessible.name: text
            }
        }

        Controls.Label {
            Layout.fillWidth: true
            visible: automationEngine.saveError.length > 0
            text: automationEngine.saveError
            color: Kirigami.Theme.negativeTextColor
            wrapMode: Text.WordWrap
            Accessible.name: text
        }

        Controls.Label {
            Layout.fillWidth: true
            text: i18n("Automatizações guardadas")
            font.weight: Font.DemiBold
        }

        Repeater {
            model: editor.savedList

            delegate: RowLayout {
                id: savedRow
                required property var modelData
                property bool rowConsent: false
                width: editor.width

                Controls.Label {
                    Layout.fillWidth: true
                    text: modelData.name + " (" + modelData.trigger + ")"
                    wrapMode: Text.WordWrap
                    Accessible.name: text
                }

                Controls.CheckBox {
                    visible: editor.triggerNeedsConsent(modelData.trigger)
                    text: i18n("Autorizar este gatilho")
                    checked: savedRow.rowConsent
                    onToggled: savedRow.rowConsent = checked
                    Accessible.name: text
                }

                Controls.Button {
                    text: i18n("Executar")
                    icon.name: "system-run"
                    enabled: modelData.enabled && !automationEngine.running
                    onClicked: editor.lastRunId = automationEngine.runSaved(
                        editor.selectedWorkspaceId(), modelData.id,
                        editor.triggerNeedsConsent(modelData.trigger) ? savedRow.rowConsent : false)
                    Accessible.name: text
                }
            }
        }

        Controls.Label {
            Layout.fillWidth: true
            text: i18n("Histórico de execuções")
            font.weight: Font.DemiBold
        }

        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            model: automationEngine.runHistory
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            Accessible.name: i18n("Histórico de automatizações")

            delegate: Controls.Frame {
                required property var modelData
                width: ListView.view.width

                ColumnLayout {
                    anchors.fill: parent
                    spacing: Kirigami.Units.smallSpacing

                    Controls.Label {
                        Layout.fillWidth: true
                        text: modelData.status + " — " + modelData.startedAt
                        font.weight: Font.DemiBold
                        wrapMode: Text.WordWrap
                        Accessible.name: text
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        visible: modelData.log.length > 0
                        text: modelData.log.join("\n")
                        color: Kirigami.Theme.disabledTextColor
                        wrapMode: Text.WordWrap
                        Accessible.name: text
                    }
                }
            }
        }
    }

    Component.onCompleted: editor.refreshSaved()
}
