pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

AutoSection {
    id: root

    required property var editor

    title: i18n("Saved automations")
    description: i18n("Open one to edit it, or run it from here.")

    Repeater {
        model: root.editor.savedList

        delegate: ColumnLayout {
            id: item

            required property int index
            required property var modelData

            readonly property bool requiresConsent: automationEngine.triggerRequiresConsent(item.modelData.trigger)
            readonly property bool authorized: item.modelData.consentGiven
                                               && item.modelData.consentRevisionAtGrant === item.modelData.consentRevision
            readonly property bool current: root.editor.savedId === item.modelData.id
            readonly property bool blocked: item.requiresConsent && !item.authorized

            Layout.fillWidth: true
            spacing: AppTheme.tightSpacing * 1.5

            Rectangle {
                visible: item.index > 0
                Layout.fillWidth: true
                Layout.bottomMargin: AppTheme.tightSpacing
                implicitHeight: 1
                color: AppTheme.border
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: AppTheme.spacing

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 3

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: AppTheme.tightSpacing * 1.5

                        Controls.Label {
                            Layout.fillWidth: true
                            text: item.modelData.name
                            color: AppTheme.textPrimary
                            font.pixelSize: AppTheme.captionFontSize * 1.05
                            font.weight: Font.DemiBold
                            elide: Text.ElideRight
                        }

                        Controls.Label {
                            visible: item.current
                            text: i18n("Editing")
                            color: AppTheme.accent
                            font.pixelSize: AppTheme.captionFontSize * 0.92
                            font.weight: Font.Medium
                        }
                    }

                    RowLayout {
                        spacing: AppTheme.spacing

                        Controls.Label {
                            text: root.editor.triggerTypes[root.editor.indexOfTrigger(item.modelData.trigger)]
                            color: AppTheme.textSecondary
                            font.pixelSize: AppTheme.captionFontSize * 0.95
                        }

                        AutoPill {
                            visible: !item.modelData.enabled || item.requiresConsent
                            dot: true
                            tone: !item.modelData.enabled ? "neutral" : (item.authorized ? "positive" : "warning")
                            text: !item.modelData.enabled ? i18n("Disabled")
                                                           : (item.authorized ? i18n("Authorized") : i18n("Needs authorization"))

                            Controls.ToolTip.visible: pillHover.hovered
                            Controls.ToolTip.text: i18n("Consent review: %1 (authorized in revision %2).",
                                                         item.modelData.consentRevision, item.modelData.consentRevisionAtGrant)

                            HoverHandler { id: pillHover }
                        }
                    }
                }

                AutoButton {
                    kind: "ghost"
                    text: i18n("Edit")
                    iconName: "document-edit"
                    onClicked: root.editor.loadSaved(item.modelData)
                }

                AutoButton {
                    text: i18n("Run")
                    iconName: "media-playback-start"
                    enabled: item.modelData.enabled && !automationEngine.running && !item.blocked
                    onClicked: root.editor.lastRunId = automationEngine.runSaved(
                                   root.editor.selectedWorkspaceId(), item.modelData.id, item.authorized)
                }
            }

            Controls.Label {
                visible: item.blocked && item.modelData.enabled
                Layout.fillWidth: true
                text: i18n("Open it, authorize the trigger and save to run it.")
                color: AppTheme.warning
                font.pixelSize: AppTheme.captionFontSize * 0.95
                wrapMode: Text.WordWrap
            }
        }
    }

    Controls.Label {
        visible: root.editor.savedList.length === 0
        Layout.fillWidth: true
        text: i18n("No automations saved in this context yet.")
        color: AppTheme.textSecondary
        font.pixelSize: AppTheme.captionFontSize
        wrapMode: Text.WordWrap
    }
}
