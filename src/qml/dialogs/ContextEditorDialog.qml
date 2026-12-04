import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Controls.Dialog {
    id: root

    // An empty workspaceId means creation; openFor() configures editing.
    property string workspaceId: ""
    property bool editing: false

    title: root.editing ? i18n("Edit context") : i18n("Create context")
    modal: true
    standardButtons: Controls.Dialog.NoButton
    width: Math.min(parent.width - Kirigami.Units.largeSpacing * 4, 520)

    ColumnLayout {
        width: parent.width
        spacing: Kirigami.Units.mediumSpacing

        Controls.Label {
            text: i18n("Name")
        }

        Controls.TextField {
            id: nameField
            Layout.fillWidth: true
            placeholderText: i18n("Ex.: Desenvolvimento")
            onAccepted: root.save()
            Accessible.name: i18n("Name do context")
        }

        Controls.Label {
            text: i18n("Description (opcional)")
        }

        Controls.TextArea {
            id: descriptionField
            Layout.fillWidth: true
            Layout.preferredHeight: Kirigami.Units.gridUnit * 5
            placeholderText: i18n("Applications, projectos e tarefas deste context")
            wrapMode: TextEdit.Wrap
            Accessible.name: i18n("Description do context")
        }

        Controls.Label {
            visible: root.editing
            text: i18n("Icon (nome do tema, ex.: folder)")
        }

        Controls.TextField {
            id: iconField
            visible: root.editing
            Layout.fillWidth: true
            placeholderText: i18n("Ex.: applications-games")
            onAccepted: root.save()
            Accessible.name: i18n("Icon do context")
        }

        Controls.Label {
            visible: root.editing
            text: i18n("Color de destaque (#RRGGBB ou #RRGGBBAA)")
        }

        Controls.TextField {
            id: colorField
            visible: root.editing
            Layout.fillWidth: true
            placeholderText: i18n("Ex.: #3daee9")
            onAccepted: root.save()
            Accessible.name: i18n("Color de destaque do context")
            Accessible.description: i18n("Hexadecimal with six or eight digits")
        }

        Controls.Label {
            visible: root.editing
            text: i18n("Tags (comma-separated)")
        }

        Controls.TextField {
            id: tagsField
            visible: root.editing
            Layout.fillWidth: true
            placeholderText: i18n("E.g.: focus, code")
            onAccepted: root.save()
            Accessible.name: i18n("Tags do context")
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
                text: i18n("Cancel")
                onClicked: root.close()
                Accessible.name: text
            }

            Controls.Button {
                text: root.editing ? i18n("Save") : i18n("Create")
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
