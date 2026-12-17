import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

AutoSection {
    id: root

    required property var editor

    readonly property string trigger: root.editor.triggerValue()
    readonly property bool needsConsent: automationEngine.triggerRequiresConsent(root.trigger)
    readonly property var triggerIcons: ["media-playback-start", "system-switch-user", "document-new", "appointment-recurring"]
    readonly property var presetMinutes: [1, 5, 15, 60, 360, 1440]
    readonly property var presetLabels: root.presetMinutes.map(function (minutes) {
        return minutes >= 60 ? i18n("%1 h", minutes / 60) : i18n("%1 min", minutes)
    })
    readonly property string explanation: {
        switch (root.trigger) {
        case "sessionStart":
            return i18n("Runs when Linux Context starts.")
        case "fileAppeared":
            return i18n("Runs when a file shows up at this path. Use ${name} to build the path from a variable.")
        case "timer":
            return i18n("Runs on a schedule, from every minute to once a day.")
        }
        return i18n("Runs when you press Run.")
    }

    title: i18n("Trigger and consent")
    description: i18n("What starts this automation, and whether it may start on its own.")

    AutoChoice {
        Layout.fillWidth: true
        model: root.editor.triggerTypes
        icons: root.triggerIcons
        currentIndex: root.editor.automationTriggerIndex
        onActivated: (index) => root.editor.automationTriggerIndex = index
    }

    Controls.Label {
        Layout.fillWidth: true
        text: root.explanation
        color: AppTheme.textSecondary
        font.pixelSize: AppTheme.captionFontSize
        wrapMode: Text.WordWrap
    }

    ColumnLayout {
        visible: root.trigger === "fileAppeared"
        Layout.fillWidth: true
        spacing: AppTheme.tightSpacing

        Controls.Label {
            text: i18n("File path")
            color: AppTheme.textPrimary
            font.pixelSize: AppTheme.captionFontSize
            font.weight: Font.Medium
        }

        AutoField {
            Layout.fillWidth: true
            mono: true
            placeholderText: i18n("/path/to/file")
            text: root.editor.automationTriggerPath
            onTextEdited: root.editor.automationTriggerPath = text
            Accessible.name: i18n("Trigger file path")
        }
    }

    ColumnLayout {
        visible: root.trigger === "timer"
        Layout.fillWidth: true
        spacing: AppTheme.spacing

        Controls.Label {
            text: i18n("Run every")
            color: AppTheme.textPrimary
            font.pixelSize: AppTheme.captionFontSize
            font.weight: Font.Medium
        }

        AutoNumber {
            value: root.minutes
            from: 1
            to: 1440
            step: 1
            suffix: i18n("minutes")
            accessibleName: i18n("Timer interval in minutes")
            onValueModified: (minutes) => root.editor.automationTriggerIntervalMs = minutes * 60000
        }

        AutoChoice {
            Layout.fillWidth: true
            model: root.presetLabels
            currentIndex: root.presetMinutes.indexOf(root.editor.automationTriggerIntervalMs / 60000)
            onActivated: (index) => root.editor.automationTriggerIntervalMs = root.presetMinutes[index] * 60000
        }
    }

    AutoToggle {
        visible: root.needsConsent
        Layout.fillWidth: true
        text: i18n("Authorize this trigger")
        description: i18n("Lets this automation run on its own. Changing the trigger, actions, variables, conditions or permissions asks you to authorize it again.")
        on: root.editor.automationConsentChecked
        onUserToggled: (value) => root.editor.automationConsentChecked = value
    }

    Controls.Label {
        visible: !root.needsConsent
        Layout.fillWidth: true
        text: i18n("This trigger does not require additional consent.")
        color: AppTheme.textSecondary
        font.pixelSize: AppTheme.captionFontSize
        wrapMode: Text.WordWrap
    }

    readonly property int minutes: Math.round(root.editor.automationTriggerIntervalMs / 60000)
}
