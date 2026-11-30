import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

Kirigami.Page {
    id: editor
    title: i18n("Acções do contexto")

    property string editingId: ""
    // Quando definido pela página wrapper, pré-selecciona este contexto; vazio mantém o ComboBox.
    property string workspaceId: ""

    property var typeIds: ["application", "file", "url"]
    property var typeNames: [i18n("Aplicação (.desktop)"), i18n("Ficheiro ou pasta"), i18n("URL")]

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

    function selectWorkspace() {
        if (!editor.contextMode)
            return
        const index = workspaceCombo.indexOfValue(editor.workspaceId)
        if (index >= 0)
            workspaceCombo.setCurrentIndex(index)
    }

    function selectedWorkspaceId() {
        if (editor.contextMode)
            return editor.workspaceId
        return workspaceCombo.currentValue !== undefined ? String(workspaceCombo.currentValue) : ""
    }

    function clearForm() {
        editor.editingId = ""
        typeCombo.currentIndex = 0
        desktopField.clear()
        pathField.clear()
        argsField.clear()
        workdirField.clear()
        orderField.value = 0
    }

    function refresh() {
        entryModel.clear()
        const rows = workspaceModel.launchEntries(editor.selectedWorkspaceId())
        for (let index = 0; index < rows.length; ++index) {
            entryModel.append(rows[index])
        }
        workspaceModel.clearError()
    }

    function saveEntry() {
        const argumentsText = argsField.text.trim()
        const argumentList = argumentsText.length > 0
                             ? argumentsText.split(",").map(value => value.trim()).filter(value => value.length > 0)
                             : []
        const type = editor.typeIds[typeCombo.currentIndex]
        const ok = editor.editingId.length > 0
                   ? workspaceModel.updateLaunchEntry(editor.editingId, desktopField.text,
                                                      pathField.text, argumentList, workdirField.text,
                                                      type, orderField.value)
                   : workspaceModel.addLaunchEntry(editor.selectedWorkspaceId(), desktopField.text,
                                                   pathField.text, argumentList, workdirField.text,
                                                   type, orderField.value)
        if (ok) {
            editor.clearForm()
            editor.refresh()
            activationService.showPreview(editor.selectedWorkspaceId())
        }
    }

    ListModel {
        id: entryModel
    }

    ColumnLayout {
        anchors.fill: parent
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
                editor.clearForm()
                editor.refresh()
            }
            Accessible.name: i18n("Contexto das acções")
        }

        Controls.Label {
            Layout.fillWidth: true
            visible: workspaceModel.count === 0
            text: i18n("Cria primeiro um contexto para definir as suas acções.")
            color: AppTheme.textSecondary
            wrapMode: Text.WordWrap
        }

        Controls.Label {
            Layout.fillWidth: true
            text: i18n("Nova acção (ou edita uma acção existente)")
            font.weight: Font.DemiBold
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: AppTheme.tightSpacing

            Controls.ComboBox {
                id: typeCombo
                model: editor.typeNames
                enabled: workspaceModel.count > 0
                Accessible.name: i18n("Tipo de acção")
            }

            Controls.TextField {
                id: desktopField
                Layout.fillWidth: true
                visible: editor.typeIds[typeCombo.currentIndex] === "application"
                placeholderText: i18n("ID .desktop, ex.: org.kde.kate.desktop")
                enabled: workspaceModel.count > 0
                Accessible.name: i18n("Identificador da aplicação")
            }

            Controls.TextField {
                id: pathField
                Layout.fillWidth: true
                visible: editor.typeIds[typeCombo.currentIndex] !== "application"
                placeholderText: editor.typeIds[typeCombo.currentIndex] === "url"
                                 ? i18n("URL http, https, mailto ou file")
                                 : i18n("Caminho local do ficheiro ou pasta")
                enabled: workspaceModel.count > 0
                Accessible.name: i18n("Caminho ou URL da acção")
            }

            Controls.SpinBox {
                id: orderField
                from: 0
                to: 9999
                enabled: workspaceModel.count > 0
                Accessible.name: i18n("Ordem da acção")
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: AppTheme.tightSpacing
            visible: editor.typeIds[typeCombo.currentIndex] === "application"

            Controls.TextField {
                id: argsField
                Layout.fillWidth: true
                placeholderText: i18n("Argumentos separados por vírgula")
                enabled: workspaceModel.count > 0
                Accessible.name: i18n("Argumentos da aplicação")
            }

            Controls.TextField {
                id: workdirField
                Layout.fillWidth: true
                placeholderText: i18n("Pasta de trabalho (opcional)")
                enabled: workspaceModel.count > 0
                Accessible.name: i18n("Pasta de trabalho")
            }
        }

        Controls.Label {
            Layout.fillWidth: true
            visible: workspaceModel.errorMessage.length > 0
            text: workspaceModel.errorMessage
            color: AppTheme.negative
            wrapMode: Text.WordWrap
            Accessible.name: text
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: AppTheme.tightSpacing

            Controls.Button {
                text: i18n("Adicionar ou guardar acção")
                icon.name: "document-save"
                enabled: workspaceModel.count > 0
                onClicked: editor.saveEntry()
                Accessible.name: text
            }

            Controls.Button {
                text: i18n("Limpar formulário")
                icon.name: "edit-clear"
                onClicked: editor.clearForm()
                Accessible.name: text
            }

            Controls.Button {
                text: i18n("Pré-visualizar")
                icon.name: "view-list-details"
                enabled: workspaceModel.count > 0
                onClicked: activationService.showPreview(editor.selectedWorkspaceId())
                Accessible.name: text
            }
        }

        Controls.Label {
            Layout.fillWidth: true
            text: i18n("Acções do contexto (%1)", entryModel.count)
            font.weight: Font.DemiBold
        }

        ListView {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(contentHeight, Kirigami.Units.gridUnit * 12)
            model: entryModel
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            delegate: Controls.Frame {
                id: actionRow
                required property int index
                required property string desktopId
                required property string path
                required property string type
                required property int sortOrder
                width: ListView.view.width

                RowLayout {
                    anchors.fill: parent
                    spacing: AppTheme.tightSpacing

                    Controls.Label {
                        Layout.fillWidth: true
                        text: actionRow.sortOrder + ". " + actionRow.type + " — "
                              + (actionRow.desktopId.length > 0 ? actionRow.desktopId
                                                                 : actionRow.path)
                        wrapMode: Text.WordWrap
                        Accessible.name: text
                    }

                    Controls.ToolButton {
                        text: i18n("Editar acção")
                        icon.name: "document-edit"
                        display: Controls.AbstractButton.IconOnly
                        onClicked: {
                            editor.editingId = entryModel.get(actionRow.index).id
                            const item = entryModel.get(actionRow.index)
                            typeCombo.currentIndex = Math.max(0, editor.typeIds.indexOf(item.type))
                            desktopField.text = item.desktopId
                            pathField.text = item.path
                            argsField.text = item.arguments.join(", ")
                            workdirField.text = item.workingDirectory
                            orderField.value = item.sortOrder
                        }
                        Accessible.name: text
                    }

                    Controls.ToolButton {
                        text: i18n("Remover acção")
                        icon.name: "list-remove"
                        display: Controls.AbstractButton.IconOnly
                        onClicked: {
                            const id = entryModel.get(actionRow.index).id
                            if (workspaceModel.removeLaunchEntry(id)) {
                                if (editor.editingId === id) {
                                    editor.clearForm()
                                }
                                editor.refresh()
                            }
                        }
                        Accessible.name: text
                    }
                }
            }
        }

        Controls.Label {
            Layout.fillWidth: true
            text: i18n("Pré-visualização (comandos resolvidos)")
            font.weight: Font.DemiBold
        }

        Controls.Label {
            Layout.fillWidth: true
            visible: activationService.previewStatus === "empty"
            text: i18n("Este contexto não tem acções para pré-visualizar.")
            color: AppTheme.textSecondary
            wrapMode: Text.WordWrap
        }

        Controls.Label {
            Layout.fillWidth: true
            visible: activationService.previewStatus === "error"
            text: i18n("Não foi possível pré-visualizar as acções: %1",
                       activationService.previewList.length > 0
                       ? activationService.previewList[0] : i18n("erro desconhecido"))
            color: AppTheme.negative
            wrapMode: Text.WordWrap
        }

        Repeater {
            model: activationService.previewStatus === "ready" ? activationService.previewList : []

            delegate: Controls.Label {
                width: editor.width
                text: modelData
                color: AppTheme.textSecondary
                wrapMode: Text.WordWrap
                Accessible.name: text
            }
        }
    }

    onWorkspaceIdChanged: editor.selectWorkspace()

    Component.onCompleted: {
        editor.selectWorkspace()
        editor.refresh()
    }
}
