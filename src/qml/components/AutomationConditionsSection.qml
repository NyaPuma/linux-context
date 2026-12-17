pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

AutoSection {
    id: root

    required property var editor

    readonly property var opLabels: root.editor.conditionOps.map(function (op) {
        return root.editor.conditionOpLabel(op)
    })

    title: i18n("Conditions")
    description: i18n("Rules you can attach to individual actions. Pick them in the action list.")

    Repeater {
        model: root.editor.conditionModel

        delegate: RowLayout {
            id: row

            required property int index
            required property string conditionId
            required property string variableName
            required property string op
            required property string value

            Layout.fillWidth: true
            spacing: AppTheme.spacing

            AutoField {
                Layout.fillWidth: true
                Layout.preferredWidth: AppTheme.fontSize * 11
                Layout.horizontalStretchFactor: 1
                mono: true
                placeholderText: i18n("Variable")
                text: row.variableName
                onTextEdited: root.editor.conditionModel.setProperty(row.index, "variableName", text)
                Accessible.name: i18n("Condition variable")
            }

            AutoSelect {
                Layout.preferredWidth: AppTheme.fontSize * 8.5
                model: root.opLabels
                currentIndex: root.editor.indexOf(root.editor.conditionOps, row.op)
                onActivated: (index) => root.editor.conditionModel.setProperty(row.index, "op", root.editor.conditionOps[index])
                Accessible.name: i18n("Condition operation")
            }

            AutoField {
                visible: row.op === "Equals" || row.op === "NotEquals"
                Layout.fillWidth: true
                Layout.preferredWidth: AppTheme.fontSize * 11
                Layout.horizontalStretchFactor: 1
                mono: true
                placeholderText: i18n("Value")
                text: row.value
                onTextEdited: root.editor.conditionModel.setProperty(row.index, "value", text)
                Accessible.name: i18n("Condition value")
            }

            Item {
                visible: !(row.op === "Equals" || row.op === "NotEquals")
                Layout.fillWidth: true
                Layout.preferredWidth: AppTheme.fontSize * 11
                Layout.horizontalStretchFactor: 1
            }

            AutoButton {
                kind: "ghost"
                iconOnly: true
                iconName: "list-remove"
                text: i18n("Remove condition")
                onClicked: root.editor.removeConditionAt(row.index)
            }
        }
    }

    Controls.Label {
        visible: root.editor.conditionModel.count === 0
        Layout.fillWidth: true
        text: i18n("No conditions: all actions are executed.")
        color: AppTheme.textSecondary
        font.pixelSize: AppTheme.captionFontSize
        wrapMode: Text.WordWrap
    }

    Controls.Label {
        Layout.fillWidth: true
        text: i18n("Besides your own variables you can check lc.lastRunStatus and lc.lastActionIndex.")
        color: AppTheme.textSecondary
        font.pixelSize: AppTheme.captionFontSize * 0.95
        wrapMode: Text.WordWrap
    }

    AutoButton {
        text: i18n("Add condition")
        iconName: "list-add"
        enabled: root.editor.hasUsableContext
        onClicked: root.editor.conditionModel.append({conditionId: automationEngine.createId(),
                                                      variableName: "", op: "Equals", value: ""})
    }
}
