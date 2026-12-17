pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

AutoSection {
    id: root

    required property var editor

    readonly property var kindLabels: [i18n("Text"), i18n("Number"), i18n("Path")]

    function duplicate(name, index) {
        const rev = root.editor._rev
        const model = root.editor.variableModel
        for (let position = 0; position < model.count; ++position) {
            if (position !== index && model.get(position).name === name)
                return true
        }
        return false
    }

    title: i18n("Variables")
    description: i18n("Named values for actions, conditions and trigger paths.")

    Repeater {
        model: root.editor.variableModel

        delegate: RowLayout {
            id: row

            required property int index
            required property string name
            required property string kind
            required property string value

            Layout.fillWidth: true
            spacing: AppTheme.spacing

            AutoField {
                Layout.fillWidth: true
                Layout.preferredWidth: AppTheme.fontSize * 9
                Layout.horizontalStretchFactor: 2
                mono: true
                placeholderText: i18n("Name")
                text: row.name
                invalid: row.name.length > 0 && (!/^[A-Za-z_][A-Za-z0-9_]*$/.test(row.name)
                                                 || root.duplicate(row.name, row.index))
                onTextEdited: root.editor.variableModel.setProperty(row.index, "name", text)
                Accessible.name: i18n("Variable name")
            }

            Controls.Label {
                text: "="
                color: AppTheme.textSecondary
                font.family: Kirigami.Theme.fixedWidthFont.family
                font.pixelSize: AppTheme.captionFontSize
            }

            AutoField {
                Layout.fillWidth: true
                Layout.preferredWidth: AppTheme.fontSize * 14
                Layout.horizontalStretchFactor: 3
                mono: true
                placeholderText: i18n("Value")
                text: row.value
                invalid: row.kind === "Number" && row.value.length > 0 && isNaN(Number(row.value))
                onTextEdited: root.editor.variableModel.setProperty(row.index, "value", text)
                Accessible.name: i18n("Variable value")
            }

            AutoSelect {
                Layout.preferredWidth: AppTheme.fontSize * 6.5
                model: root.kindLabels
                currentIndex: root.editor.indexOf(root.editor.variableKinds, row.kind)
                onActivated: (index) => root.editor.variableModel.setProperty(row.index, "kind", root.editor.variableKinds[index])
                Accessible.name: i18n("Variable type")
            }

            AutoButton {
                kind: "ghost"
                iconOnly: true
                iconName: "list-remove"
                text: i18n("Remove variable")
                onClicked: root.editor.variableModel.remove(row.index)
            }
        }
    }

    Controls.Label {
        visible: root.editor.variableModel.count === 0
        Layout.fillWidth: true
        text: i18n("No variables. Use ${name} in action destinations.")
        color: AppTheme.textSecondary
        font.pixelSize: AppTheme.captionFontSize
        wrapMode: Text.WordWrap
    }

    AutoButton {
        text: i18n("Add variable")
        iconName: "list-add"
        enabled: root.editor.hasUsableContext
        onClicked: root.editor.variableModel.append({name: "", kind: "Text", value: ""})
    }
}
