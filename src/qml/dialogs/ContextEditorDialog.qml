import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Controls.Dialog {
    id: root

    // workspaceId vazio identifica a criação; openFor() configura a edição.
    property string workspaceId: ""
    property bool editing: false

    title: root.editing ? i18n("Editar contexto") : i18n("Criar contexto")
    modal: true
    standardButtons: Controls.Dialog.NoButton
    width: Math.min(parent.width - Kirigami.Units.largeSpacing * 4, 520)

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
            onAccepted: root.save()
            Accessible.name: i18n("Nome do contexto")
        }

        Controls.Label {
            text: i18n("Descrição (opcional)")
        }

        Controls.TextArea {
            id: descriptionField
            Layout.fillWidth: true
            Layout.preferredHeight: Kirigami.Units.gridUnit * 5
            placeholderText: i18n("Aplicações, projectos e tarefas deste contexto")
            wrapMode: TextEdit.Wrap
            Accessible.name: i18n("Descrição do contexto")
        }

        Controls.Label {
            visible: root.editing
            text: i18n("Ícone (nome do tema, ex.: folder)")
        }

        Controls.TextField {
            id: iconField
            visible: root.editing
            Layout.fillWidth: true
            placeholderText: i18n("Ex.: applications-games")
            onAccepted: root.save()
            Accessible.name: i18n("Ícone do contexto")
        }

        Controls.Label {
            visible: root.editing
            text: i18n("Cor de destaque (#RRGGBB ou #RRGGBBAA)")
        }

        Controls.TextField {
            id: colorField
            visible: root.editing
            Layout.fillWidth: true
            placeholderText: i18n("Ex.: #3daee9")
            onAccepted: root.save()
            Accessible.name: i18n("Cor de destaque do contexto")
            Accessible.description: i18n("Hexadecimal com seis ou oito dígitos")
        }

        Controls.Label {
            visible: root.editing
            text: i18n("Etiquetas (separadas por vírgula)")
        }

        Controls.TextField {
            id: tagsField
            visible: root.editing
            Layout.fillWidth: true
            placeholderText: i18n("Ex.: foco, código")
            onAccepted: root.save()
            Accessible.name: i18n("Etiquetas do contexto")
        }

        Controls.Label {
            Layout.fillWidth: true
            visible: workspaceModel.errorMessage.length > 0
            text: workspaceModel.errorMessage
            color: Kirigami.Theme.negativeTextColor
            wrapMode: Text.WordWrap
            Accessible.name: text
        }

        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }

            Controls.Button {
                text: i18n("Cancelar")
                onClicked: root.close()
                Accessible.name: text
            }

            Controls.Button {
                text: root.editing ? i18n("Guardar") : i18n("Criar")
                icon.name: root.editing ? "document-save" : "dialog-ok-apply"
                enabled: nameField.text.trim().length > 0
                onClicked: root.save()
                Accessible.name: text
            }
        }
    }

    function openForCreate() {
        root.workspaceId = ""
        root.editing = false
        nameField.clear()
        descriptionField.clear()
        root.open()
    }

    function openFor(id, name, description, tags, iconName, accentColor) {
        root.workspaceId = id
        root.editing = true
        nameField.text = name
        descriptionField.text = description
        iconField.text = iconName
        colorField.text = accentColor
        tagsField.text = tags.join(", ")
        root.open()
    }

    function save() {
        if (root.editing) {
            if (workspaceModel.updateWorkspace(root.workspaceId,
                                               nameField.text,
                                               descriptionField.text,
                                               tagsField.text.split(","),
                                               iconField.text,
                                               colorField.text)) {
                root.close()
            }
        } else if (workspaceModel.createWorkspace(nameField.text, descriptionField.text)) {
            nameField.clear()
            descriptionField.clear()
            root.close()
        }
    }

    onOpened: {
        workspaceModel.clearError()
        nameField.forceActiveFocus()
    }
}
