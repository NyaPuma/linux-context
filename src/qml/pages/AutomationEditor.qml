import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

Kirigami.Page {
    id: editor
    title: i18n("Automatizações")

    Kirigami.Theme.inherit: false
    Kirigami.Theme.textColor: settingsModel.textColor
    Kirigami.Theme.disabledTextColor: settingsModel.disabledTextColor
    Kirigami.Theme.backgroundColor: settingsModel.backgroundColor
    Kirigami.Theme.highlightColor: settingsModel.highlightColor
    Kirigami.Theme.highlightedTextColor: settingsModel.highlightedTextColor
    Kirigami.Theme.negativeTextColor: settingsModel.negativeTextColor
    Kirigami.Theme.positiveTextColor: settingsModel.positiveTextColor

    property var actionTypes: [i18n("Atraso"), i18n("Lançar aplicação"), i18n("Abrir URL"),
                               i18n("Área de trabalho")]
    property var typeIds: ["delay", "launch", "openUrl", "setDesktop"]
    property var triggerTypes: [i18n("Manual"), i18n("Início de sessão"),
                                i18n("Ficheiro criado"), i18n("Temporizador")]
    property var triggerIds: ["manual", "sessionStart", "fileAppeared", "timer"]
    property var variableKinds: ["Text", "Number", "Path"]
    property var conditionOps: ["Equals", "NotEquals", "IsSet", "IsUnset"]
    property var permissionNames: ["launch", "openUrl", "setDesktop"]
    // Quando definido pela página wrapper, pré-selecciona este contexto; vazio mantém o ComboBox.
    property string workspaceId: ""

    property string draftId: ""
    property string savedId: ""
    property string lastRunId: ""
    property string statusMessage: ""
    property var grantedPermissions: []
    property var previewLines: []
    property var savedList: []

    readonly property bool contextMode: editor.workspaceId.length > 0
    property int _modelRev: 0

    Connections {
        target: workspaceModel
        function onDataChanged() { editor._modelRev += 1 }
        function onRowsRemoved() { editor._modelRev += 1 }
        function onRowsInserted() { editor._modelRev += 1 }
        function onModelReset() { editor._modelRev += 1 }
    }

    function workspaceName() {
        const _rev = editor._modelRev
        const id = editor.workspaceId
        if (id.length === 0)
            return ""
        for (let i = 0; i < workspaceModel.rowCount(); ++i) {
            const idx = workspaceModel.index(i, 0)
            if (String(workspaceModel.data(idx, Qt.UserRole + 1)) === id)
                return String(workspaceModel.data(idx, Qt.UserRole + 2) || "")
        }
        return ""
    }

    function workspaceIcon() {
        const _rev = editor._modelRev
        const id = editor.workspaceId
        if (id.length === 0)
            return ""
        for (let i = 0; i < workspaceModel.rowCount(); ++i) {
            const idx = workspaceModel.index(i, 0)
            if (String(workspaceModel.data(idx, Qt.UserRole + 1)) === id)
                return String(workspaceModel.data(idx, Qt.UserRole + 5) || "")
        }
        return ""
    }

    function selectedWorkspaceId() {
        if (editor.contextMode)
            return editor.workspaceId
        return workspaceCombo.currentValue !== undefined ? String(workspaceCombo.currentValue) : ""
    }

    function selectWorkspace() {
        if (!editor.contextMode)
            return
        const index = workspaceCombo.indexOfValue(editor.workspaceId)
        if (index >= 0)
            workspaceCombo.setCurrentIndex(index)
    }

    function triggerValue() {
        return editor.triggerIds[triggerCombo.currentIndex]
    }

    function indexOfTrigger(id) {
        const value = String(id === undefined ? "" : id).toLowerCase()
        for (let index = 0; index < editor.triggerIds.length; ++index) {
            if (editor.triggerIds[index].toLowerCase() === value) {
                return index
            }
        }
        return 0
    }

    function indexOf(list, value) {
        for (let index = 0; index < list.length; ++index) {
            if (list[index] === value) {
                return index
            }
        }
        return 0
    }

    function newSequence() {
        editor.savedId = ""
        editor.draftId = automationEngine.createId()
        editor.lastRunId = ""
        editor.statusMessage = ""
        editor.grantedPermissions = []
        nameField.text = ""
        pathField.text = ""
        intervalSpin.value = 60000
        consentCheck.checked = false
        triggerCombo.currentIndex = 0
        editor.previewLines = []
        actionModel.clear()
        variableModel.clear()
        conditionModel.clear()
        automationEngine.clearError()
    }

    // ListModel guarda listas aninhadas como QQmlListModel: identificadores e permissões
    // viajam como texto separado por vírgulas para manter a codificação em 6 campos.
    function splitIds(value) {
        return typeof value === "string" && value.length > 0 ? value.split(",") : []
    }

    function hasId(value, id) {
        return splitIds(value).indexOf(id) >= 0
    }

    function toggleId(value, id, enabled) {
        const values = splitIds(value)
        const at = values.indexOf(id)
        if (enabled && at < 0) {
            values.push(id)
        } else if (!enabled && at >= 0) {
            values.splice(at, 1)
        }
        return values.join(",")
    }

    function encodedActions() {
        const result = []
        for (let index = 0; index < actionModel.count; ++index) {
            const item = actionModel.get(index)
            result.push([item.type, item.target, String(item.delayMs), item.conditions,
                         item.requiredPermissions, item.confirmBeforeRun ? "1" : "0"].join("|"))
        }
        return result
    }

    function buildDraft() {
        const variables = []
        for (let index = 0; index < variableModel.count; ++index) {
            const item = variableModel.get(index)
            variables.push({name: item.name, kind: item.kind, value: item.value})
        }
        const conditions = []
        for (let index = 0; index < conditionModel.count; ++index) {
            const item = conditionModel.get(index)
            conditions.push({id: item.conditionId, variableName: item.variableName,
                             op: item.op, value: item.value})
        }
        return {
            name: nameField.text,
            trigger: editor.triggerValue(),
            triggerPath: pathField.text,
            triggerIntervalMs: intervalSpin.value,
            consentGiven: consentCheck.checked,
            variables: variables,
            conditions: conditions,
            grantedPermissions: editor.grantedPermissions
        }
    }

    function validateDraft() {
        return automationEngine.validateAutomationDraft(editor.buildDraft(), editor.encodedActions())
    }

    function refreshSaved() {
        editor.savedList = automationEngine.savedAutomations(editor.selectedWorkspaceId())
    }

    function saveSequence() {
        if (!editor.validateDraft()) {
            editor.statusMessage = ""
            return
        }
        const id = automationEngine.saveAutomationDraft(editor.selectedWorkspaceId(), editor.savedId,
                                                        editor.buildDraft(), editor.encodedActions())
        if (id.length > 0) {
            editor.savedId = id
            // O motor revoga consentimento em qualquer alteração de configuração: mostra o
            // estado gravado e exige um segundo guardar para voltar a consentir.
            const consentOk = automationEngine.consentValid(editor.selectedWorkspaceId(), id)
            consentCheck.checked = consentOk
            editor.statusMessage = consentOk || !automationEngine.triggerRequiresConsent(editor.triggerValue())
                                   ? i18n("Automatização guardada.")
                                   : i18n("Configuração alterada: consentimento revogado. Autoriza e guarda novamente.")
            editor.refreshSaved()
            // Alterar gatilho/caminho/intervalo exige voltar a registar os observadores,
            // sem voltar a disparar SessionStart das automatizações já consentidas.
            automationTriggers.registerTriggers(false)
        } else {
            editor.statusMessage = ""
        }
    }

    function loadSaved(row) {
        editor.savedId = row.id
        editor.draftId = automationEngine.createId()
        editor.statusMessage = i18n("Revisão de consentimento: %1 (autorizada na revisão %2).",
                                    row.consentRevision, row.consentRevisionAtGrant)
        nameField.text = row.name
        triggerCombo.currentIndex = editor.indexOfTrigger(row.trigger)
        pathField.text = row.triggerPath
        intervalSpin.value = row.triggerIntervalMs > 0 ? row.triggerIntervalMs : 60000
        consentCheck.checked = automationEngine.consentValid(editor.selectedWorkspaceId(), row.id)
        editor.grantedPermissions = row.grantedPermissions
        actionModel.clear()
        for (const action of row.actions) {
            actionModel.append({type: action.type, target: action.target, delayMs: action.delayMs,
                                conditions: action.conditions.join(","),
                                requiredPermissions: action.requiredPermissions.join(","),
                                confirmBeforeRun: action.confirmBeforeRun})
        }
        variableModel.clear()
        for (const variable of row.variables) {
            variableModel.append({name: variable.name, kind: variable.kind, value: variable.value})
        }
        conditionModel.clear()
        for (const condition of row.conditions) {
            conditionModel.append({conditionId: condition.id, variableName: condition.variableName,
                                   op: condition.op, value: condition.value})
        }
    }

    function setPermission(name, enabled) {
        const values = editor.grantedPermissions.slice()
        const at = values.indexOf(name)
        if (enabled && at < 0) {
            values.push(name)
        } else if (!enabled && at >= 0) {
            values.splice(at, 1)
        }
        editor.grantedPermissions = values
    }

    function repeatRun(runId) {
        editor.lastRunId = automationEngine.repeat(runId)
        editor.statusMessage = editor.lastRunId.length > 0 ? i18n("Repetição iniciada.")
                                                           : ""
    }

    ListModel {
        id: actionModel
    }

    ListModel {
        id: variableModel
    }

    ListModel {
        id: conditionModel
    }

    Controls.ScrollView {
        id: scroll
        Layout.fillWidth: true
        Layout.fillHeight: true

        ColumnLayout {
            width: scroll.availableWidth
            spacing: AppTheme.tightSpacing

            RowLayout {
                Layout.fillWidth: true
                spacing: AppTheme.tightSpacing
                visible: editor.contextMode

                Kirigami.Icon {
                    Layout.preferredWidth: Kirigami.Units.iconSizes.smallMedium
                    Layout.preferredHeight: Kirigami.Units.iconSizes.smallMedium
                    source: editor.workspaceIcon().length > 0 ? editor.workspaceIcon() : "folder"
                    Accessible.name: i18n("Ícone do contexto")
                }

                Controls.Label {
                    Layout.fillWidth: true
                    text: editor.workspaceName().length > 0 ? editor.workspaceName() : i18n("Contexto seleccionado")
                    font.weight: Font.DemiBold
                    wrapMode: Text.WordWrap
                    Accessible.name: text
                }
            }

            Controls.ComboBox {
                id: workspaceCombo
                Layout.fillWidth: true
                visible: !editor.contextMode
                model: workspaceModel
                textRole: "name"
                valueRole: "workspaceId"
                enabled: workspaceModel.count > 0
                onActivated: {
                    editor.newSequence()
                    editor.refreshSaved()
                }
                Accessible.name: i18n("Contexto da automatização")
                activeFocusOnTab: true
            }

            Controls.Label {
                Layout.fillWidth: true
                visible: workspaceModel.count === 0
                text: i18n("Cria primeiro um contexto para definir automatizações.")
                color: AppTheme.textSecondary
                wrapMode: Text.WordWrap
                Accessible.name: text
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: AppTheme.tightSpacing

                Controls.TextField {
                    id: nameField
                    Layout.fillWidth: true
                    placeholderText: i18n("Nome da sequência")
                    enabled: workspaceModel.count > 0
                    focus: true
                    activeFocusOnTab: true
                    Accessible.name: i18n("Nome da sequência")
                    Keys.onReturnPressed: editor.saveSequence()
                }

                Controls.Button {
                    text: i18n("Nova sequência")
                    icon.name: "document-new"
                    onClicked: editor.newSequence()
                    Accessible.name: text
                    activeFocusOnTab: true
                }
            }

            Controls.GroupBox {
                Layout.fillWidth: true
                title: i18n("Gatilho e consentimento")
                ColumnLayout {
                    anchors.fill: parent
                    spacing: AppTheme.tightSpacing

                    RowLayout {
                        Layout.fillWidth: true
                        Controls.Label {
                            text: i18n("Tipo de gatilho")
                        }
                        Controls.ComboBox {
                            id: triggerCombo
                            Layout.fillWidth: true
                            model: editor.triggerTypes
                            Accessible.name: i18n("Gatilho da automatização")
                            activeFocusOnTab: true
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        visible: automationEngine.triggerRequiresConsent(editor.triggerValue())
                        Controls.Label {
                            text: i18n("Caminho do ficheiro")
                            visible: editor.triggerValue() === "fileAppeared"
                        }
                        Controls.TextField {
                            id: pathField
                            Layout.fillWidth: true
                            visible: editor.triggerValue() === "fileAppeared"
                            placeholderText: i18n("/caminho/para/ficheiro")
                            activeFocusOnTab: true
                            Accessible.name: i18n("Caminho do ficheiro do gatilho")
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        visible: editor.triggerValue() === "timer"
                        Controls.Label {
                            text: i18n("Intervalo (ms)")
                        }
                        Controls.SpinBox {
                            id: intervalSpin
                            Layout.fillWidth: true
                            from: 60000
                            to: 86400000
                            stepSize: 60000
                            value: 60000
                            activeFocusOnTab: true
                            Accessible.name: i18n("Intervalo do temporizador em milissegundos")
                        }
                    }

                    Controls.CheckBox {
                        id: consentCheck
                        visible: automationEngine.triggerRequiresConsent(editor.triggerValue())
                        text: i18n("Autorizar este gatilho")
                        activeFocusOnTab: true
                        Accessible.name: text
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        visible: !automationEngine.triggerRequiresConsent(editor.triggerValue())
                        text: i18n("Este gatilho não precisa de consentimento adicional.")
                        color: AppTheme.textSecondary
                        wrapMode: Text.WordWrap
                        Accessible.name: text
                    }
                }
            }

            Controls.GroupBox {
                Layout.fillWidth: true
                title: i18n("Variáveis")
                ColumnLayout {
                    anchors.fill: parent
                    spacing: AppTheme.tightSpacing

                    Repeater {
                        model: variableModel
                        delegate: RowLayout {
                            required property int index
                            required property string name
                            required property string kind
                            required property string value
                            Layout.fillWidth: true

                            Controls.TextField {
                                Layout.fillWidth: true
                                text: model.name
                                placeholderText: i18n("Nome")
                                onTextEdited: variableModel.setProperty(index, "name", text)
                                activeFocusOnTab: true
                                Accessible.name: i18n("Nome da variável")
                            }
                            Controls.ComboBox {
                                Layout.preferredWidth: Kirigami.Units.gridUnit * 9
                                model: editor.variableKinds
                                currentIndex: editor.indexOf(editor.variableKinds, model.kind)
                                onActivated: variableModel.setProperty(index, "kind", currentValue)
                                activeFocusOnTab: true
                                Accessible.name: i18n("Tipo da variável")
                            }
                            Controls.TextField {
                                Layout.fillWidth: true
                                text: model.value
                                placeholderText: i18n("Valor")
                                onTextEdited: variableModel.setProperty(index, "value", text)
                                activeFocusOnTab: true
                                Accessible.name: i18n("Valor da variável")
                            }
                            Controls.ToolButton {
                                text: i18n("Remover variável")
                                icon.name: "list-remove"
                                display: Controls.AbstractButton.IconOnly
                                onClicked: variableModel.remove(index)
                                activeFocusOnTab: true
                                Accessible.name: text
                            }
                        }
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        visible: variableModel.count === 0
                        text: i18n("Sem variáveis. Usa ${nome} nos destinos das acções.")
                        color: AppTheme.textSecondary
                        wrapMode: Text.WordWrap
                        Accessible.name: text
                    }

                    Controls.Button {
                        text: i18n("Adicionar variável")
                        icon.name: "list-add"
                        onClicked: variableModel.append({name: "", kind: "Text", value: ""})
                        enabled: workspaceModel.count > 0
                        activeFocusOnTab: true
                        Accessible.name: text
                    }
                }
            }

            Controls.GroupBox {
                Layout.fillWidth: true
                title: i18n("Condições")
                ColumnLayout {
                    anchors.fill: parent
                    spacing: AppTheme.tightSpacing

                    Repeater {
                        model: conditionModel
                        delegate: RowLayout {
                            required property int index
                            required property string conditionId
                            required property string variableName
                            required property string op
                            required property string value
                            Layout.fillWidth: true

                            Controls.Label {
                                Layout.preferredWidth: Kirigami.Units.gridUnit * 10
                                text: conditionId
                                wrapMode: Text.WrapAnywhere
                                color: AppTheme.textSecondary
                                Accessible.name: i18n("Identificador da condição %1", conditionId)
                            }
                            Controls.TextField {
                                Layout.fillWidth: true
                                text: model.variableName
                                placeholderText: i18n("Variável")
                                onTextEdited: conditionModel.setProperty(index, "variableName", text)
                                activeFocusOnTab: true
                                Accessible.name: i18n("Variável da condição")
                            }
                            Controls.ComboBox {
                                Layout.preferredWidth: Kirigami.Units.gridUnit * 10
                                model: editor.conditionOps
                                currentIndex: editor.indexOf(editor.conditionOps, model.op)
                                onActivated: conditionModel.setProperty(index, "op", currentValue)
                                activeFocusOnTab: true
                                Accessible.name: i18n("Operação da condição")
                            }
                            Controls.TextField {
                                Layout.fillWidth: true
                                text: model.value
                                placeholderText: i18n("Valor")
                                onTextEdited: conditionModel.setProperty(index, "value", text)
                                activeFocusOnTab: true
                                Accessible.name: i18n("Valor da condição")
                            }
                            Controls.ToolButton {
                                text: i18n("Remover condição")
                                icon.name: "list-remove"
                                display: Controls.AbstractButton.IconOnly
                                onClicked: conditionModel.remove(index)
                                activeFocusOnTab: true
                                Accessible.name: text
                            }
                        }
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        visible: conditionModel.count === 0
                        text: i18n("Sem condições: todas as acções são executadas.")
                        color: AppTheme.textSecondary
                        wrapMode: Text.WordWrap
                        Accessible.name: text
                    }

                    Controls.Button {
                        text: i18n("Adicionar condição")
                        icon.name: "list-add"
                        enabled: workspaceModel.count > 0
                        onClicked: conditionModel.append({conditionId: automationEngine.createId(),
                                                          variableName: "", op: "Equals", value: ""})
                        activeFocusOnTab: true
                        Accessible.name: text
                    }
                }
            }

            Controls.GroupBox {
                Layout.fillWidth: true
                title: i18n("Permissões concedidas")
                ColumnLayout {
                    anchors.fill: parent
                    RowLayout {
                        Layout.fillWidth: true
                        Repeater {
                            model: editor.permissionNames
                            delegate: Controls.CheckBox {
                                required property string modelData
                                text: modelData
                                checked: editor.grantedPermissions.indexOf(modelData) >= 0
                                onToggled: editor.setPermission(modelData, checked)
                                activeFocusOnTab: true
                                Accessible.name: i18n("Conceder permissão %1", modelData)
                            }
                        }
                    }
                    Controls.Label {
                        Layout.fillWidth: true
                        text: i18n("Cada acção ainda precisa de declarar as permissões que exige.")
                        color: AppTheme.textSecondary
                        wrapMode: Text.WordWrap
                        Accessible.name: text
                    }
                }
            }

            Controls.Label {
                Layout.fillWidth: true
                text: i18n("Sequência de acções")
                font.weight: Font.DemiBold
                Accessible.name: text
            }

            Repeater {
                model: actionModel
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
                                model: editor.actionTypes
                                currentIndex: Math.max(0, editor.indexOf(editor.typeIds, type))
                                onActivated: (choice) => actionModel.setProperty(actionIndex, "type", currentValue)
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
                                onTextEdited: actionModel.setProperty(index, "target", text)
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
                                onValueModified: actionModel.setProperty(index, "delayMs", value)
                                activeFocusOnTab: true
                                Accessible.name: i18n("Atraso em milissegundos")
                            }
                            Controls.ToolButton {
                                text: i18n("Remover acção")
                                icon.name: "list-remove"
                                display: Controls.AbstractButton.IconOnly
                                onClicked: actionModel.remove(index)
                                activeFocusOnTab: true
                                Accessible.name: text
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            Controls.Label {
                                text: i18n("Condições (IDs)")
                            }
                            Controls.TextField {
                                Layout.fillWidth: true
                                text: conditions
                                placeholderText: i18n("IDs separados por vírgulas")
                                onTextEdited: actionModel.setProperty(actionIndex, "conditions", text)
                                activeFocusOnTab: true
                                Accessible.name: i18n("Identificadores das condições da acção")
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            Controls.Label {
                                text: i18n("Permissões exigidas")
                            }
                            Repeater {
                                model: editor.permissionNames
                                delegate: Controls.CheckBox {
                                    required property string modelData
                                    text: modelData
                                    checked: editor.hasId(requiredPermissions, modelData)
                                    onToggled: actionModel.setProperty(
                                        actionIndex, "requiredPermissions",
                                        editor.toggleId(requiredPermissions, modelData, checked))
                                    activeFocusOnTab: true
                                    Accessible.name: i18n("Exigir permissão %1", modelData)
                                }
                            }
                        }

                        Controls.CheckBox {
                            text: i18n("Pedir confirmação antes de executar")
                            checked: confirmBeforeRun
                            onToggled: actionModel.setProperty(index, "confirmBeforeRun", checked)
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
                visible: actionModel.count === 0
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
                    onClicked: actionModel.append({type: "delay", target: "", delayMs: 1000,
                                                   conditions: "", requiredPermissions: "",
                                                   confirmBeforeRun: false})
                    activeFocusOnTab: true
                    Accessible.name: text
                }

                Controls.Button {
                    text: i18n("Guardar sequência")
                    icon.name: "document-save"
                    enabled: workspaceModel.count > 0 && nameField.text.trim().length > 0
                             && actionModel.count > 0
                    onClicked: editor.saveSequence()
                    activeFocusOnTab: true
                    Accessible.name: text
                }

                Controls.Button {
                    text: i18n("Pré-visualizar")
                    icon.name: "view-list-details"
                    enabled: workspaceModel.count > 0
                    onClicked: {
                        editor.previewLines = automationEngine.previewDraft(editor.encodedActions(),
                                                                            editor.triggerValue(),
                                                                            consentCheck.checked)
                        editor.statusMessage = ""
                    }
                    activeFocusOnTab: true
                    Accessible.name: text
                }

                Controls.Button {
                    text: editor.savedId.length > 0 ? i18n("Executar guardada")
                                                    : i18n("Executar sequência")
                    icon.name: "system-run"
                    enabled: workspaceModel.count > 0 && !automationEngine.running
                    onClicked: {
                        if (!editor.validateDraft()) {
                            editor.statusMessage = ""
                            return
                        }
                        if (editor.savedId.length > 0) {
                            editor.lastRunId = automationEngine.runSaved(
                                editor.selectedWorkspaceId(), editor.savedId, consentCheck.checked)
                            return
                        }
                        editor.lastRunId = automationEngine.runDraft(editor.selectedWorkspaceId(),
                                                                     nameField.text,
                                                                     editor.triggerValue(),
                                                                     editor.encodedActions(),
                                                                     consentCheck.checked,
                                                                     editor.draftId)
                    }
                    activeFocusOnTab: true
                    Accessible.name: text
                }

                Controls.Button {
                    text: i18n("Cancelar")
                    icon.name: "dialog-cancel"
                    enabled: automationEngine.running && editor.lastRunId.length > 0
                    onClicked: automationEngine.cancelRun(editor.lastRunId)
                    activeFocusOnTab: true
                    Accessible.name: text
                }
            }

            Repeater {
                model: editor.previewLines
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
                visible: editor.statusMessage.length > 0
                text: editor.statusMessage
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

            Controls.Label {
                Layout.fillWidth: true
                text: i18n("Automatizações guardadas")
                font.weight: Font.DemiBold
                Accessible.name: text
            }

            Repeater {
                model: editor.savedList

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
                                onClicked: editor.loadSaved(modelData)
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
                                onClicked: editor.lastRunId = automationEngine.runSaved(
                                    editor.selectedWorkspaceId(), modelData.id,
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
                visible: editor.savedList.length === 0
                text: i18n("Ainda não existem automatizações guardadas neste contexto.")
                color: AppTheme.textSecondary
                wrapMode: Text.WordWrap
                Accessible.name: text
            }

            Controls.Label {
                Layout.fillWidth: true
                text: i18n("Gatilhos registados")
                font.weight: Font.DemiBold
                Accessible.name: text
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

            Controls.Label {
                Layout.fillWidth: true
                text: i18n("Histórico de execuções")
                font.weight: Font.DemiBold
                Accessible.name: text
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
                                onClicked: editor.repeatRun(modelData.id)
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
    }

    onWorkspaceIdChanged: editor.selectWorkspace()

    Component.onCompleted: {
        editor.selectWorkspace()
        editor.newSequence()
        editor.refreshSaved()
    }
}
