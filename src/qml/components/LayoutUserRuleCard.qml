import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.linuxcontext.app

Controls.Frame {
    id: matchRow
    signal fieldChanged(int ruleIndex, string key, var value)
    signal removeRequested(int ruleIndex)
    required property int ruleIndex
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
                placeholderText: i18n("Application (appId)")
                text: matchRow.entry.desktopFileName
                onTextEdited: matchRow.fieldChanged(matchRow.ruleIndex, "desktopFileName", text)
                Accessible.name: i18n("User rule application")
            }
            Controls.TextField {
                Layout.fillWidth: true
                placeholderText: i18n("Resource class")
                text: matchRow.entry.resourceClass
                onTextEdited: matchRow.fieldChanged(matchRow.ruleIndex, "resourceClass", text)
                Accessible.name: i18n("Classe da regra do user")
            }
            Controls.TextField {
                Layout.fillWidth: true
                placeholderText: i18n("Window role")
                text: matchRow.entry.windowRole
                onTextEdited: matchRow.fieldChanged(matchRow.ruleIndex, "windowRole", text)
                Accessible.name: i18n("Role da regra do user")
            }
            Controls.TextField {
                Layout.fillWidth: true
                placeholderText: i18n("Normalized title")
                text: matchRow.entry.normalizedTitle
                onTextEdited: matchRow.fieldChanged(matchRow.ruleIndex, "normalizedTitle", text)
                Accessible.name: i18n("Title da regra do user")
            }
            Controls.TextField {
                Layout.fillWidth: true
                placeholderText: i18n("Output name")
                text: matchRow.entry.outputName
                onTextEdited: matchRow.fieldChanged(matchRow.ruleIndex, "outputName", text)
                Accessible.name: i18n("Output da regra do user")
            }
            Controls.CheckBox {
                Layout.columnSpan: 2
                text: i18n("Regra activa")
                checked: matchRow.entry.enabled
                onToggled: matchRow.fieldChanged(matchRow.ruleIndex, "enabled", checked)
                Accessible.name: text
            }
        }

        Controls.Button {
            text: i18n("Remove user rule")
            icon.name: "list-remove"
            onClicked: matchRow.removeRequested(matchRow.ruleIndex)
            Accessible.name: text
            Accessible.description: i18n("Remove esta regra do user e recarrega a lista de regras.")
        }
    }
}
