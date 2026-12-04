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
            placeholderText: i18n("E.g.: Development")
            onAccepted: root.save()
            Accessible.name: i18n("Context name")
        }

        Controls.Label {
            text: i18n("Description (optional)")
        }

        Controls.TextArea {
            id: descriptionField
            Layout.fillWidth: true
            Layout.preferredHeight: Kirigami.Units.gridUnit * 5
            placeholderText: i18n("Apps, projects, and tasks for this context")
            wrapMode: TextEdit.Wrap
            Accessible.name: i18n("Context description")
        }

        Controls.Label {
            visible: root.editing
            text: i18n("Icon (theme name, e.g.: folder)")
        }

        Controls.TextField {
            id: iconField
            visible: root.editing
            Layout.fillWidth: true
            placeholderText: i18n("E.g.: applications-games")
            onAccepted: root.save()
            Accessible.name: i18n("Context icon")
        }

        Controls.Label {
            visible: root.editing
            text: i18n("Accent color (#RRGGBB or #RRGGBBAA)")
        }

        Controls.TextField {
            id: colorField
            visible: root.editing
            Layout.fillWidth: true
            placeholderText: i18n("E.g.: #3daee9")
            onAccepted: root.save()
            Accessible.name: i18n("Context accent color")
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
            Accessible.name: i18n("Context tags")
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
