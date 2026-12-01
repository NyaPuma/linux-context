import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

Controls.GroupBox {
    id: root
    required property var editor

    title: i18n("Condições")

    ColumnLayout {
        anchors.fill: parent
        spacing: AppTheme.tightSpacing

        Repeater {
            model: root.editor.conditionModel
            delegate: RowLayout {
                required property int index
                required property string conditionId
                required property string variableName
                required property string op
                required property string value
                Layout.fillWidth: true

                Controls.Label {
                    Layout.preferredWidth: Kirigami.Units.gridUnit * 10
                    text: conditionId
                    wrapMode: Text.WrapAnywhere
                    color: AppTheme.textSecondary
                    Accessible.name: i18n("Identificador da condição %1", conditionId)
                }
                Controls.TextField {
                    Layout.fillWidth: true
                    text: variableName
                    placeholderText: i18n("Variável")
                    onTextEdited: root.editor.conditionModel.setProperty(index, "variableName", text)
                    activeFocusOnTab: true
                    Accessible.name: i18n("Variável da condição")
                }
                Controls.ComboBox {
                    Layout.preferredWidth: Kirigami.Units.gridUnit * 10
                    model: root.editor.conditionOps
                    currentIndex: root.editor.indexOf(root.editor.conditionOps, op)
                    onActivated: root.editor.conditionModel.setProperty(index, "op", currentValue)
                    activeFocusOnTab: true
                    Accessible.name: i18n("Operação da condição")
                }
                Controls.TextField {
                    Layout.fillWidth: true
                    text: value
                    placeholderText: i18n("Valor")
                    onTextEdited: root.editor.conditionModel.setProperty(index, "value", text)
                    activeFocusOnTab: true
                    Accessible.name: i18n("Valor da condição")
                }
                Controls.ToolButton {
                    text: i18n("Remover condição")
                    icon.name: "list-remove"
                    display: Controls.AbstractButton.IconOnly
                    onClicked: root.editor.conditionModel.remove(index)
                    activeFocusOnTab: true
                    Accessible.name: text
                }
            }
        }

        Controls.Label {
            Layout.fillWidth: true
            visible: root.editor.conditionModel.count === 0
            text: i18n("Sem condições: todas as acções são executadas.")
            color: AppTheme.textSecondary
            wrapMode: Text.WordWrap
            Accessible.name: text
        }

        Controls.Button {
            text: i18n("Adicionar condição")
            icon.name: "list-add"
            enabled: root.editor.hasUsableContext
            onClicked: root.editor.conditionModel.append({conditionId: automationEngine.createId(),
                                                          variableName: "", op: "Equals", value: ""})
            activeFocusOnTab: true
            Accessible.name: text
        }
    }
}
