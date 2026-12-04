import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.linuxcontext.app

Controls.GroupBox {
    id: root
    required property var editor

    title: i18n("Variables")

    ColumnLayout {
        anchors.fill: parent
        spacing: AppTheme.tightSpacing

        Repeater {
            model: root.editor.variableModel
            delegate: RowLayout {
                required property int index
                required property string name
                required property string kind
                required property string value
                Layout.fillWidth: true

                Controls.TextField {
                    Layout.fillWidth: true
                    text: name
                    placeholderText: i18n("Name")
                    onTextEdited: root.editor.variableModel.setProperty(index, "name", text)
                    activeFocusOnTab: true
                    Accessible.name: i18n("Variable name")
                }
                Controls.ComboBox {
                    Layout.preferredWidth: Kirigami.Units.gridUnit * 9
                    model: root.editor.variableKinds
                    currentIndex: root.editor.indexOf(root.editor.variableKinds, kind)
                    onActivated: root.editor.variableModel.setProperty(index, "kind", currentValue)
                    activeFocusOnTab: true
                    Accessible.name: i18n("Variable type")
                }
                Controls.TextField {
                    Layout.fillWidth: true
                    text: value
                    placeholderText: i18n("Value")
                    onTextEdited: root.editor.variableModel.setProperty(index, "value", text)
                    activeFocusOnTab: true
                    Accessible.name: i18n("Variable value")
                }
                Controls.ToolButton {
                    text: i18n("Remove variable")
                    icon.name: "list-remove"
                    display: Controls.AbstractButton.IconOnly
                    onClicked: root.editor.variableModel.remove(index)
                    activeFocusOnTab: true
                    Accessible.name: text
                }
            }
        }

        Controls.Label {
            Layout.fillWidth: true
            visible: root.editor.variableModel.count === 0
            text: i18n("No variables. Use ${name} in action destinations.")
            color: AppTheme.textSecondary
            wrapMode: Text.WordWrap
            Accessible.name: text
        }

        Controls.Button {
            text: i18n("Add variable")
            icon.name: "list-add"
            onClicked: root.editor.variableModel.append({name: "", kind: "Text", value: ""})
            enabled: root.editor.hasUsableContext
            activeFocusOnTab: true
            Accessible.name: text
        }
    }
}
