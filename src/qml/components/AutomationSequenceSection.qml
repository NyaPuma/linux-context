pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

AutoSection {
    id: root

    required property var editor

    readonly property var typeIcons: ["chronometer", "application-x-executable", "insert-link", "preferences-desktop-virtual"]

    title: i18n("Action sequence")
    description: i18n("Actions run in order, top to bottom.")

    Repeater {
        model: root.editor.actionModel

        delegate: RowLayout {
            id: row

            required property int index
            required property string type
            required property string target
            required property int delayMs
            required property string conditions
            required property string requiredPermissions
            required property bool confirmBeforeRun

            readonly property bool last: row.index === root.editor.actionModel.count - 1
            readonly property var missing: root.editor.missingConditionIds(row.conditions)
            readonly property bool hasConditions: root.editor.conditionModel.count > 0 || row.missing.length > 0

            Layout.fillWidth: true
            Layout.bottomMargin: row.last ? 0 : AppTheme.spacing * 1.5
            spacing: AppTheme.spacing * 1.5

            // Step marker; the line joins it to the next step because order is the point here.
            Item {
                Layout.alignment: Qt.AlignTop
                Layout.fillHeight: true
                implicitWidth: marker.width

                Rectangle {
                    id: marker
                    width: Math.round(AppTheme.fontSize * 1.7)
                    height: width
                    radius: width / 2
                    color: "transparent"
                    border.width: 1
                    border.color: AppTheme.textSecondary

                    Controls.Label {
                        anchors.centerIn: parent
                        text: row.index + 1
                        color: AppTheme.textPrimary
                        font.family: Kirigami.Theme.fixedWidthFont.family
                        font.pixelSize: AppTheme.captionFontSize * 0.95
                    }
                }

                Rectangle {
                    visible: !row.last
                    x: Math.round(marker.width / 2)
                    y: marker.height + 3
                    width: 1
                    height: Math.max(0, parent.height - marker.height + AppTheme.spacing * 3.25 - 6)
                    color: AppTheme.border
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: AppTheme.spacing

                RowLayout {
                    Layout.fillWidth: true
                    spacing: AppTheme.tightSpacing

                    AutoChoice {
                        Layout.fillWidth: true
                        model: root.editor.actionTypes
                        icons: root.typeIcons
                        currentIndex: Math.max(0, root.editor.indexOf(root.editor.typeIds, row.type))
                        onActivated: (index) => {
                            const nextType = root.editor.typeIds[index]
                            root.editor.actionModel.setProperty(row.index, "type", nextType)
                            // A delay action cannot carry a target.
                            if (nextType === "delay")
                                root.editor.actionModel.setProperty(row.index, "target", "")
                        }
                    }

                    AutoButton {
                        kind: "ghost"
                        iconOnly: true
                        iconName: "go-up"
                        text: i18n("Move action up")
                        enabled: row.index > 0
                        onClicked: root.editor.actionModel.move(row.index, row.index - 1, 1)
                    }

                    AutoButton {
                        kind: "ghost"
                        iconOnly: true
                        iconName: "go-down"
                        text: i18n("Move action down")
                        enabled: !row.last
                        onClicked: root.editor.actionModel.move(row.index, row.index + 1, 1)
                    }

                    AutoButton {
                        kind: "ghost"
                        iconOnly: true
                        iconName: "list-remove"
                        text: i18n("Remove action")
                        onClicked: root.editor.actionModel.remove(row.index)
                    }
                }

                AutoField {
                    visible: row.type !== "delay"
                    Layout.fillWidth: true
                    mono: true
                    placeholderText: row.type === "launch" ? i18n("e.g. org.kde.dolphin.desktop")
                                     : row.type === "openUrl" ? i18n("e.g. https://kde.org")
                                                              : i18n("Desktop name or number")
                    text: row.target
                    onTextEdited: root.editor.actionModel.setProperty(row.index, "target", text)
                    Accessible.name: i18n("Action destination")
                }

                AutoNumber {
                    visible: row.type === "delay"
                    value: row.delayMs / 1000
                    from: 0
                    to: 300
                    step: 0.5
                    decimals: 1
                    suffix: i18n("seconds")
                    accessibleName: i18n("Delay in seconds")
                    onValueModified: (seconds) => root.editor.actionModel.setProperty(row.index, "delayMs", Math.round(seconds * 1000))
                }

                GridLayout {
                    Layout.fillWidth: true
                    columns: 2
                    columnSpacing: AppTheme.spacing * 1.5
                    rowSpacing: AppTheme.spacing

                    Controls.Label {
                        visible: row.hasConditions
                        Layout.alignment: Qt.AlignTop
                        Layout.topMargin: AppTheme.tightSpacing
                        text: i18n("Only run if")
                        color: AppTheme.textSecondary
                        font.pixelSize: AppTheme.captionFontSize
                    }

                    Flow {
                        visible: row.hasConditions
                        Layout.fillWidth: true
                        spacing: AppTheme.tightSpacing * 1.5

                        Repeater {
                            model: root.editor.conditionModel

                            delegate: AutoChip {
                                required property string conditionId
                                required property string variableName
                                required property string op
                                required property string value

                                text: root.editor.conditionSummary(variableName, op, value)
                                on: root.editor.hasId(row.conditions, conditionId)
                                onClicked: root.editor.actionModel.setProperty(
                                               row.index, "conditions",
                                               root.editor.toggleId(row.conditions, conditionId, !on))
                            }
                        }

                        Repeater {
                            model: row.missing

                            delegate: AutoChip {
                                required property string modelData

                                text: i18n("Missing condition")
                                tone: "warning"
                                on: true
                                hint: i18n("This condition no longer exists. Click to remove the reference.")
                                onClicked: root.editor.actionModel.setProperty(
                                               row.index, "conditions",
                                               root.editor.toggleId(row.conditions, modelData, false))
                            }
                        }
                    }

                    Controls.Label {
                        visible: row.type !== "delay" || row.requiredPermissions.length > 0
                        Layout.alignment: Qt.AlignTop
                        Layout.topMargin: AppTheme.tightSpacing
                        text: i18n("Required permissions")
                        color: AppTheme.textSecondary
                        font.pixelSize: AppTheme.captionFontSize
                    }

                    Flow {
                        visible: row.type !== "delay" || row.requiredPermissions.length > 0
                        Layout.fillWidth: true
                        spacing: AppTheme.tightSpacing * 1.5

                        Repeater {
                            model: root.editor.permissionNames

                            delegate: AutoChip {
                                required property string modelData

                                readonly property bool granted: root.editor.grantedPermissions.indexOf(modelData) >= 0

                                text: root.editor.permissionLabel(modelData)
                                on: root.editor.hasId(row.requiredPermissions, modelData)
                                tone: on && !granted ? "warning" : "accent"
                                hint: on && !granted ? i18n("Not granted yet. Turn it on under Granted permissions.") : ""
                                onClicked: root.editor.actionModel.setProperty(
                                               row.index, "requiredPermissions",
                                               root.editor.toggleId(row.requiredPermissions, modelData, !on))
                                Accessible.name: i18n("Require permission %1", modelData)
                            }
                        }
                    }
                }

                AutoToggle {
                    Layout.fillWidth: true
                    kind: "check"
                    text: i18n("Ask for confirmation before running")
                    on: row.confirmBeforeRun
                    onUserToggled: (value) => root.editor.actionModel.setProperty(row.index, "confirmBeforeRun", value)
                }

                RowLayout {
                    visible: row.type === "setDesktop"
                    Layout.fillWidth: true
                    spacing: AppTheme.tightSpacing * 1.5

                    Kirigami.Icon {
                        source: "dialog-warning"
                        color: AppTheme.warning
                        isMask: true
                        Layout.alignment: Qt.AlignTop
                        Layout.preferredWidth: AppTheme.iconSizeSmall
                        Layout.preferredHeight: AppTheme.iconSizeSmall
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        text: i18n("Warning: changing the desktop requires confirmation and modifies the environment.")
                        color: AppTheme.warning
                        font.pixelSize: AppTheme.captionFontSize
                        wrapMode: Text.WordWrap
                    }
                }
            }
        }
    }

    Controls.Label {
        visible: root.editor.actionModel.count === 0
        Layout.fillWidth: true
        text: i18n("No actions yet. Add a delay or an action to get started.")
        color: AppTheme.textSecondary
        font.pixelSize: AppTheme.captionFontSize
        wrapMode: Text.WordWrap
    }

    AutoButton {
        text: i18n("Add action")
        iconName: "list-add"
        enabled: root.editor.hasUsableContext
        onClicked: root.editor.actionModel.append({type: "delay", target: "", delayMs: 1000,
                                                   conditions: "", requiredPermissions: "",
                                                   confirmBeforeRun: false})
    }
}
