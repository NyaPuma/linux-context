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

    property string automationName: ""
    property string automationTriggerPath: ""
    property int automationTriggerIntervalMs: 60000
    property bool automationConsentChecked: false
    property int automationTriggerIndex: 0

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

    property var workspaceComboItem: null

    function selectWorkspace() {
        if (!editor.contextMode)
            return
        if (!editor.workspaceComboItem)
            return
        const index = editor.workspaceComboItem.indexOfValue(editor.workspaceId)
        if (index >= 0)
            editor.workspaceComboItem.setCurrentIndex(index)
    }

    function triggerValue() {
        return editor.triggerIds[editor.automationTriggerIndex]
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
        editor.automationName = ""
        editor.automationTriggerPath = ""
        editor.automationTriggerIntervalMs = 60000
        editor.automationConsentChecked = false
        editor.automationTriggerIndex = 0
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
            name: editor.automationName,
            trigger: editor.triggerValue(),
            triggerPath: editor.automationTriggerPath,
            triggerIntervalMs: editor.automationTriggerIntervalMs,
            consentGiven: editor.automationConsentChecked,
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
            editor.automationConsentChecked = consentOk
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
        editor.automationName = row.name
        editor.automationTriggerIndex = editor.indexOfTrigger(row.trigger)
        editor.automationTriggerPath = row.triggerPath
        editor.automationTriggerIntervalMs = row.triggerIntervalMs > 0 ? row.triggerIntervalMs : 60000
        editor.automationConsentChecked = automationEngine.consentValid(editor.selectedWorkspaceId(), row.id)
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

    readonly property alias actionModel: _actionModel
    readonly property alias variableModel: _variableModel
    readonly property alias conditionModel: _conditionModel

    ListModel {
        id: _actionModel
    }

    ListModel {
        id: _variableModel
    }

    ListModel {
        id: _conditionModel
    }

    Controls.ScrollView {
        id: scroll
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true

        ColumnLayout {
            width: scroll.availableWidth
            spacing: AppTheme.sectionSpacing

            AutomationIdentificationSection {
                Layout.fillWidth: true
                editor: editor
            }

            AutomationTriggersSection {
                Layout.fillWidth: true
                editor: editor
            }

            AutomationSequenceSection {
                Layout.fillWidth: true
                editor: editor
            }

            AutomationVariablesSection {
                Layout.fillWidth: true
                editor: editor
            }

            AutomationConditionsSection {
                Layout.fillWidth: true
                editor: editor
            }

            AutomationPermissionsSection {
                Layout.fillWidth: true
                editor: editor
            }

            AutomationPreviewSection {
                Layout.fillWidth: true
                editor: editor
            }

            AutomationSavedSection {
                Layout.fillWidth: true
                editor: editor
            }

            AutomationHistorySection {
                Layout.fillWidth: true
                editor: editor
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
