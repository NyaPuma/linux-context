import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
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

                Controls.Button {
                    text: i18n("Novo contexto")
                    icon.name: "list-add"
                    onClicked: createDialog.open()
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
                visible: workspaceModel.count === 0
                text: i18n("Ainda não existem contextos. Cria o primeiro para começares a organizar o teu trabalho.")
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

                    width: ListView.view.width

                    RowLayout {
                        anchors.fill: parent
                        spacing: Kirigami.Units.largeSpacing

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: Kirigami.Units.smallSpacing

                            Controls.Label {
                                Layout.fillWidth: true
                                text: workspaceCard.name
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
                text: i18n("Protótipo inicial: a gestão de contextos está implementada; a captura e reposição de janelas serão desenvolvidas nas próximas fases.")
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
}
