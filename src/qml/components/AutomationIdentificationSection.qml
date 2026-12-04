import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

ColumnLayout {
    id: root
    required property var editor

    spacing: AppTheme.spacing

    SectionHeader {
        Layout.fillWidth: true
        title: i18n("Identification")
        description: i18n("Automation context and name.")
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: AppTheme.tightSpacing
        visible: root.editor.contextMode

        Kirigami.Icon {
            Layout.preferredWidth: AppTheme.iconSizeMedium
            Layout.preferredHeight: AppTheme.iconSizeMedium
            source: root.editor.workspaceIcon().length > 0 ? root.editor.workspaceIcon() : "folder"
            Accessible.name: i18n("Icon do context")
        }

        Controls.Label {
            Layout.fillWidth: true
            text: root.editor.workspaceName().length > 0 ? root.editor.workspaceName() : i18n("Context seleccionado")
            font.weight: Font.DemiBold
            wrapMode: Text.WordWrap
            Accessible.name: text
        }

        StatusBadge {
            visible: root.editor.contextMode
            text: i18n("Context")
            severity: "info"
        }
    }

    Controls.ComboBox {
        id: workspaceCombo
        Layout.fillWidth: true
        visible: !root.editor.contextMode
        model: workspaceModel
        textRole: "name"
        valueRole: "workspaceId"
        enabled: root.editor.hasUsableContext
        onActivated: {
            root.editor.newSequence()
            root.editor.refreshSaved()
        }
        Accessible.name: i18n("Automation context")
        activeFocusOnTab: true
    }

    Controls.Label {
        Layout.fillWidth: true
        visible: !root.editor.hasUsableContext
        text: workspaceModel.totalCount === 0
              ? i18n("Create a context first to define automations.")
              : i18n("No context is visible. Clear the search or show archived in Contexts.")
        color: AppTheme.textSecondary
        wrapMode: Text.WordWrap
        Accessible.name: text
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: AppTheme.tightSpacing

        Controls.TextField {
            Layout.fillWidth: true
            placeholderText: i18n("Sequence name")
            enabled: root.editor.hasUsableContext
            focus: true
            activeFocusOnTab: true
            Accessible.name: i18n("Sequence name")
            text: root.editor.automationName
            onTextEdited: root.editor.automationName = text
            Keys.onReturnPressed: root.editor.saveSequence()
        }

        Controls.Button {
            text: i18n("New sequence")
            icon.name: "document-new"
            onClicked: root.editor.newSequence()
            Accessible.name: text
            activeFocusOnTab: true
        }
    }

    Component.onCompleted: root.editor.workspaceComboItem = workspaceCombo
}
