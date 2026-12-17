import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

// Replaces AutomationIdentificationSection. The automation reads back as a sentence,
// so what it will do is visible before anything is saved or authorized.
ColumnLayout {
    id: root

    required property var editor

    readonly property string monoFamily: Kirigami.Theme.fixedWidthFont.family
    readonly property string chipBackground: "" + Qt.tint(AppTheme.surface, Qt.alpha(AppTheme.textPrimary, 0.10))
    readonly property string sentence: root.buildSentence()
    readonly property string plainSentence: root.sentence.replace(/<[^>]*>/g, "").replace(/&#8201;/g, "")
                                                         .replace(/&lt;/g, "<").replace(/&gt;/g, ">").replace(/&amp;/g, "&")
    readonly property bool hasSentence: {
        const rev = root.editor._rev
        return root.editor.actionModel.count > 0
    }
    readonly property real sentenceSize: !root.hasSentence ? AppTheme.fontSize * 1.2
                                         : root.plainSentence.length > 220 ? AppTheme.fontSize * 1.25
                                         : root.plainSentence.length > 120 ? AppTheme.titleFontSize * 0.78
                                                                           : AppTheme.titleFontSize

    function esc(text) {
        return String(text).replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;")
    }

    function squeeze(text, max) {
        const value = String(text)
        if (value.length <= max)
            return value
        const keep = Math.floor((max - 1) / 2)
        return value.slice(0, keep) + "\u2026" + value.slice(value.length - keep)
    }

    // Machine values (paths, ids, URLs) are set in the monospace face on a faint chip.
    function code(text) {
        return "<span style=\"font-family:'" + root.monoFamily + "'; background-color:" + root.chipBackground
               + ";\">&#8201;" + root.esc(root.squeeze(text, 42)) + "&#8201;</span>"
    }

    function durationText(ms) {
        if (ms < 1000)
            return i18n("%1 ms", ms)
        if (ms < 60000)
            return i18n("%1 s", Number((ms / 1000).toFixed(1)))
        return i18n("%1 min", Number((ms / 60000).toFixed(1)))
    }

    function intervalClause(ms) {
        if (ms === 60000)
            return i18n("Every minute")
        if (ms === 3600000)
            return i18n("Every hour")
        if (ms === 86400000)
            return i18n("Every day")
        if (ms % 3600000 === 0)
            return i18np("Every %1 hour", "Every %1 hours", ms / 3600000)
        return i18np("Every %1 minute", "Every %1 minutes", Math.round(ms / 60000))
    }

    function triggerClause() {
        const kind = root.editor.triggerValue()
        if (kind === "sessionStart")
            return i18n("When Linux Context starts")
        if (kind === "fileAppeared") {
            const path = root.editor.automationTriggerPath
            return path.length > 0 ? i18n("When a file appears at %1", root.code(path))
                                   : i18n("When a file appears")
        }
        if (kind === "timer")
            return root.intervalClause(root.editor.automationTriggerIntervalMs)
        return i18n("When you run it")
    }

    function actionClause(action) {
        const target = String(action.target)
        switch (action.type) {
        case "delay":
            return i18n("wait %1", root.durationText(action.delayMs))
        case "launch":
            return target.length > 0 ? i18n("launch %1", root.code(target)) : i18n("launch an application")
        case "openUrl":
            return target.length > 0 ? i18n("open %1", root.code(target)) : i18n("open a link")
        case "setDesktop":
            return target.length > 0 ? i18n("switch to desktop %1", root.code(target)) : i18n("switch desktop")
        }
        return ""
    }

    function buildSentence() {
        const rev = root.editor._rev    // re-run on any edit to the models
        const model = root.editor.actionModel
        const clauses = []
        let guarded = 0
        for (let index = 0; index < model.count; ++index) {
            const action = model.get(index)
            const clause = root.actionClause(action)
            if (clause.length > 0)
                clauses.push(clause)
            if (String(action.conditions).length > 0)
                guarded += 1
        }
        if (clauses.length === 0)
            return root.esc(i18n("Nothing happens yet. Add an action below to build the sequence."))
        let steps = clauses[0]
        for (let index = 1; index < clauses.length; ++index)
            steps = i18nc("joins two steps of an automation", "%1, then %2", steps, clauses[index])
        let text = i18nc("automation summary: when it runs, then what it does", "%1, %2.",
                         root.triggerClause(), steps)
        if (guarded > 0)
            text += " " + i18np("%1 action only runs when its conditions pass.",
                                "%1 actions only run when their conditions pass.", guarded)
        return text
    }

    spacing: AppTheme.spacing * 1.5

    RowLayout {
        Layout.fillWidth: true
        spacing: AppTheme.spacing

        RowLayout {
            visible: root.editor.contextMode
            spacing: AppTheme.tightSpacing * 1.5

            Kirigami.Icon {
                source: root.editor.workspaceIcon().length > 0 ? root.editor.workspaceIcon() : "folder"
                color: AppTheme.textSecondary
                Layout.preferredWidth: AppTheme.iconSizeSmall
                Layout.preferredHeight: AppTheme.iconSizeSmall
                Accessible.name: i18n("Context icon")
            }

            Controls.Label {
                text: root.editor.workspaceName().length > 0 ? root.editor.workspaceName() : i18n("Selected context")
                color: AppTheme.textSecondary
                font.pixelSize: AppTheme.captionFontSize
            }
        }

        AutoSelect {
            id: workspaceCombo
            visible: !root.editor.contextMode
            Layout.preferredWidth: AppTheme.fontSize * 12
            model: workspaceModel
            textRole: "name"
            valueRole: "workspaceId"
            enabled: root.editor.hasUsableContext
            onActivated: {
                root.editor.newSequence()
                root.editor.refreshSaved()
            }
            Accessible.name: i18n("Automation context")
        }

        Item { Layout.fillWidth: true }

        AutoButton {
            id: newButton

            property bool armed: false

            kind: newButton.armed ? "danger" : "ghost"
            iconName: newButton.armed ? "edit-delete" : "document-new"
            text: newButton.armed ? i18n("Discard changes?") : i18n("New sequence")
            onClicked: {
                if (root.editor.dirty && !newButton.armed) {
                    newButton.armed = true
                    armTimer.restart()
                    return
                }
                newButton.armed = false
                armTimer.stop()
                root.editor.newSequence()
            }

            Timer {
                id: armTimer
                interval: 3500
                onTriggered: newButton.armed = false
            }
        }
    }

    Controls.TextField {
        id: nameField
        Layout.fillWidth: true
        placeholderText: i18n("Sequence name")
        enabled: root.editor.hasUsableContext
        focus: true
        activeFocusOnTab: true
        text: root.editor.automationName
        onTextEdited: root.editor.automationName = text
        Keys.onReturnPressed: root.editor.saveSequence()
        font.pixelSize: AppTheme.sectionFontSize
        font.weight: Font.DemiBold
        color: AppTheme.textPrimary
        placeholderTextColor: Qt.alpha(AppTheme.textSecondary, 0.7)
        selectionColor: Qt.alpha(AppTheme.accent, 0.35)
        selectedTextColor: AppTheme.textPrimary
        leftPadding: 0
        rightPadding: 0
        topPadding: 0
        bottomPadding: AppTheme.tightSpacing * 1.5
        Accessible.name: i18n("Sequence name")

        background: Item {
            Rectangle {
                width: parent.width
                height: nameField.activeFocus ? 2 : 1
                anchors.bottom: parent.bottom
                color: nameField.activeFocus ? AppTheme.accent : AppTheme.border
            }
        }
    }

    Controls.Label {
        Layout.fillWidth: true
        Layout.topMargin: AppTheme.spacing
        text: root.sentence
        textFormat: Text.RichText
        wrapMode: Text.Wrap
        lineHeight: 1.25
        lineHeightMode: Text.ProportionalHeight
        color: root.hasSentence ? AppTheme.textPrimary : AppTheme.textSecondary
        font.pixelSize: root.sentenceSize
        font.letterSpacing: -0.2
        Accessible.role: Accessible.StaticText
        Accessible.name: root.plainSentence
    }

    Controls.Label {
        visible: !root.editor.hasUsableContext
        Layout.fillWidth: true
        text: workspaceModel.totalCount === 0
              ? i18n("Create a context first to define automations.")
              : i18n("No context is visible. Clear the search or show archived in Contexts.")
        color: AppTheme.warning
        font.pixelSize: AppTheme.captionFontSize
        wrapMode: Text.WordWrap
        Accessible.name: text
    }

    Component.onCompleted: root.editor.workspaceComboItem = workspaceCombo
}
