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
        spacing: AppTheme.spacing

        RowLayout {
            Layout.fillWidth: true
            spacing: AppTheme.tightSpacing
            visible: editor.contextMode

            Kirigami.Icon {
                Layout.preferredWidth: AppTheme.iconSizeMedium
                Layout.preferredHeight: AppTheme.iconSizeMedium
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

            StatusBadge {
                visible: editor.contextMode
                text: i18n("Contexto")
                severity: "info"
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
                        title: i18n("Acção")
                        description: i18n("Define o tipo, o destino e os detalhes da acção.")
                    }

                    Controls.Frame {
                        Layout.fillWidth: true

                        ColumnLayout {
                            anchors.fill: parent
                            spacing: AppTheme.spacing

                            GridLayout {
                                Layout.fillWidth: true
                                columns: 2
                                columnSpacing: AppTheme.spacing
                                rowSpacing: AppTheme.tightSpacing

                                Controls.Label {
                                    text: i18n("Tipo")
                                    font.weight: Font.DemiBold
                                }
                                Controls.ComboBox {
                                    id: typeCombo
                                    Layout.fillWidth: true
                                    model: editor.typeNames
                                    enabled: workspaceModel.count > 0
                                    Accessible.name: i18n("Tipo de acção")
                                }

                                Controls.Label {
                                    visible: editor.typeIds[typeCombo.currentIndex] === "application"
                                    text: i18n("Aplicação")
                                    font.weight: Font.DemiBold
                                }
                                Controls.TextField {
                                    id: desktopField
                                    Layout.fillWidth: true
                                    visible: editor.typeIds[typeCombo.currentIndex] === "application"
                                    placeholderText: i18n("ID .desktop, ex.: org.kde.kate.desktop")
                                    enabled: workspaceModel.count > 0
                                    Accessible.name: i18n("Identificador da aplicação")
                                }

                                Controls.Label {
                                    visible: editor.typeIds[typeCombo.currentIndex] !== "application"
                                    text: i18n("Destino")
                                    font.weight: Font.DemiBold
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

                                Controls.Label {
                                    visible: editor.typeIds[typeCombo.currentIndex] === "application"
                                    text: i18n("Argumentos")
                                    font.weight: Font.DemiBold
                                }
                                Controls.TextField {
                                    id: argsField
                                    Layout.fillWidth: true
                                    visible: editor.typeIds[typeCombo.currentIndex] === "application"
                                    placeholderText: i18n("Argumentos separados por vírgula")
                                    enabled: workspaceModel.count > 0
                                    Accessible.name: i18n("Argumentos da aplicação")
                                }

                                Controls.Label {
                                    visible: editor.typeIds[typeCombo.currentIndex] === "application"
                                    text: i18n("Pasta de trabalho")
                                    font.weight: Font.DemiBold
                                }
                                Controls.TextField {
                                    id: workdirField
                                    Layout.fillWidth: true
                                    visible: editor.typeIds[typeCombo.currentIndex] === "application"
                                    placeholderText: i18n("Pasta de trabalho (opcional)")
                                    enabled: workspaceModel.count > 0
                                    Accessible.name: i18n("Pasta de trabalho")
                                }

                                Controls.Label {
                                    text: i18n("Ordem")
                                    font.weight: Font.DemiBold
                                }
                                Controls.SpinBox {
                                    id: orderField
                                    Layout.fillWidth: true
                                    from: 0
                                    to: 9999
                                    enabled: workspaceModel.count > 0
                                    Accessible.name: i18n("Ordem da acção")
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
                                    text: editor.editingId.length > 0 ? i18n("Guardar alterações") : i18n("Adicionar acção")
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

                                Item { Layout.fillWidth: true }

                                Controls.Button {
                                    text: i18n("Pré-visualizar")
                                    icon.name: "view-list-details"
                                    enabled: workspaceModel.count > 0
                                    onClicked: activationService.showPreview(editor.selectedWorkspaceId())
                                    Accessible.name: text
                                }
                            }
                        }
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: AppTheme.spacing

                    SectionHeader {
                        Layout.fillWidth: true
                        title: i18n("Acções configuradas (%1)", entryModel.count)
                        description: i18n("Edita, remove ou reordena as acções do contexto.")
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        visible: entryModel.count === 0
                        text: i18n("Ainda não existem acções neste contexto.")
                        color: AppTheme.textSecondary
                        wrapMode: Text.WordWrap
                    }

                    Repeater {
                        model: entryModel

                        delegate: Controls.Frame {
                            id: actionRow
                            required property int index
                            required property string desktopId
                            required property string path
                            required property string type
                            required property int sortOrder
                            Layout.fillWidth: true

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
                                            if (editor.editingId === id)
                                                editor.clearForm()
                                            editor.refresh()
                                        }
                                    }
                                    Accessible.name: text
                                }
                            }
                        }
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: AppTheme.spacing

                    SectionHeader {
                        Layout.fillWidth: true
                        title: i18n("Pré-visualização")
                        description: i18n("Comandos resolvidos antes de activar o contexto.")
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
                            Layout.fillWidth: true
                            text: modelData
                            color: AppTheme.textSecondary
                            wrapMode: Text.WordWrap
                            Accessible.name: text
                        }
                    }
                }
            }
        }
    }

    onWorkspaceIdChanged: editor.selectWorkspace()

    Component.onCompleted: {
        editor.selectWorkspace()
        editor.refresh()
    }
}
