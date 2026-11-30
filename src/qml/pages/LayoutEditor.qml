import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

Kirigami.Page {
    id: editor
    title: i18n("Editor de disposição")

    Kirigami.Theme.inherit: false
    Kirigami.Theme.textColor: settingsModel.textColor
    Kirigami.Theme.disabledTextColor: settingsModel.disabledTextColor
    Kirigami.Theme.backgroundColor: settingsModel.backgroundColor
    Kirigami.Theme.highlightColor: settingsModel.highlightColor
    Kirigami.Theme.highlightedTextColor: settingsModel.highlightedTextColor
    Kirigami.Theme.negativeTextColor: settingsModel.negativeTextColor
    Kirigami.Theme.positiveTextColor: settingsModel.positiveTextColor

    property string workspaceId: ""
    signal closeRequested()
    property string notice: ""
    property bool loading: false

    function asArray(value) {
        if (Array.isArray(value)) {
            return value
        }
        return value && typeof value.length === "number" ? Array.prototype.slice.call(value) : []
    }

    function load() {
        editor.loading = true
        editor.notice = ""
        workspaceModel.clearError()
        profileModel.clear()
        userRuleModel.clear()
        for (const row of workspaceModel.profiles(editor.workspaceId)) {
            profileModel.append({profileJson: JSON.stringify({
                                     id: row.id, name: row.name, outputKey: row.outputKey,
                                     outputSerial: row.outputSerial, width: row.width,
                                     height: row.height, scalePercent: row.scalePercent,
                                     isDefault: row.isDefault,
                                     rules: editor.asArray(row.rules)})})
        }
        for (const row of workspaceModel.userRules(editor.workspaceId)) {
            userRuleModel.append({ruleJson: JSON.stringify({
                                      id: row.id, desktopFileName: row.desktopFileName,
                                      resourceClass: row.resourceClass, windowRole: row.windowRole,
                                      normalizedTitle: row.normalizedTitle,
                                      outputName: row.outputName, enabled: row.enabled})})
        }
        editor.loading = false
    }

    function draftProfiles() {
        const drafts = []
        for (let index = 0; index < profileModel.count; ++index) {
            drafts.push(JSON.parse(profileModel.get(index).profileJson))
        }
        return drafts
    }

    function draftUserRules() {
        const drafts = []
        for (let index = 0; index < userRuleModel.count; ++index) {
            drafts.push(JSON.parse(userRuleModel.get(index).ruleJson))
        }
        return drafts
    }

    function validateDraft() {
        editor.notice = workspaceModel.validateLayoutDraft(editor.draftProfiles(),
                                                            editor.draftUserRules())
                        ? i18n("Rascunho válido. Nada foi guardado.") : ""
    }

    function saveDraft() {
        if (workspaceModel.saveLayoutDraft(editor.workspaceId, editor.draftProfiles(),
                                           editor.draftUserRules())) {
            editor.load()
            editor.notice = i18n("Disposição guardada.")
        } else {
            editor.notice = ""
        }
    }

    function changeUserRuleField(ruleIndex, key, value) {
        const rule = JSON.parse(userRuleModel.get(ruleIndex).ruleJson)
        rule[key] = value
        userRuleModel.setProperty(ruleIndex, "ruleJson", JSON.stringify(rule))
    }

    function profileAt(profileIndex) {
        return JSON.parse(profileModel.get(profileIndex).profileJson)
    }

    function changeProfileField(profileIndex, key, value) {
        const profile = editor.profileAt(profileIndex)
        profile[key] = value
        profileModel.setProperty(profileIndex, "profileJson", JSON.stringify(profile))
    }

    function ruleArray(profileIndex) {
        return editor.profileAt(profileIndex).rules
    }

    function setRules(profileIndex, rules) {
        const profile = editor.profileAt(profileIndex)
        profile.rules = rules
        profileModel.setProperty(profileIndex, "profileJson", JSON.stringify(profile))
    }

    function changeRuleField(profileIndex, ruleIndex, key, value, numeric) {
        const rules = editor.ruleArray(profileIndex)
        if (numeric) {
            rules[ruleIndex][key] = Number(value)
        } else {
            rules[ruleIndex].selector[key] = value
        }
        editor.setRules(profileIndex, rules)
    }

    function addRule(profileIndex) {
        const rules = editor.ruleArray(profileIndex)
        rules.push({windowId: "", selector: {desktopFileName: "", resourceClass: "",
                    resourceName: "", windowRole: "", normalizedTitle: "", titleKey: "",
                    outputName: "", outputSerial: "", legacyWindowId: "", userRuleId: "",
                    normalWindow: true, transient: false, ordinal: -1},
                    x: 0, y: 0, width: 0, height: 0, desktop: -1, screen: -1})
        editor.setRules(profileIndex, rules)
    }

    function removeRule(profileIndex, ruleIndex) {
        const rules = editor.ruleArray(profileIndex)
        rules.splice(ruleIndex, 1)
        editor.setRules(profileIndex, rules)
    }

    function removeProfileAt(profileIndex) {
        const id = editor.profileAt(profileIndex).id
        if (id.length === 0) {
            profileModel.remove(profileIndex)
            return
        }
        if (workspaceModel.removeProfile(editor.workspaceId, id)) {
            editor.load()
        }
    }

    function removeUserRuleAt(ruleIndex) {
        const id = JSON.parse(userRuleModel.get(ruleIndex).ruleJson).id
        if (id.length === 0) {
            userRuleModel.remove(ruleIndex)
            return
        }
        if (workspaceModel.removeUserRule(editor.workspaceId, id)) {
            editor.load()
        }
    }

    ListModel {
        id: profileModel
    }

    ListModel {
        id: userRuleModel
    }

    ColumnLayout {
        objectName: "editorRootColumn"
        anchors.fill: parent
        spacing: AppTheme.spacing

        Controls.Label {
            Layout.fillWidth: true
            text: i18n("Contexto: %1", editor.workspaceId)
            color: AppTheme.textSecondary
            elide: Text.ElideMiddle
            Accessible.name: text
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: AppTheme.tightSpacing

            Controls.BusyIndicator {
                visible: editor.loading
                running: visible
                Accessible.name: i18n("A carregar a disposição")
            }

            Controls.Label {
                Layout.fillWidth: true
                visible: workspaceModel.errorMessage.length > 0
                text: workspaceModel.errorMessage
                color: AppTheme.negative
                wrapMode: Text.WordWrap
                Accessible.name: text
            }

            Controls.Label {
                Layout.fillWidth: true
                visible: editor.notice.length > 0 && workspaceModel.errorMessage.length === 0
                text: editor.notice
                color: AppTheme.positive
                wrapMode: Text.WordWrap
                Accessible.name: text
            }
        }

        Controls.ScrollView {
            id: editorScroll
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true

            ColumnLayout {
                width: editorScroll.availableWidth
                spacing: AppTheme.sectionSpacing

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: AppTheme.spacing

                    SectionHeader {
                        Layout.fillWidth: true
                        title: i18n("Perfis de disposição (%1)", profileModel.count)
                        description: i18n("Cada perfil corresponde a uma configuração de ecrãs e regras de janelas.")
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        visible: !editor.loading && profileModel.count === 0
                        text: i18n("Ainda não existem perfis. Captura as janelas ou adiciona um perfil.")
                        color: AppTheme.textSecondary
                        wrapMode: Text.WordWrap
                        Accessible.name: text
                    }

                    Repeater {
                        model: profileModel

                        delegate: Controls.Frame {
                            id: profileRow
                            required property int index
                            required property string profileJson
                            property var form: JSON.parse(profileRow.profileJson)
                            Layout.fillWidth: true

                            ColumnLayout {
                                anchors.fill: parent
                                spacing: AppTheme.spacing

                                SectionHeader {
                                    Layout.fillWidth: true
                                    title: profileRow.form.name.length > 0 ? profileRow.form.name : i18n("Perfil %1", profileRow.index + 1)
                                    description: profileRow.form.isDefault ? i18n("Perfil por omissão") : i18n("Perfil de disposição")
                                }

                                GridLayout {
                                    Layout.fillWidth: true
                                    columns: 2
                                    rowSpacing: AppTheme.tightSpacing
                                    columnSpacing: AppTheme.tightSpacing

                                    Controls.Label { text: i18n("Nome"); Accessible.name: text }
                                    Controls.TextField {
                                        Layout.fillWidth: true
                                        text: profileRow.form.name
                                        onTextEdited: editor.changeProfileField(profileRow.index, "name", text)
                                        Accessible.name: i18n("Nome do perfil")
                                    }

                                    Controls.Label { text: i18n("Saída"); Accessible.name: text }
                                    Controls.TextField {
                                        Layout.fillWidth: true
                                        text: profileRow.form.outputKey
                                        onTextEdited: editor.changeProfileField(profileRow.index, "outputKey", text)
                                        Accessible.name: i18n("Nome da saída do perfil")
                                    }

                                    Controls.Label { text: i18n("Serial da saída"); Accessible.name: text }
                                    Controls.TextField {
                                        Layout.fillWidth: true
                                        text: profileRow.form.outputSerial
                                        onTextEdited: editor.changeProfileField(profileRow.index, "outputSerial", text)
                                        Accessible.name: i18n("Serial da saída do perfil")
                                    }

                                    Controls.Label { text: i18n("Largura"); Accessible.name: text }
                                    Controls.SpinBox {
                                        Layout.fillWidth: true
                                        from: 0; to: 100000
                                        value: profileRow.form.width
                                        onValueModified: editor.changeProfileField(profileRow.index, "width", value)
                                        Accessible.name: i18n("Largura da saída")
                                    }

                                    Controls.Label { text: i18n("Altura"); Accessible.name: text }
                                    Controls.SpinBox {
                                        Layout.fillWidth: true
                                        from: 0; to: 100000
                                        value: profileRow.form.height
                                        onValueModified: editor.changeProfileField(profileRow.index, "height", value)
                                        Accessible.name: i18n("Altura da saída")
                                    }

                                    Controls.Label { text: i18n("Escala (%)"); Accessible.name: text }
                                    Controls.SpinBox {
                                        Layout.fillWidth: true
                                        from: 1; to: 1000
                                        value: profileRow.form.scalePercent
                                        onValueModified: editor.changeProfileField(profileRow.index, "scalePercent", value)
                                        Accessible.name: i18n("Escala do perfil em porcentagem")
                                    }

                                    Controls.CheckBox {
                                        Layout.columnSpan: 2
                                        text: i18n("Perfil por omissão")
                                        checked: profileRow.form.isDefault
                                        onToggled: editor.changeProfileField(profileRow.index, "isDefault", checked)
                                        Accessible.name: text
                                    }
                                }

                                Controls.Label {
                                    Layout.fillWidth: true
                                    text: i18n("Regras de janela (%1)", profileRow.form.rules.length)
                                    font.weight: Font.DemiBold
                                    Accessible.name: text
                                }

                                Repeater {
                                    model: profileRow.form.rules

                                    delegate: Controls.Frame {
                                        id: ruleRow
                                        required property int index
                                        required property var modelData
                                        Layout.fillWidth: true

                                        ColumnLayout {
                                            anchors.fill: parent
                                            spacing: AppTheme.tightSpacing

                                            GridLayout {
                                                Layout.fillWidth: true
                                                columns: 2
                                                rowSpacing: AppTheme.tightSpacing
                                                columnSpacing: AppTheme.tightSpacing

                                                Controls.TextField {
                                                    Layout.fillWidth: true
                                                    placeholderText: i18n("Aplicação (appId)")
                                                    text: ruleRow.modelData.selector.desktopFileName
                                                    onTextEdited: editor.changeRuleField(profileRow.index, ruleRow.index, "desktopFileName", text, false)
                                                    Accessible.name: i18n("Identificador da aplicação")
                                                }
                                                Controls.TextField {
                                                    Layout.fillWidth: true
                                                    placeholderText: i18n("Classe do recurso")
                                                    text: ruleRow.modelData.selector.resourceClass
                                                    onTextEdited: editor.changeRuleField(profileRow.index, ruleRow.index, "resourceClass", text, false)
                                                    Accessible.name: i18n("Classe do recurso")
                                                }
                                                Controls.TextField {
                                                    Layout.fillWidth: true
                                                    placeholderText: i18n("Papel da janela")
                                                    text: ruleRow.modelData.selector.windowRole
                                                    onTextEdited: editor.changeRuleField(profileRow.index, ruleRow.index, "windowRole", text, false)
                                                    Accessible.name: i18n("Papel da janela")
                                                }
                                                Controls.TextField {
                                                    Layout.fillWidth: true
                                                    placeholderText: i18n("Título normalizado")
                                                    text: ruleRow.modelData.selector.normalizedTitle
                                                    onTextEdited: editor.changeRuleField(profileRow.index, ruleRow.index, "normalizedTitle", text, false)
                                                    Accessible.name: i18n("Título normalizado")
                                                }
                                                Controls.TextField {
                                                    Layout.fillWidth: true
                                                    placeholderText: i18n("Nome da saída")
                                                    text: ruleRow.modelData.selector.outputName
                                                    onTextEdited: editor.changeRuleField(profileRow.index, ruleRow.index, "outputName", text, false)
                                                    Accessible.name: i18n("Nome da saída da regra")
                                                }
                                                Controls.TextField {
                                                    Layout.fillWidth: true
                                                    placeholderText: i18n("Serial da saída")
                                                    text: ruleRow.modelData.selector.outputSerial
                                                    onTextEdited: editor.changeRuleField(profileRow.index, ruleRow.index, "outputSerial", text, false)
                                                    Accessible.name: i18n("Serial da saída da regra")
                                                }
                                                Controls.TextField {
                                                    Layout.fillWidth: true
                                                    placeholderText: i18n("ID da regra do utilizador")
                                                    text: ruleRow.modelData.selector.userRuleId
                                                    onTextEdited: editor.changeRuleField(profileRow.index, ruleRow.index, "userRuleId", text, false)
                                                    Accessible.name: i18n("Identificador da regra do utilizador")
                                                }
                                                Controls.SpinBox {
                                                    Layout.fillWidth: true
                                                    from: 0; to: 100000
                                                    value: ruleRow.modelData.desktop
                                                    onValueModified: editor.changeRuleField(profileRow.index, ruleRow.index, "desktop", value, true)
                                                    Accessible.name: i18n("Área de trabalho virtual")
                                                }
                                                Controls.SpinBox {
                                                    Layout.fillWidth: true
                                                    from: -1; to: 100000
                                                    value: ruleRow.modelData.screen
                                                    onValueModified: editor.changeRuleField(profileRow.index, ruleRow.index, "screen", value, true)
                                                    Accessible.name: i18n("Ecrã da janela")
                                                }
                                                Controls.SpinBox {
                                                    Layout.fillWidth: true
                                                    from: -100000; to: 100000
                                                    value: ruleRow.modelData.x
                                                    onValueModified: editor.changeRuleField(profileRow.index, ruleRow.index, "x", value, true)
                                                    Accessible.name: i18n("Posição x da janela")
                                                }
                                                Controls.SpinBox {
                                                    Layout.fillWidth: true
                                                    from: -100000; to: 100000
                                                    value: ruleRow.modelData.y
                                                    onValueModified: editor.changeRuleField(profileRow.index, ruleRow.index, "y", value, true)
                                                    Accessible.name: i18n("Posição y da janela")
                                                }
                                                Controls.SpinBox {
                                                    Layout.fillWidth: true
                                                    from: 0; to: 100000
                                                    value: ruleRow.modelData.width
                                                    onValueModified: editor.changeRuleField(profileRow.index, ruleRow.index, "width", value, true)
                                                    Accessible.name: i18n("Largura da janela")
                                                }
                                                Controls.SpinBox {
                                                    Layout.fillWidth: true
                                                    from: 0; to: 100000
                                                    value: ruleRow.modelData.height
                                                    onValueModified: editor.changeRuleField(profileRow.index, ruleRow.index, "height", value, true)
                                                    Accessible.name: i18n("Altura da janela")
                                                }
                                            }

                                            Controls.Button {
                                                text: i18n("Remover regra")
                                                icon.name: "list-remove"
                                                onClicked: editor.removeRule(profileRow.index, ruleRow.index)
                                                Accessible.name: text
                                            }
                                        }
                                    }
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: AppTheme.tightSpacing

                                    Controls.Button {
                                        text: i18n("Adicionar regra")
                                        icon.name: "list-add"
                                        onClicked: editor.addRule(profileRow.index)
                                        Accessible.name: text
                                    }
                                    Controls.Button {
                                        text: i18n("Restaurar este perfil")
                                        icon.name: "view-restore"
                                        enabled: editor.workspaceId.length > 0 && profileRow.form.id.length > 0
                                        onClicked: activationService.restoreWorkspaceLayoutForProfile(editor.workspaceId, profileRow.form.id)
                                        Accessible.name: text
                                    }
                                    Controls.Button {
                                        text: i18n("Remover perfil")
                                        icon.name: "list-remove"
                                        onClicked: editor.removeProfileAt(profileRow.index)
                                        Accessible.name: text
                                        Accessible.description: i18n("Remove este perfil e recarrega a lista de perfis.")
                                    }
                                }
                            }
                        }
                    }

                    Controls.Button {
                        Layout.alignment: Qt.AlignLeft
                        text: i18n("Adicionar perfil")
                        icon.name: "list-add"
                        onClicked: profileModel.append({profileJson: JSON.stringify({
                                                            id: "", name: "", outputKey: "",
                                                            outputSerial: "", width: 0, height: 0,
                                                            scalePercent: 100, isDefault: false,
                                                            rules: []})})
                        Accessible.name: text
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: AppTheme.spacing

                    SectionHeader {
                        Layout.fillWidth: true
                        title: i18n("Regras do utilizador (%1)", userRuleModel.count)
                        description: i18n("Regras de correspondência para associar janelas a perfis.")
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        visible: !editor.loading && userRuleModel.count === 0
                        text: i18n("Ainda não existem regras de correspondência. Adiciona uma para associar uma janela pelo identificador da aplicação ou classe.")
                        color: AppTheme.textSecondary
                        wrapMode: Text.WordWrap
                        Accessible.name: text
                    }

                    Repeater {
                        model: userRuleModel

                        delegate: Controls.Frame {
                            id: matchRow
                            required property int index
                            required property string ruleJson
                            property var entry: JSON.parse(matchRow.ruleJson)
                            Layout.fillWidth: true

                            ColumnLayout {
                                anchors.fill: parent
                                spacing: AppTheme.tightSpacing

                                GridLayout {
                                    Layout.fillWidth: true
                                    columns: 2
                                    rowSpacing: AppTheme.tightSpacing
                                    columnSpacing: AppTheme.tightSpacing

                                    Controls.TextField {
                                        Layout.fillWidth: true
                                        placeholderText: i18n("Aplicação (appId)")
                                        text: matchRow.entry.desktopFileName
                                        onTextEdited: editor.changeUserRuleField(matchRow.index, "desktopFileName", text)
                                        Accessible.name: i18n("Aplicação da regra do utilizador")
                                    }
                                    Controls.TextField {
                                        Layout.fillWidth: true
                                        placeholderText: i18n("Classe do recurso")
                                        text: matchRow.entry.resourceClass
                                        onTextEdited: editor.changeUserRuleField(matchRow.index, "resourceClass", text)
                                        Accessible.name: i18n("Classe da regra do utilizador")
                                    }
                                    Controls.TextField {
                                        Layout.fillWidth: true
                                        placeholderText: i18n("Papel da janela")
                                        text: matchRow.entry.windowRole
                                        onTextEdited: editor.changeUserRuleField(matchRow.index, "windowRole", text)
                                        Accessible.name: i18n("Papel da regra do utilizador")
                                    }
                                    Controls.TextField {
                                        Layout.fillWidth: true
                                        placeholderText: i18n("Título normalizado")
                                        text: matchRow.entry.normalizedTitle
                                        onTextEdited: editor.changeUserRuleField(matchRow.index, "normalizedTitle", text)
                                        Accessible.name: i18n("Título da regra do utilizador")
                                    }
                                    Controls.TextField {
                                        Layout.fillWidth: true
                                        placeholderText: i18n("Nome da saída")
                                        text: matchRow.entry.outputName
                                        onTextEdited: editor.changeUserRuleField(matchRow.index, "outputName", text)
                                        Accessible.name: i18n("Saída da regra do utilizador")
                                    }
                                    Controls.CheckBox {
                                        Layout.columnSpan: 2
                                        text: i18n("Regra activa")
                                        checked: matchRow.entry.enabled
                                        onToggled: editor.changeUserRuleField(matchRow.index, "enabled", checked)
                                        Accessible.name: text
                                    }
                                }

                                Controls.Button {
                                    text: i18n("Remover regra do utilizador")
                                    icon.name: "list-remove"
                                    onClicked: editor.removeUserRuleAt(matchRow.index)
                                    Accessible.name: text
                                    Accessible.description: i18n("Remove esta regra do utilizador e recarrega a lista de regras.")
                                }
                            }
                        }
                    }

                    Controls.Button {
                        text: i18n("Adicionar regra de correspondência")
                        icon.name: "list-add"
                        onClicked: userRuleModel.append({ruleJson: JSON.stringify({
                                                            id: "", desktopFileName: "",
                                                            resourceClass: "", windowRole: "",
                                                            normalizedTitle: "", outputName: "",
                                                            enabled: true})})
                        Accessible.name: text
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: AppTheme.spacing

                    SectionHeader {
                        Layout.fillWidth: true
                        title: i18n("Validação e compatibilidade")
                        description: i18n("Valida o rascunho, captura/reposição e verifica compatibilidade do backend.")
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        text: (typeof activationService !== "undefined" && activationService.backendStatus !== undefined)
                              ? i18n("Estado do backend: %1 (%2)", activationService.backendStatus, activationService.backendId || "")
                              : i18n("Estado do backend indisponível neste contexto.")
                        color: AppTheme.textSecondary
                        wrapMode: Text.WordWrap
                        Accessible.name: text
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: AppTheme.tightSpacing

                        Controls.Button {
                            text: i18n("Capturar disposição")
                            icon.name: "camera-photo"
                            enabled: !editor.loading && editor.workspaceId.length > 0
                                     && typeof activationService !== "undefined"
                            onClicked: activationService.captureWorkspaceLayout(editor.workspaceId)
                            Accessible.name: text
                        }

                        Controls.Button {
                            text: i18n("Repor disposição")
                            icon.name: "view-restore"
                            enabled: !editor.loading && editor.workspaceId.length > 0
                                     && typeof activationService !== "undefined"
                            onClicked: activationService.restoreWorkspaceLayout(editor.workspaceId)
                            Accessible.name: text
                        }
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        text: i18n("A captura e reposição dependem das capacidades do gestor de janelas. Se o backend for limitado, o comportamento pode ser parcial.")
                        color: AppTheme.textSecondary
                        wrapMode: Text.WordWrap
                        Accessible.name: text
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: AppTheme.tightSpacing

            Item { Layout.fillWidth: true }

            Controls.Button {
                text: i18n("Cancelar")
                icon.name: "dialog-cancel"
                activeFocusOnTab: true
                onClicked: {
                    editor.closeRequested()
                    if (typeof pageStack !== "undefined" && pageStack.depth > 1)
                        pageStack.pop()
                }
                Accessible.name: text
            }
            Controls.Button {
                text: i18n("Validar")
                icon.name: "document-check"
                activeFocusOnTab: true
                enabled: !editor.loading && editor.workspaceId.length > 0
                onClicked: editor.validateDraft()
                Accessible.name: text
            }
            Controls.Button {
                text: i18n("Guardar")
                icon.name: "document-save"
                activeFocusOnTab: true
                enabled: !editor.loading && editor.workspaceId.length > 0
                onClicked: editor.saveDraft()
                Accessible.name: text
            }
        }
    }

    Component.onCompleted: editor.load()
}
