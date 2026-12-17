pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

Kirigami.Page {
    id: editor
    title: i18n("Automations")
    padding: 0

    // ════════════════════════════════════════════════════════════════════════
    //  State and logic. Same contract as before: the Automation*Section files
    //  call into these properties and functions.
    // ════════════════════════════════════════════════════════════════════════

    property var actionTypes: [i18n("Delay"), i18n("Launch application"), i18n("Open URL"),
                               i18n("Desktop")]
    property var typeIds: ["delay", "launch", "openUrl", "setDesktop"]
    property var triggerTypes: [i18n("Manual"), i18n("Session start"),
                                i18n("File created"), i18n("Timer")]
    property var triggerIds: ["manual", "sessionStart", "fileAppeared", "timer"]
    property var variableKinds: ["Text", "Number", "Path"]
    property var conditionOps: ["Equals", "NotEquals", "IsSet", "IsUnset"]
    property var permissionNames: ["launch", "openUrl", "setDesktop"]
    // When set by the wrapper page, preselects this context; empty keeps the ComboBox.
    property string workspaceId: ""
    readonly property bool hasUsableContext: editor.contextMode
                                             ? workspaceModel.containsWorkspace(editor.workspaceId)
                                             : workspaceModel.count > 0

    property string draftId: ""
    property string savedId: ""
    property string lastRunId: ""
    property string statusMessage: ""
    property var grantedPermissions: []
    property var previewLines: []
    property var savedList: []

    property string automationName: ""
    property string automationTriggerPath: ""
    property int automationTriggerIntervalMs: 60000
    property bool automationConsentChecked: false
    property int automationTriggerIndex: 0

    readonly property bool contextMode: editor.workspaceId.length > 0
    property int _modelRev: 0

    Connections {
        target: workspaceModel
        function onDataChanged() { editor._modelRev += 1 }
        function onRowsRemoved() { editor._modelRev += 1 }
        function onRowsInserted() { editor._modelRev += 1 }
        function onModelReset() { editor._modelRev += 1 }
    }

    function workspaceName() {
        const _rev = editor._modelRev
        const id = editor.workspaceId
        if (id.length === 0)
            return ""
        return String(workspaceModel.workspaceInfo(id).name || "")
    }

    function workspaceIcon() {
        const _rev = editor._modelRev
        const id = editor.workspaceId
        if (id.length === 0)
            return ""
        return String(workspaceModel.workspaceInfo(id).iconName || "")
    }

    function selectedWorkspaceId() {
        if (editor.contextMode)
            return editor.workspaceId
        return editor.workspaceComboItem && editor.workspaceComboItem.currentValue !== undefined
                ? String(editor.workspaceComboItem.currentValue) : ""
    }

    property var workspaceComboItem: null

    function selectWorkspace() {
        if (!editor.contextMode)
            return
        if (!editor.workspaceComboItem)
            return
        const index = editor.workspaceComboItem.indexOfValue(editor.workspaceId)
        if (index >= 0)
            editor.workspaceComboItem.currentIndex = index
    }

    function triggerValue() {
        return editor.triggerIds[editor.automationTriggerIndex]
    }

    function indexOfTrigger(id) {
        const value = String(id === undefined ? "" : id).toLowerCase()
        for (let index = 0; index < editor.triggerIds.length; ++index) {
            if (editor.triggerIds[index].toLowerCase() === value) {
                return index
            }
        }
        return 0
    }

    function indexOf(list, value) {
        for (let index = 0; index < list.length; ++index) {
            if (list[index] === value) {
                return index
            }
        }
        return 0
    }

    function newSequence() {
        editor._quiet = true
        try {
            editor.savedId = ""
            editor.draftId = automationEngine.createId()
            editor.lastRunId = ""
            editor.statusMessage = ""
            editor.grantedPermissions = []
            editor.automationName = ""
            editor.automationTriggerPath = ""
            editor.automationTriggerIntervalMs = 60000
            editor.automationConsentChecked = false
            editor.automationTriggerIndex = 0
            editor.previewLines = []
            editor.savedConsent = false
            actionModel.clear()
            variableModel.clear()
            conditionModel.clear()
            automationEngine.clearError()
        } finally {
            editor._quiet = false
            editor.dirty = false
        }
    }

    // ListModel stores nested lists as QQmlListModel: identifiers and permissions
    // travel as comma-separated text to keep the encoding in 6 fields.
    function splitIds(value) {
        return typeof value === "string" && value.length > 0 ? value.split(",") : []
    }

    function hasId(value, id) {
        return splitIds(value).indexOf(id) >= 0
    }

    function toggleId(value, id, enabled) {
        const values = splitIds(value)
        const at = values.indexOf(id)
        if (enabled && at < 0) {
            values.push(id)
        } else if (!enabled && at >= 0) {
            values.splice(at, 1)
        }
        return values.join(",")
    }

    function encodedActions() {
        const result = []
        for (let index = 0; index < actionModel.count; ++index) {
            const item = actionModel.get(index)
            result.push([item.type, item.target, String(item.delayMs), item.conditions,
                         item.requiredPermissions, item.confirmBeforeRun ? "1" : "0"].join("|"))
        }
        return result
    }

    function buildDraft() {
        const variables = []
        for (let index = 0; index < variableModel.count; ++index) {
            const item = variableModel.get(index)
            variables.push({name: item.name, kind: item.kind, value: item.value})
        }
        const conditions = []
        for (let index = 0; index < conditionModel.count; ++index) {
            const item = conditionModel.get(index)
            conditions.push({id: item.conditionId, variableName: item.variableName,
                             op: item.op, value: item.value})
        }
        return {
            name: editor.automationName,
            trigger: editor.triggerValue(),
            triggerPath: editor.automationTriggerPath,
            triggerIntervalMs: editor.automationTriggerIntervalMs,
            consentGiven: editor.automationConsentChecked,
            variables: variables,
            conditions: conditions,
            grantedPermissions: editor.grantedPermissions
        }
    }

    function validateDraft() {
        return automationEngine.validateAutomationDraft(editor.buildDraft(), editor.encodedActions())
    }

    function refreshSaved() {
        editor.savedList = automationEngine.savedAutomations(editor.selectedWorkspaceId())
    }

    function saveSequence() {
        if (!editor.validateDraft()) {
            editor.statusMessage = ""
            return
        }
        const id = automationEngine.saveAutomationDraft(editor.selectedWorkspaceId(), editor.savedId,
                                                        editor.buildDraft(), editor.encodedActions())
        if (id.length > 0) {
            editor.savedId = id
            // The engine revokes consent on any configuration change: show the
            // saved state and require a second save to consent again.
            const consentOk = automationEngine.consentValid(editor.selectedWorkspaceId(), id)
            editor.automationConsentChecked = consentOk
            editor.savedConsent = consentOk
            editor.statusMessage = consentOk || !automationEngine.triggerRequiresConsent(editor.triggerValue())
                                   ? i18n("Automation saved.")
                                   : i18n("Configuration changed: consent revoked. Authorize and save again.")
            editor.refreshSaved()
            // Changing trigger/path/interval requires re-registering observers,
            // without re-triggering SessionStart for already consented automations.
            automationTriggers.registerTriggers(false)
            editor.dirty = false
        } else {
            editor.statusMessage = ""
        }
    }

    function loadSaved(row) {
        editor._quiet = true
        try {
            editor.savedId = row.id
            editor.draftId = automationEngine.createId()
            editor.statusMessage = i18n("Consent review: %1 (authorized in revision %2).",
                                        row.consentRevision, row.consentRevisionAtGrant)
            editor.automationName = row.name
            editor.automationTriggerIndex = editor.indexOfTrigger(row.trigger)
            editor.automationTriggerPath = row.triggerPath
            editor.automationTriggerIntervalMs = row.triggerIntervalMs > 0 ? row.triggerIntervalMs : 60000
            editor.automationConsentChecked = automationEngine.consentValid(editor.selectedWorkspaceId(), row.id)
            editor.savedConsent = editor.automationConsentChecked
            editor.grantedPermissions = row.grantedPermissions
            actionModel.clear()
            for (const action of row.actions) {
                actionModel.append({type: action.type, target: action.target, delayMs: action.delayMs,
                                    conditions: action.conditions.join(","),
                                    requiredPermissions: action.requiredPermissions.join(","),
                                    confirmBeforeRun: action.confirmBeforeRun})
            }
            variableModel.clear()
            for (const variable of row.variables) {
                variableModel.append({name: variable.name, kind: variable.kind, value: variable.value})
            }
            conditionModel.clear()
            for (const condition of row.conditions) {
                conditionModel.append({conditionId: condition.id, variableName: condition.variableName,
                                       op: condition.op, value: condition.value})
            }
        } finally {
            editor._quiet = false
            editor.dirty = false
        }
    }

    function setPermission(name, enabled) {
        const values = editor.grantedPermissions.slice()
        const at = values.indexOf(name)
        if (enabled && at < 0) {
            values.push(name)
        } else if (!enabled && at >= 0) {
            values.splice(at, 1)
        }
        editor.grantedPermissions = values
    }

    function repeatRun(runId) {
        editor.lastRunId = automationEngine.repeat(runId)
        editor.statusMessage = editor.lastRunId.length > 0 ? i18n("Rerun started.")
                                                           : ""
    }

    readonly property alias actionModel: _actionModel
    readonly property alias variableModel: _variableModel
    readonly property alias conditionModel: _conditionModel

    ListModel {
        id: _actionModel
    }

    ListModel {
        id: _variableModel
    }

    ListModel {
        id: _conditionModel
    }

    // ════════════════════════════════════════════════════════════════════════
    //  Additions used by the redesigned sections
    // ════════════════════════════════════════════════════════════════════════

    // True when the form differs from what was last saved or loaded.
    property bool dirty: false
    property bool _quiet: false
    // Consent as stored with the saved automation (not the checkbox in the form).
    property bool savedConsent: false
    // Bumped on every edit so bindings that read the ListModels re-run.
    property int _rev: 0

    readonly property bool hasSaved: editor.savedId.length > 0
    readonly property bool consentNeeded: automationEngine.triggerRequiresConsent(editor.triggerValue())
    readonly property bool canSave: editor.hasUsableContext
                                    && editor.automationName.trim().length > 0
                                    && editor.actionModel.count > 0
    readonly property string statusLine: {
        if (automationEngine.running) {
            const log = automationEngine.currentLog
            return log.length > 0 ? log[log.length - 1] : i18n("Running\u2026")
        }
        if (editor.statusMessage.length > 0)
            return editor.statusMessage
        if (!editor.canSave && editor.hasUsableContext)
            return i18n("Add a name and at least one action to save.")
        if (editor.dirty)
            return i18n("You have unsaved changes.")
        return editor.hasSaved ? i18n("All changes are saved.") : ""
    }

    property bool shortcutsEnabled: true
    property int activeSection: 0
    property int narrowTab: 0
    property int _scrollTarget: -1

    function _changed() {
        editor._rev += 1
        if (!editor._quiet) {
            editor.dirty = true
            // A message about the previous action is stale as soon as the form changes.
            if (editor.statusMessage.length > 0)
                editor.statusMessage = ""
        }
        previewTimer.restart()
    }

    onAutomationNameChanged: editor._changed()
    onAutomationTriggerPathChanged: editor._changed()
    onAutomationTriggerIntervalMsChanged: editor._changed()
    onAutomationConsentCheckedChanged: editor._changed()
    onAutomationTriggerIndexChanged: editor._changed()
    onGrantedPermissionsChanged: editor._changed()

    component ChangeWatcher: Connections {
        function onCountChanged() { editor._changed() }
        function onDataChanged() { editor._changed() }
        function onRowsMoved() { editor._changed() }
    }

    ChangeWatcher { target: _actionModel }
    ChangeWatcher { target: _variableModel }
    ChangeWatcher { target: _conditionModel }

    // The preview is live: it follows the form instead of waiting for a button.
    Timer {
        id: previewTimer
        interval: 120
        onTriggered: editor.refreshPreview()
    }

    function refreshPreview() {
        editor.previewLines = automationEngine.previewDraft(editor.encodedActions(), editor.triggerValue(),
                                                            editor.automationConsentChecked)
    }

    function runFromUi() {
        if (!editor.validateDraft()) {
            editor.statusMessage = ""
            return
        }
        if (editor.savedId.length > 0) {
            editor.lastRunId = automationEngine.runSaved(editor.selectedWorkspaceId(), editor.savedId,
                                                         editor.automationConsentChecked)
            return
        }
        editor.lastRunId = automationEngine.runDraft(editor.selectedWorkspaceId(), editor.automationName,
                                                     editor.triggerValue(), editor.encodedActions(),
                                                     editor.automationConsentChecked, editor.draftId)
    }

    function conditionOpLabel(op) {
        switch (op) {
        case "Equals": return i18n("equals")
        case "NotEquals": return i18n("doesn't equal")
        case "IsSet": return i18n("is set")
        case "IsUnset": return i18n("is empty")
        }
        return op
    }

    function conditionSummary(variableName, op, value) {
        const name = variableName.length > 0 ? variableName : i18n("(unnamed)")
        switch (op) {
        case "Equals": return i18n("%1 equals %2", name, value)
        case "NotEquals": return i18n("%1 doesn't equal %2", name, value)
        case "IsSet": return i18n("%1 is set", name)
        case "IsUnset": return i18n("%1 is empty", name)
        }
        return name
    }

    // Actions reference conditions by id: dangling ids would make the save fail.
    function missingConditionIds(value) {
        const _rev = editor._rev
        const known = []
        for (let index = 0; index < _conditionModel.count; ++index)
            known.push(_conditionModel.get(index).conditionId)
        return splitIds(value).filter(id => known.indexOf(id) < 0)
    }

    function removeConditionAt(index) {
        const id = _conditionModel.get(index).conditionId
        for (let position = 0; position < _actionModel.count; ++position) {
            const item = _actionModel.get(position)
            if (hasId(item.conditions, id))
                _actionModel.setProperty(position, "conditions", toggleId(item.conditions, id, false))
        }
        _conditionModel.remove(index)
    }

    function permissionInfo(name) {
        switch (name) {
        case "launch":
            return { title: i18n("Launch applications"), detail: i18n("Start programs from their .desktop entries.") }
        case "openUrl":
            return { title: i18n("Open links and files"), detail: i18n("Open web addresses, mail links and local files.") }
        case "setDesktop":
            return { title: i18n("Switch virtual desktop"), detail: i18n("Change the active virtual desktop.") }
        }
        return { title: name, detail: "" }
    }

    function permissionLabel(name) {
        switch (name) {
        case "launch": return i18n("Launch")
        case "openUrl": return i18n("Open URL")
        case "setDesktop": return i18n("Desktop")
        }
        return name
    }

    function permissionUsage(name) {
        const _rev = editor._rev
        let count = 0
        for (let index = 0; index < _actionModel.count; ++index) {
            if (hasId(_actionModel.get(index).requiredPermissions, name))
                count += 1
        }
        return count
    }

    // ── Section navigation ──────────────────────────────────────────────────

    readonly property var stripModel: {
        const items = [
            { icon: "view-time-schedule", label: i18n("Trigger") },
            { icon: "system-run", label: i18n("Actions") },
            { icon: "code-variable", label: i18n("Variables") },
            { icon: "view-filter", label: i18n("Conditions") },
            { icon: "security-high", label: i18n("Permissions") }
        ]
        if (!shell.wide)
            items.push({ icon: "view-preview", label: i18n("Review") })
        return items
    }

    function animateScrollTo(target) {
        const limit = Math.max(0, mainFlick.contentHeight - mainFlick.height)
        scrollAnim.stop()
        scrollAnim.from = mainFlick.contentY
        scrollAnim.to = Math.max(0, Math.min(limit, target))
        scrollAnim.start()
    }

    function scrollToSection(index) {
        const card = sectionsColumn.children[index]
        if (!card)
            return
        editor._scrollTarget = index
        editor.activeSection = index
        editor.animateScrollTo(card.mapToItem(mainFlick.contentItem, 0, 0).y - AppTheme.spacing * 2)
    }

    function openStripItem(index) {
        if (index >= sectionsColumn.children.length) {
            editor.narrowTab = 1
            return
        }
        if (editor.narrowTab !== 0) {
            editor.narrowTab = 0
            Qt.callLater(() => editor.scrollToSection(index))
        } else {
            editor.scrollToSection(index)
        }
    }

    function updateActiveSection() {
        if (editor._scrollTarget >= 0)
            return
        const cards = sectionsColumn.children
        if (cards.length === 0)
            return
        const probe = mainFlick.contentY + Math.min(mainFlick.height * 0.3, 220)
        let current = 0
        for (let index = 0; index < cards.length; ++index) {
            if (cards[index].mapToItem(mainFlick.contentItem, 0, 0).y <= probe)
                current = index
        }
        if (mainFlick.contentHeight > mainFlick.height && mainFlick.atYEnd)
            current = cards.length - 1
        editor.activeSection = current
    }

    // Keyboard users tabbing into a field that is off screen get it scrolled into view.
    function revealFocus() {
        const item = editor.Window.window ? editor.Window.window.activeFocusItem : null
        if (!item || !mainScroll.visible)
            return
        let inside = false
        for (let parent = item; parent; parent = parent.parent) {
            if (parent === mainFlick.contentItem) {
                inside = true
                break
            }
        }
        if (!inside)
            return
        const top = item.mapToItem(mainFlick.contentItem, 0, 0).y
        const bottom = top + item.height
        const margin = AppTheme.spacing * 3
        if (top - margin < mainFlick.contentY)
            editor.animateScrollTo(top - margin)
        else if (bottom + margin > mainFlick.contentY + mainFlick.height)
            editor.animateScrollTo(bottom + margin - mainFlick.height)
    }

    Connections {
        target: editor.Window.window
        function onActiveFocusItemChanged() { editor.revealFocus() }
    }

    Shortcut {
        id: saveShortcut
        sequences: [StandardKey.Save]
        enabled: editor.shortcutsEnabled && editor.visible && editor.canSave
        onActivated: editor.saveSequence()
    }

    NumberAnimation {
        id: scrollAnim
        target: mainFlick
        property: "contentY"
        duration: Kirigami.Units.longDuration * 1.5
        easing.type: Easing.OutCubic
        onFinished: editor._scrollTarget = -1
    }

    // Draft, saved, authorized: the life of an automation that may run on its own.
    component LifecycleTracker: RowLayout {
        id: tracker

        property bool compact: false

        readonly property var stops: {
            const list = [
                { label: i18n("Draft"), reached: true },
                { label: i18n("Saved"), reached: editor.hasSaved }
            ]
            if (editor.consentNeeded) {
                list.push({ label: i18n("Authorized"), reached: editor.hasSaved && editor.savedConsent })
            }
            return list
        }
        readonly property int stage: {
            let last = 0
            for (let index = 0; index < tracker.stops.length; ++index) {
                if (tracker.stops[index].reached)
                    last = index
            }
            return last
        }

        spacing: AppTheme.tightSpacing * 1.5

        Accessible.role: Accessible.Grouping
        Accessible.name: i18n("Progress: %1", tracker.stops[tracker.stage].label)

        Repeater {
            model: tracker.stops

            delegate: RowLayout {
                id: stop

                required property int index
                required property var modelData

                visible: !tracker.compact || stop.index === tracker.stage
                spacing: AppTheme.tightSpacing * 1.5

                Rectangle {
                    visible: !tracker.compact && stop.index > 0
                    Layout.preferredWidth: AppTheme.spacing * 2.5
                    implicitHeight: 1
                    color: stop.modelData.reached ? AppTheme.accent : AppTheme.border
                }

                Rectangle {
                    implicitWidth: 9
                    implicitHeight: 9
                    radius: 4.5
                    color: stop.modelData.reached ? AppTheme.accent : "transparent"
                    border.width: 1.5
                    border.color: stop.modelData.reached ? AppTheme.accent : AppTheme.textSecondary
                }

                Controls.Label {
                    text: stop.modelData.label
                    color: stop.index === tracker.stage ? AppTheme.textPrimary : AppTheme.textSecondary
                    font.pixelSize: AppTheme.captionFontSize
                    font.weight: stop.index === tracker.stage ? Font.DemiBold : Font.Normal
                }
            }
        }
    }

    // ════════════════════════════════════════════════════════════════════════
    //  Layout
    // ════════════════════════════════════════════════════════════════════════

    Item {
        id: shell
        anchors.fill: parent

        readonly property bool wide: width >= 940
        readonly property real railWidth: wide ? Math.round(Math.min(Math.max(width * 0.32, 320), 420)) : 0
        readonly property real mainWidth: width - railWidth
        readonly property real inset: AppTheme.spacing * (wide ? 4 : 2)
        readonly property real railInset: AppTheme.spacing * (wide ? 2.5 : 2)
        readonly property real columnMax: 780

        // ── Section index ──
        Item {
            id: topBar
            width: shell.mainWidth
            height: Math.round(AppTheme.fontSize * 2.7)
            z: 5

            AutoStrip {
                x: shell.inset - AppTheme.spacing * 1.25
                width: parent.width - x - shell.inset
                height: parent.height
                clip: true
                compact: shell.width < 700
                model: editor.stripModel
                currentIndex: !shell.wide && editor.narrowTab === 1 ? sectionsColumn.children.length
                                                                     : editor.activeSection
                onActivated: (index) => editor.openStripItem(index)
            }

            Rectangle {
                anchors.bottom: parent.bottom
                width: parent.width
                height: 1
                color: AppTheme.border
            }
        }

        // ── Build ──
        Controls.ScrollView {
            id: mainScroll
            y: topBar.height
            width: shell.mainWidth
            height: bottomBar.y - topBar.height
            visible: shell.wide || editor.narrowTab === 0
            clip: true
            Controls.ScrollBar.horizontal.policy: Controls.ScrollBar.AlwaysOff

            Flickable {
                id: mainFlick
                boundsBehavior: Flickable.StopAtBounds
                contentWidth: width
                contentHeight: mainColumn.y + mainColumn.implicitHeight + AppTheme.spacing * 3
                onContentYChanged: editor.updateActiveSection()
                onContentHeightChanged: editor.updateActiveSection()
                onMovementStarted: scrollAnim.stop()

                ColumnLayout {
                    id: mainColumn
                    y: AppTheme.spacing * 3
                    width: Math.min(mainFlick.width - shell.inset * 2, shell.columnMax)
                    x: Math.round((mainFlick.width - width) / 2)
                    spacing: 0

                    AutomationHero {
                        Layout.fillWidth: true
                        editor: editor
                    }

                    ColumnLayout {
                        id: sectionsColumn
                        Layout.fillWidth: true
                        Layout.topMargin: AppTheme.spacing * 2
                        spacing: 0

                        AutomationTriggersSection { Layout.fillWidth: true; editor: editor }
                        AutomationSequenceSection { Layout.fillWidth: true; editor: editor }
                        AutomationVariablesSection { Layout.fillWidth: true; editor: editor }
                        AutomationConditionsSection { Layout.fillWidth: true; editor: editor }
                        AutomationPermissionsSection { Layout.fillWidth: true; editor: editor }
                    }
                }
            }
        }

        // ── Review (inspector on wide windows, second tab on narrow ones) ──
        Rectangle {
            visible: shell.wide
            x: shell.mainWidth
            width: shell.railWidth
            height: shell.height
            color: Qt.tint(AppTheme.surface, Qt.alpha(AppTheme.textPrimary, 0.03))

            Rectangle {
                width: 1
                height: parent.height
                color: AppTheme.border
            }
        }

        Controls.ScrollView {
            id: railScroll
            visible: shell.wide || editor.narrowTab === 1
            x: shell.wide ? shell.mainWidth : 0
            y: shell.wide ? 0 : topBar.height
            width: shell.wide ? shell.railWidth : shell.width
            height: shell.wide ? shell.height : bottomBar.y - topBar.height
            clip: true
            Controls.ScrollBar.horizontal.policy: Controls.ScrollBar.AlwaysOff

            Flickable {
                id: railFlick
                boundsBehavior: Flickable.StopAtBounds
                contentWidth: width
                contentHeight: railColumn.y + railColumn.implicitHeight + AppTheme.spacing * 3

                ColumnLayout {
                    id: railColumn
                    y: AppTheme.spacing * 3
                    x: shell.wide ? shell.railInset : Math.round((railFlick.width - width) / 2)
                    width: shell.wide ? railFlick.width - shell.railInset * 2
                                      : Math.min(railFlick.width - shell.inset * 2, shell.columnMax)
                    spacing: 0

                    AutomationPreviewSection { Layout.fillWidth: true; first: true; editor: editor }
                    AutomationSavedSection { Layout.fillWidth: true; editor: editor }
                    AutomationHistorySection { Layout.fillWidth: true; editor: editor }
                }
            }
        }

        // ── Actions and status ──
        Item {
            id: bottomBar
            width: shell.mainWidth
            height: barColumn.implicitHeight
            y: shell.height - height
            z: 5

            ColumnLayout {
                id: barColumn
                width: parent.width
                spacing: 0

                Rectangle {
                    visible: automationEngine.saveError.length > 0
                    Layout.fillWidth: true
                    implicitHeight: errorRow.implicitHeight + AppTheme.spacing * 2
                    color: Qt.tint(AppTheme.surface, Qt.alpha(AppTheme.negative, 0.12))

                    RowLayout {
                        id: errorRow
                        anchors.fill: parent
                        anchors.leftMargin: shell.inset
                        anchors.rightMargin: shell.inset - AppTheme.spacing
                        anchors.topMargin: AppTheme.spacing
                        anchors.bottomMargin: AppTheme.spacing
                        spacing: AppTheme.spacing

                        Kirigami.Icon {
                            source: "dialog-error"
                            color: AppTheme.negative
                            isMask: true
                            Layout.alignment: Qt.AlignTop
                            Layout.preferredWidth: AppTheme.iconSizeSmall
                            Layout.preferredHeight: AppTheme.iconSizeSmall
                        }

                        Controls.Label {
                            Layout.fillWidth: true
                            text: automationEngine.saveError
                            color: AppTheme.negative
                            font.pixelSize: AppTheme.captionFontSize
                            wrapMode: Text.WordWrap
                            Accessible.role: Accessible.AlertMessage
                        }

                        AutoButton {
                            kind: "ghost"
                            iconOnly: true
                            iconName: "window-close"
                            text: i18n("Dismiss")
                            onClicked: automationEngine.clearError()
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 1
                    color: AppTheme.border
                }

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: barRow.implicitHeight + AppTheme.spacing * 2.5
                    color: AppTheme.surface

                    RowLayout {
                        id: barRow
                        anchors.fill: parent
                        anchors.leftMargin: shell.inset
                        anchors.rightMargin: shell.inset
                        anchors.topMargin: AppTheme.spacing * 1.25
                        anchors.bottomMargin: AppTheme.spacing * 1.25
                        spacing: AppTheme.spacing * 1.5

                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            spacing: 3

                            LifecycleTracker {
                                compact: shell.width < 700
                            }

                            Controls.Label {
                                visible: text.length > 0
                                Layout.fillWidth: true
                                text: editor.statusLine
                                color: editor.dirty && !automationEngine.running ? AppTheme.warning : AppTheme.textSecondary
                                font.pixelSize: AppTheme.captionFontSize * 0.95
                                elide: Text.ElideRight
                                Accessible.role: Accessible.StatusBar
                            }
                        }

                        AutoButton {
                            visible: automationEngine.running && editor.lastRunId.length > 0
                            text: i18n("Stop run")
                            iconName: "media-playback-stop"
                            onClicked: automationEngine.cancelRun(editor.lastRunId)
                        }

                        AutoButton {
                            text: editor.savedId.length > 0 ? i18n("Run saved") : i18n("Run sequence")
                            iconName: "media-playback-start"
                            busy: automationEngine.running
                            enabled: editor.hasUsableContext && !automationEngine.running
                            hint: editor.hasSaved && editor.dirty ? i18n("Runs the last saved version, not your unsaved edits.") : ""
                            onClicked: editor.runFromUi()
                        }

                        AutoButton {
                            kind: "primary"
                            text: i18n("Save changes")
                            iconName: "document-save"
                            enabled: editor.canSave
                            hint: saveShortcut.nativeText
                            onClicked: editor.saveSequence()
                        }
                    }
                }
            }
        }
    }

    onWorkspaceIdChanged: editor.selectWorkspace()

    Component.onCompleted: {
        editor.selectWorkspace()
        editor.newSequence()
        editor.refreshSaved()
        editor.refreshPreview()
        // Sections may initialise bindings while loading; start from a clean slate.
        Qt.callLater(() => { editor.dirty = false })
    }
}
