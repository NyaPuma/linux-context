pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

ColumnLayout {
    id: root

    required property var editor

    function statusLabel(status) {
        switch (status) {
        case "Completed": return i18n("Completed")
        case "Failed": return i18n("Failed")
        case "Refused": return i18n("Refused")
        case "Cancelled": return i18n("Cancelled")
        case "Running": return i18n("Running")
        }
        return status
    }

    function statusTone(status) {
        switch (status) {
        case "Completed": return "positive"
        case "Failed": return "negative"
        case "Refused": return "warning"
        case "Running": return "accent"
        }
        return "neutral"
    }

    function when(iso) {
        const date = new Date(iso)
        return isNaN(date.getTime()) ? iso : Qt.formatDateTime(date, Qt.locale().dateTimeFormat(Locale.ShortFormat))
    }

    spacing: 0

    AutoSection {
        Layout.fillWidth: true
        title: i18n("Registered triggers")
        description: i18n("Automatic triggers currently registered.")

        Repeater {
            model: automationTriggers.registeredTriggers

            delegate: RowLayout {
                id: registration

                required property var modelData

                readonly property bool active: registration.modelData.status === "active"
                readonly property string workspaceLabel: {
                    const info = workspaceModel.workspaceInfo(registration.modelData.workspaceId)
                    return info && info.name ? info.name : registration.modelData.workspaceId
                }

                Layout.fillWidth: true
                spacing: AppTheme.spacing

                Rectangle {
                    Layout.alignment: Qt.AlignTop
                    Layout.topMargin: 5
                    implicitWidth: 7
                    implicitHeight: 7
                    radius: 3.5
                    color: registration.active ? AppTheme.positive : AppTheme.warning
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 1

                    Controls.Label {
                        Layout.fillWidth: true
                        text: registration.modelData.name
                        color: AppTheme.textPrimary
                        font.pixelSize: AppTheme.captionFontSize * 1.05
                        font.weight: Font.Medium
                        elide: Text.ElideRight
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        text: registration.active ? registration.workspaceLabel
                                                  : registration.workspaceLabel + ": " + registration.modelData.status
                        color: registration.active ? AppTheme.textSecondary : AppTheme.warning
                        font.pixelSize: AppTheme.captionFontSize * 0.95
                        wrapMode: Text.WordWrap
                    }
                }
            }
        }

        Controls.Label {
            visible: automationTriggers.registeredTriggers.length === 0
            Layout.fillWidth: true
            text: i18n("No automatic trigger registered.")
            color: AppTheme.textSecondary
            font.pixelSize: AppTheme.captionFontSize
            wrapMode: Text.WordWrap
        }
    }

    AutoSection {
        Layout.fillWidth: true
        title: i18n("Execution history")
        description: i18n("Recent runs and their logs.")

        Repeater {
            model: automationEngine.runHistory

            delegate: ColumnLayout {
                id: run

                required property var modelData

                property bool open: false

                Layout.fillWidth: true
                spacing: AppTheme.tightSpacing * 1.5

                RowLayout {
                    Layout.fillWidth: true
                    spacing: AppTheme.spacing

                    AutoPill {
                        dot: true
                        tone: root.statusTone(run.modelData.status)
                        text: root.statusLabel(run.modelData.status)
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        text: root.when(run.modelData.startedAt)
                        color: AppTheme.textSecondary
                        font.pixelSize: AppTheme.captionFontSize * 0.95
                        elide: Text.ElideRight
                    }

                    AutoPill {
                        visible: run.modelData.isDraft
                        text: i18n("Draft run")
                    }

                    AutoButton {
                        kind: "ghost"
                        iconOnly: true
                        visible: run.modelData.log.length > 0
                        iconName: run.open ? "arrow-up" : "arrow-down"
                        text: run.open ? i18n("Hide log") : i18n("Show log")
                        onClicked: run.open = !run.open
                    }

                    AutoButton {
                        kind: "ghost"
                        iconOnly: true
                        text: i18n("Repeat")
                        iconName: "edit-undo"
                        enabled: run.modelData.repeatable && !automationEngine.running
                        onClicked: root.editor.repeatRun(run.modelData.id)
                        Accessible.name: i18n("Repeat run from %1", run.modelData.startedAt)
                    }
                }

                Rectangle {
                    visible: run.open && run.modelData.log.length > 0
                    Layout.fillWidth: true
                    implicitHeight: logText.implicitHeight + AppTheme.spacing * 2
                    radius: AppTheme.radius * 2
                    color: AppTheme.surfaceAlt
                    border.width: 1
                    border.color: AppTheme.border

                    Controls.Label {
                        id: logText
                        anchors.fill: parent
                        anchors.margins: AppTheme.spacing
                        text: run.modelData.log.join("\n")
                        wrapMode: Text.WrapAnywhere
                        color: AppTheme.textSecondary
                        font.family: Kirigami.Theme.fixedWidthFont.family
                        font.pixelSize: AppTheme.captionFontSize * 0.95
                    }
                }
            }
        }

        Controls.Label {
            visible: automationEngine.runHistory.length === 0
            Layout.fillWidth: true
            text: i18n("No runs recorded.")
            color: AppTheme.textSecondary
            font.pixelSize: AppTheme.captionFontSize
            wrapMode: Text.WordWrap
        }
    }
}
