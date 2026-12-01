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
        title: i18n("Identificação")
        description: i18n("Contexto e nome da automatização.")
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: AppTheme.tightSpacing
        visible: root.editor.contextMode

        Kirigami.Icon {
            Layout.preferredWidth: AppTheme.iconSizeMedium
            Layout.preferredHeight: AppTheme.iconSizeMedium
            source: root.editor.workspaceIcon().length > 0 ? root.editor.workspaceIcon() : "folder"
            Accessible.name: i18n("Ícone do contexto")
        }

        Controls.Label {
            Layout.fillWidth: true
            text: root.editor.workspaceName().length > 0 ? root.editor.workspaceName() : i18n("Contexto seleccionado")
            font.weight: Font.DemiBold
            wrapMode: Text.WordWrap
            Accessible.name: text
        }

        StatusBadge {
            visible: root.editor.contextMode
            text: i18n("Contexto")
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
        Accessible.name: i18n("Contexto da automatização")
        activeFocusOnTab: true
    }

    Controls.Label {
        Layout.fillWidth: true
        visible: !root.editor.hasUsableContext
        text: workspaceModel.totalCount === 0
              ? i18n("Cria primeiro um contexto para definir automatizações.")
              : i18n("Nenhum contexto está visível. Limpa a pesquisa ou mostra arquivados em Contextos.")
        color: AppTheme.textSecondary
        wrapMode: Text.WordWrap
        Accessible.name: text
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: AppTheme.tightSpacing

        Controls.TextField {
            Layout.fillWidth: true
            placeholderText: i18n("Nome da sequência")
            enabled: root.editor.hasUsableContext
            focus: true
            activeFocusOnTab: true
            Accessible.name: i18n("Nome da sequência")
            text: root.editor.automationName
            onTextEdited: root.editor.automationName = text
            Keys.onReturnPressed: root.editor.saveSequence()
        }

        Controls.Button {
            text: i18n("Nova sequência")
            icon.name: "document-new"
            onClicked: root.editor.newSequence()
            Accessible.name: text
            activeFocusOnTab: true
        }
    }

    Component.onCompleted: root.editor.workspaceComboItem = workspaceCombo
}
