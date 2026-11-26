import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import QtQuick.Dialogs as Dialogs
import org.kde.kirigami as Kirigami

Kirigami.ApplicationWindow {
    id: root

    width: 1080
    height: 720
    minimumWidth: 760
    minimumHeight: 540
    title: i18n("Linux Context")

    pageStack.initialPage: Kirigami.Page {
        id: homePage
        title: i18n("Os teus contextos")

        ColumnLayout {
            anchors.fill: parent
            spacing: Kirigami.Units.largeSpacing

            RowLayout {
                Layout.fillWidth: true
                spacing: Kirigami.Units.largeSpacing

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing

                    Controls.Label {
                        text: i18n("Organiza o teu ambiente de trabalho")
                        font.pixelSize: 24
                        font.weight: Font.DemiBold
                    }

                    Controls.Label {
                        text: i18n("Cria contextos para actividades, projectos e rotinas diferentes.")
                        color: Kirigami.Theme.disabledTextColor
                        wrapMode: Text.WordWrap
                    }
                }

                Controls.TextField {
                    id: searchField
                    Layout.fillWidth: true
                    placeholderText: i18n("Pesquisar contextos...")
                    onTextChanged: workspaceModel.setSearchFilter(text)
                }

                Controls.CheckBox {
                    text: i18n("Arquivados")
                    checked: workspaceModel.showArchived
                    onToggled: workspaceModel.showArchived = checked
                }

                Controls.Button {
                    text: i18n("Novo contexto")
                    icon.name: "list-add"
                    onClicked: createDialog.open()
                }

                Controls.Button {
                    text: i18n("Importar")
                    icon.name: "document-open"
                    onClicked: importDialog.open()
                }
            }

            Controls.Label {
                Layout.fillWidth: true
                visible: workspaceModel.errorMessage.length > 0
                text: workspaceModel.errorMessage
                color: Kirigami.Theme.negativeTextColor
                wrapMode: Text.WordWrap
            }

            Controls.Label {
                Layout.fillWidth: true
                visible: workspaceModel.statusMessage.length > 0
                text: workspaceModel.statusMessage
                color: Kirigami.Theme.positiveTextColor
                wrapMode: Text.WordWrap
            }

            Controls.Label {
                Layout.fillWidth: true
                visible: workspaceModel.count === 0
                text: searchField.text.length > 0
                      ? i18n("Nenhum contexto corresponde à pesquisa.")
                      : i18n("Ainda não existem contextos. Cria o primeiro para começares a organizar o teu trabalho.")
                color: Kirigami.Theme.disabledTextColor
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                wrapMode: Text.WordWrap
                Layout.fillHeight: true
            }

            ListView {
                id: workspaceList
                Layout.fillWidth: true
                Layout.fillHeight: true
                visible: workspaceModel.count > 0
                model: workspaceModel
                clip: true
                spacing: Kirigami.Units.mediumSpacing

                delegate: Controls.Frame {
                    id: workspaceCard
                    required property string workspaceId
                    required property string name
                    required property string description
                    required property var tags
                    required property bool favorite
                    required property bool archived

                    width: ListView.view.width

                    RowLayout {
                        anchors.fill: parent
                        spacing: Kirigami.Units.largeSpacing

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: Kirigami.Units.smallSpacing

                            Controls.Label {
                                Layout.fillWidth: true
                                text: workspaceCard.favorite
                                      ? "★ " + workspaceCard.name
                                      : workspaceCard.name
                                font.weight: Font.DemiBold
                                font.pixelSize: 18
                                elide: Text.ElideRight
                            }

                            Controls.Label {
                                Layout.fillWidth: true
                                text: workspaceCard.description.length > 0
                                      ? workspaceCard.description
                                      : i18n("Sem descrição")
                                color: Kirigami.Theme.disabledTextColor
                                wrapMode: Text.WordWrap
                            }

                            Controls.Label {
                                Layout.fillWidth: true
                                visible: workspaceCard.tags.length > 0
                                text: workspaceCard.tags.join(", ")
                                color: Kirigami.Theme.disabledTextColor
                                font.pixelSize: 12
                                elide: Text.ElideRight
                            }
                        }

                        Controls.ToolButton {
                            text: i18n("Subir")
                            icon.name: "go-up"
                            display: Controls.AbstractButton.IconOnly
                            enabled: searchField.text.length === 0 && !workspaceModel.showArchived
                            onClicked: workspaceModel.moveWorkspace(workspaceCard.workspaceId, -1)
                            Controls.ToolTip.visible: hovered
                            Controls.ToolTip.text: i18n("Mover para cima")
                        }

                        Controls.ToolButton {
                            text: i18n("Descer")
                            icon.name: "go-down"
                            display: Controls.AbstractButton.IconOnly
                            enabled: searchField.text.length === 0 && !workspaceModel.showArchived
                            onClicked: workspaceModel.moveWorkspace(workspaceCard.workspaceId, 1)
                            Controls.ToolTip.visible: hovered
                            Controls.ToolTip.text: i18n("Mover para baixo")
                        }

                        Controls.ToolButton {
                            text: i18n("Favorito")
                            icon.name: workspaceCard.favorite ? "star" : "star-outline"
                            display: Controls.AbstractButton.IconOnly
                            onClicked: workspaceModel.toggleFavorite(workspaceCard.workspaceId)
                            Controls.ToolTip.visible: hovered
                            Controls.ToolTip.text: i18n("Alternar favorito")
                        }

                        Controls.ToolButton {
                            text: i18n("Editar")
                            icon.name: "document-edit"
                            display: Controls.AbstractButton.IconOnly
                            onClicked: editDialog.openFor(workspaceCard.workspaceId,
                                                          workspaceCard.name,
                                                          workspaceCard.description,
                                                          workspaceCard.tags)
                            Controls.ToolTip.visible: hovered
                            Controls.ToolTip.text: i18n("Editar contexto")
                        }

                        Controls.ToolButton {
                            text: i18n("Duplicar")
                            icon.name: "edit-copy"
                            display: Controls.AbstractButton.IconOnly
                            onClicked: workspaceModel.duplicateWorkspace(workspaceCard.workspaceId)
                            Controls.ToolTip.visible: hovered
                            Controls.ToolTip.text: i18n("Duplicar contexto")
                        }

                        Controls.ToolButton {
                            text: i18n("Exportar")
                            icon.name: "document-save-as"
                            display: Controls.AbstractButton.IconOnly
                            onClicked: {
                                exportDialog.workspaceId = workspaceCard.workspaceId
                                exportDialog.open()
                            }
                            Controls.ToolTip.visible: hovered
                            Controls.ToolTip.text: i18n("Exportar contexto")
                        }

                        Controls.ToolButton {
                            text: i18n("Pré-visualizar acções")
                            icon.name: "view-list-details"
                            display: Controls.AbstractButton.IconOnly
                            onClicked: {
                                previewDialog.workspaceId = workspaceCard.workspaceId
                                previewDialog.confirmActivation = false
                                activationService.showPreview(workspaceCard.workspaceId)
                                previewDialog.open()
                            }
                            Controls.ToolTip.visible: hovered
                            Controls.ToolTip.text: text
                        }

                        Controls.ToolButton {
                            text: i18n("Activar contexto")
                            icon.name: "system-run"
                            display: Controls.AbstractButton.IconOnly
                            onClicked: {
                                previewDialog.workspaceId = workspaceCard.workspaceId
                                previewDialog.confirmActivation = true
                                activationService.showPreview(workspaceCard.workspaceId)
                                previewDialog.open()
                            }
                            Controls.ToolTip.visible: hovered
                            Controls.ToolTip.text: text
                        }

                        Controls.ToolButton {
                            text: workspaceCard.archived ? i18n("Restaurar") : i18n("Arquivar")
                            icon.name: workspaceCard.archived ? "edit-undo" : "archive"
                            display: Controls.AbstractButton.IconOnly
                            onClicked: workspaceModel.archiveWorkspace(workspaceCard.workspaceId,
                                                                       !workspaceCard.archived)
                            Controls.ToolTip.visible: hovered
                            Controls.ToolTip.text: text
                        }

                        Controls.ToolButton {
                            text: i18n("Remover")
                            icon.name: "edit-delete"
                            display: Controls.AbstractButton.IconOnly
                            onClicked: workspaceModel.removeWorkspace(workspaceCard.workspaceId)
                            Controls.ToolTip.visible: hovered
                            Controls.ToolTip.text: i18n("Remover contexto")
                        }
                    }
                }
            }

            Controls.Label {
                Layout.fillWidth: true
                text: i18n("Os contextos podem ser editados, duplicados, ordenados, marcados como favoritos, arquivados, pesquisados, importados, exportados e activados; a captura e reposição de janelas chegam nas próximas fases.")
                color: Kirigami.Theme.disabledTextColor
                font.pixelSize: 12
                wrapMode: Text.WordWrap
            }
        }
    }

    Controls.Dialog {
        id: createDialog
        title: i18n("Criar contexto")
        modal: true
        standardButtons: Controls.Dialog.NoButton
        width: Math.min(root.width - Kirigami.Units.largeSpacing * 4, 520)

        ColumnLayout {
            width: parent.width
            spacing: Kirigami.Units.mediumSpacing

            Controls.Label {
                text: i18n("Nome")
            }

            Controls.TextField {
                id: nameField
                Layout.fillWidth: true
                placeholderText: i18n("Ex.: Desenvolvimento")
                onAccepted: createDialog.createWorkspace()
            }

            Controls.Label {
                text: i18n("Descrição (opcional)")
            }

            Controls.TextArea {
                id: descriptionField
                Layout.fillWidth: true
                Layout.preferredHeight: 88
                placeholderText: i18n("Aplicações, projectos e tarefas deste contexto")
                wrapMode: TextEdit.Wrap
            }

            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }

                Controls.Button {
                    text: i18n("Cancelar")
                    onClicked: createDialog.close()
                }

                Controls.Button {
                    text: i18n("Criar")
                    icon.name: "dialog-ok-apply"
                    enabled: nameField.text.trim().length > 0
                    onClicked: createDialog.createWorkspace()
                }
            }
        }

        function createWorkspace() {
            if (workspaceModel.createWorkspace(nameField.text, descriptionField.text)) {
                nameField.clear()
                descriptionField.clear()
                createDialog.close()
            }
        }

        onOpened: nameField.forceActiveFocus()
    }

    Controls.Dialog {
        id: editDialog
        title: i18n("Editar contexto")
        modal: true
        standardButtons: Controls.Dialog.NoButton
        width: Math.min(root.width - Kirigami.Units.largeSpacing * 4, 520)

        property string workspaceId: ""

        ColumnLayout {
            width: parent.width
            spacing: Kirigami.Units.mediumSpacing

            Controls.Label {
                text: i18n("Nome")
            }

            Controls.TextField {
                id: editNameField
                Layout.fillWidth: true
                onAccepted: editDialog.save()
            }

            Controls.Label {
                text: i18n("Descrição (opcional)")
            }

            Controls.TextArea {
                id: editDescriptionField
                Layout.fillWidth: true
                Layout.preferredHeight: 88
                wrapMode: TextEdit.Wrap
            }

            Controls.Label {
                text: i18n("Etiquetas (separadas por vírgula)")
            }

            Controls.TextField {
                id: editTagsField
                Layout.fillWidth: true
                placeholderText: i18n("Ex.: foco, código")
                onAccepted: editDialog.save()
            }

            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }

                Controls.Button {
                    text: i18n("Cancelar")
                    onClicked: editDialog.close()
                }

                Controls.Button {
                    text: i18n("Guardar")
                    icon.name: "document-save"
                    enabled: editNameField.text.trim().length > 0
                    onClicked: editDialog.save()
                }
            }
        }

        function openFor(id, name, description, tags) {
            editDialog.workspaceId = id
            editNameField.text = name
            editDescriptionField.text = description
            editTagsField.text = tags.join(", ")
            editDialog.open()
        }

        function save() {
            if (workspaceModel.updateWorkspace(editDialog.workspaceId,
                                               editNameField.text,
                                               editDescriptionField.text,
                                               editTagsField.text.split(","))) {
                editDialog.close()
            }
        }

        onOpened: editNameField.forceActiveFocus()
    }

    Dialogs.FileDialog {
        id: importDialog
        title: i18n("Importar contexto")
        nameFilters: [i18n("Ficheiros JSON (*.json)")]
        onAccepted: workspaceModel.importWorkspaceFromFile(selectedFile)
    }

    Dialogs.FileDialog {
        id: exportDialog
        title: i18n("Exportar contexto")
        fileMode: Dialogs.FileDialog.SaveFile
        nameFilters: [i18n("Ficheiros JSON (*.json)")]
        property string workspaceId: ""
        onAccepted: workspaceModel.exportWorkspaceToFile(exportDialog.workspaceId, selectedFile)
    }

    Controls.Dialog {
        id: previewDialog
        title: previewDialog.confirmActivation ? i18n("Confirmar acções")
                                               : i18n("Pré-visualização das acções")
        modal: true
        standardButtons: Controls.Dialog.NoButton
        width: Math.min(root.width - Kirigami.Units.largeSpacing * 4, 600)
        height: Math.min(root.height - Kirigami.Units.largeSpacing * 4, 480)

        property string workspaceId: ""
        property bool confirmActivation: false

        ColumnLayout {
            anchors.fill: parent
            spacing: Kirigami.Units.smallSpacing

            Controls.Label {
                Layout.fillWidth: true
                visible: activationService.previewList.length === 0
                text: i18n("Este contexto não tem acções para pré-visualizar.")
                color: Kirigami.Theme.disabledTextColor
                wrapMode: Text.WordWrap
            }

            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                visible: activationService.previewList.length > 0
                model: activationService.previewList
                clip: true
                spacing: Kirigami.Units.smallSpacing

                delegate: Controls.Label {
                    width: ListView.view.width
                    text: modelData
                    wrapMode: Text.WordWrap
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }

                Controls.Button {
                    visible: !previewDialog.confirmActivation
                    text: i18n("Fechar")
                    onClicked: previewDialog.close()
                }

                Controls.Button {
                    visible: previewDialog.confirmActivation
                    text: i18n("Cancelar")
                    onClicked: previewDialog.close()
                }

                Controls.Button {
                    visible: previewDialog.confirmActivation
                    text: i18n("Executar acções")
                    icon.name: "system-run"
                    enabled: activationService.previewList.length > 0 && !activationService.active
                    onClicked: {
                        previewDialog.close()
                        activationService.activateWorkspace(previewDialog.workspaceId)
                        activationDialog.open()
                    }
                }
            }
        }
    }

    Controls.Dialog {
        id: activationDialog
        title: i18n("Resultados da activação")
        modal: true
        standardButtons: Controls.Dialog.Close
        width: Math.min(root.width - Kirigami.Units.largeSpacing * 4, 600)
        height: Math.min(root.height - Kirigami.Units.largeSpacing * 4, 480)

        ColumnLayout {
            anchors.fill: parent
            spacing: Kirigami.Units.smallSpacing

            Controls.Label {
                Layout.fillWidth: true
                visible: activationService.resultList.length === 0
                text: i18n("A activar as acções do contexto...")
                color: Kirigami.Theme.disabledTextColor
                wrapMode: Text.WordWrap
            }

            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                visible: activationService.resultList.length > 0
                model: activationService.resultList
                clip: true
                spacing: Kirigami.Units.smallSpacing

                delegate: Controls.Label {
                    width: ListView.view.width
                    text: modelData
                    wrapMode: Text.WordWrap
                }
            }

            Controls.Button {
                Layout.alignment: Qt.AlignRight
                text: i18n("Cancelar")
                icon.name: "dialog-cancel"
                enabled: activationService.active
                onClicked: activationService.cancelActivation()
            }
        }
    }
}
