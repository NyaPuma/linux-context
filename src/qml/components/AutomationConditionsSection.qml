import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

Controls.GroupBox {
    id: root
    required property var editor

    title: i18n("Conditions")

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
                    Accessible.name: i18n("Condition identifier %1", conditionId)
                }
                Controls.TextField {
                    Layout.fillWidth: true
                    text: variableName
                    placeholderText: i18n("Variable")
                    onTextEdited: root.editor.conditionModel.setProperty(index, "variableName", text)
                    activeFocusOnTab: true
                    Accessible.name: i18n("Condition variable")
                }
                Controls.ComboBox {
                    Layout.preferredWidth: Kirigami.Units.gridUnit * 10
                    model: root.editor.conditionOps
                    currentIndex: root.editor.indexOf(root.editor.conditionOps, op)
                    onActivated: root.editor.conditionModel.setProperty(index, "op", currentValue)
                    activeFocusOnTab: true
                    Accessible.name: i18n("Condition operation")
                }
                Controls.TextField {
                    Layout.fillWidth: true
                    text: value
                    placeholderText: i18n("Value")
                    onTextEdited: root.editor.conditionModel.setProperty(index, "value", text)
                    activeFocusOnTab: true
                    Accessible.name: i18n("Condition value")
                }
                Controls.ToolButton {
                    text: i18n("Remove condition")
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
            text: i18n("No conditions: all actions are executed.")
            color: AppTheme.textSecondary
            wrapMode: Text.WordWrap
            Accessible.name: text
        }

        Controls.Button {
            text: i18n("Add condition")
            icon.name: "list-add"
            enabled: root.editor.hasUsableContext
            onClicked: root.editor.conditionModel.append({conditionId: automationEngine.createId(),
                                                          variableName: "", op: "Equals", value: ""})
            activeFocusOnTab: true
            Accessible.name: text
        }
    }
}
