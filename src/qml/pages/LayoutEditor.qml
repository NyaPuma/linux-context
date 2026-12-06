import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

Kirigami.Page {
    id: editor
    title: i18n("Layout editor")

    property string workspaceId: ""
    signal closeRequested()
    property string notice: ""
    property bool loading: false

    function asArray(value) {
        if (Array.isArray(value)) {
            return value
        }
        return value && typeof value.length === "number" ? Array.prototype.slice.call(value) : []
    }

    function refreshCompatibility() {
        if (editor.workspaceId.length > 0
                && typeof activationService !== "undefined"
                && activationService.refreshProfileCompatibilities) {
            activationService.refreshProfileCompatibilities(editor.workspaceId)
        }
    }

    function load() {
        editor.loading = true
        editor.notice = ""
        workspaceModel.clearError()
        profileModel.clear()
        userRuleModel.clear()
        for (const row of workspaceModel.profiles(editor.workspaceId)) {
            profileModel.append({profileJson: JSON.stringify({
                                     id: row.id, name: row.name, outputKey: row.outputKey,
                                     outputSerial: row.outputSerial, width: row.width,
                                     height: row.height, scalePercent: row.scalePercent,
                                     isDefault: row.isDefault,
                                     rules: editor.asArray(row.rules),
                                     displays: editor.asArray(row.displays),
                                     displayCount: row.displayCount !== undefined ? row.displayCount : 0,
                                     legacy: row.legacy === true,
                                     identityByNameOnly: row.identityByNameOnly === true})})
        }
        for (const row of workspaceModel.userRules(editor.workspaceId)) {
            userRuleModel.append({ruleJson: JSON.stringify({
                                      id: row.id, desktopFileName: row.desktopFileName,
                                      resourceClass: row.resourceClass, windowRole: row.windowRole,
                                      normalizedTitle: row.normalizedTitle,
                                      outputName: row.outputName, enabled: row.enabled})})
        }
        editor.loading = false
        editor.refreshCompatibility()
    }

    function draftProfiles() {
        const drafts = []
        for (let index = 0; index < profileModel.count; ++index) {
            drafts.push(JSON.parse(profileModel.get(index).profileJson))
        }
        return drafts
    }

    function draftUserRules() {
        const drafts = []
        for (let index = 0; index < userRuleModel.count; ++index) {
            drafts.push(JSON.parse(userRuleModel.get(index).ruleJson))
        }
        return drafts
    }

    function validateDraft() {
        editor.notice = workspaceModel.validateLayoutDraft(editor.draftProfiles(),
                                                            editor.draftUserRules())
                        ? i18n("Draft is valid. Nothing was saved.") : ""
    }

    function saveDraft() {
        if (workspaceModel.saveLayoutDraft(editor.workspaceId, editor.draftProfiles(),
                                           editor.draftUserRules())) {
            editor.load()
            editor.notice = i18n("Layout saved.")
        } else {
            editor.notice = ""
        }
    }

    function changeUserRuleField(ruleIndex, key, value) {
        const rule = JSON.parse(userRuleModel.get(ruleIndex).ruleJson)
        rule[key] = value
        userRuleModel.setProperty(ruleIndex, "ruleJson", JSON.stringify(rule))
    }

    function profileAt(profileIndex) {
        return JSON.parse(profileModel.get(profileIndex).profileJson)
    }

    function changeProfileField(profileIndex, key, value) {
        const profile = editor.profileAt(profileIndex)
        profile[key] = value
        profileModel.setProperty(profileIndex, "profileJson", JSON.stringify(profile))
    }

    function ruleArray(profileIndex) {
        return editor.profileAt(profileIndex).rules
    }

    function setRules(profileIndex, rules) {
        const profile = editor.profileAt(profileIndex)
        profile.rules = rules
        profileModel.setProperty(profileIndex, "profileJson", JSON.stringify(profile))
    }

    function changeRuleField(profileIndex, ruleIndex, key, value, numeric) {
        const rules = editor.ruleArray(profileIndex)
        if (numeric) {
            rules[ruleIndex][key] = Number(value)
        } else {
            rules[ruleIndex].selector[key] = value
        }
        editor.setRules(profileIndex, rules)
    }

    function addRule(profileIndex) {
        const rules = editor.ruleArray(profileIndex)
        rules.push({windowId: "", selector: {desktopFileName: "", resourceClass: "",
                    resourceName: "", windowRole: "", normalizedTitle: "", titleKey: "",
                    outputName: "", outputSerial: "", legacyWindowId: "", userRuleId: "",
                    normalWindow: true, transient: false, ordinal: -1},
                    x: 0, y: 0, width: 0, height: 0, desktop: -1, screen: -1})
        editor.setRules(profileIndex, rules)
    }

    function removeRule(profileIndex, ruleIndex) {
        const rules = editor.ruleArray(profileIndex)
        rules.splice(ruleIndex, 1)
        editor.setRules(profileIndex, rules)
    }

    function removeProfileAt(profileIndex) {
        const id = editor.profileAt(profileIndex).id
        if (id.length === 0) {
            profileModel.remove(profileIndex)
            return
        }
        if (workspaceModel.removeProfile(editor.workspaceId, id)) {
            editor.load()
        }
    }

    function removeUserRuleAt(ruleIndex) {
        const id = JSON.parse(userRuleModel.get(ruleIndex).ruleJson).id
        if (id.length === 0) {
            userRuleModel.remove(ruleIndex)
            return
        }
        if (workspaceModel.removeUserRule(editor.workspaceId, id)) {
            editor.load()
        }
    }

    ListModel {
        id: profileModel
    }

    ListModel {
        id: userRuleModel
    }

    Connections {
        target: typeof activationService !== "undefined" ? activationService : null
        ignoreUnknownSignals: true
        function onLayoutStatusChanged() {
            editor.refreshCompatibility()
        }
    }

    ColumnLayout {
        objectName: "editorRootColumn"
        anchors.fill: parent
        spacing: AppTheme.spacing

        Controls.Label {
            Layout.fillWidth: true
            text: i18n("Context: %1", editor.workspaceId)
            color: AppTheme.textSecondary
            elide: Text.ElideMiddle
            Accessible.name: text
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: AppTheme.tightSpacing

            Controls.BusyIndicator {
                visible: editor.loading
                running: visible
                Accessible.name: i18n("Loading layout")
            }

            Controls.Label {
                Layout.fillWidth: true
                visible: workspaceModel.errorMessage.length > 0
                text: workspaceModel.errorMessage
                color: AppTheme.negative
                wrapMode: Text.WordWrap
                Accessible.name: text
            }

            Controls.Label {
                Layout.fillWidth: true
                visible: editor.notice.length > 0 && workspaceModel.errorMessage.length === 0
                text: editor.notice
                color: AppTheme.positive
                wrapMode: Text.WordWrap
                Accessible.name: text
            }
        }

        Controls.ScrollView {
            id: editorScroll
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true

            ColumnLayout {
                width: editorScroll.availableWidth
                spacing: AppTheme.sectionSpacing

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: AppTheme.spacing

                    SectionHeader {
                        Layout.fillWidth: true
                        title: i18n("Layout profiles (%1)", profileModel.count)
                        description: i18n("Each profile corresponds to a screen configuration and window rules.")
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        visible: !editor.loading && profileModel.count === 0
                        text: i18n("No profiles yet. Capture windows or add a profile.")
                        color: AppTheme.textSecondary
                        wrapMode: Text.WordWrap
                        Accessible.name: text
                    }

                    Repeater {
                        model: profileModel

                        delegate: LayoutProfileCard {
                            profileIndex: index
                            workspaceAvailable: editor.workspaceId.length > 0
                            onProfileFieldChanged: editor.changeProfileField(profileIndex, key, value)
                            onRuleFieldChanged: editor.changeRuleField(profileIndex, ruleIndex, key, value, numeric)
                            onRemoveRuleRequested: editor.removeRule(profileIndex, ruleIndex)
                            onAddRuleRequested: editor.addRule(profileIndex)
                            onRestoreProfileRequested: activationService.restoreWorkspaceLayoutForProfile(editor.workspaceId, profileId)
                            onRemoveProfileRequested: editor.removeProfileAt(profileIndex)
                        }
                    }

                    Controls.Button {
                        Layout.alignment: Qt.AlignLeft
                        text: i18n("Add profile")
                        icon.name: "list-add"
                        onClicked: profileModel.append({profileJson: JSON.stringify({
                                                            id: "", name: "", outputKey: "",
                                                            outputSerial: "", width: 0, height: 0,
                                                            scalePercent: 100, isDefault: false,
                                                            rules: [], displays: [],
                                                            displayCount: 0, legacy: false,
                                                            identityByNameOnly: false})})
                        Accessible.name: text
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: AppTheme.spacing

                    SectionHeader {
                        Layout.fillWidth: true
                        title: i18n("User rules (%1)", userRuleModel.count)
                        description: i18n("Matching rules to associate windows with profiles.")
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        visible: !editor.loading && userRuleModel.count === 0
                        text: i18n("No matching rules yet. Add one to associate a window by application ID or class.")
                        color: AppTheme.textSecondary
                        wrapMode: Text.WordWrap
                        Accessible.name: text
                    }

                    Repeater {
                        model: userRuleModel

                        delegate: LayoutUserRuleCard {
                            ruleIndex: index
                            onFieldChanged: function(changedRuleIndex, key, value) {
                                editor.changeUserRuleField(changedRuleIndex, key, value)
                            }
                            onRemoveRequested: function(requestedRuleIndex) {
                                editor.removeUserRuleAt(requestedRuleIndex)
                            }
                        }
                    }

                    Controls.Button {
                        text: i18n("Add matching rule")
                        icon.name: "list-add"
                        onClicked: userRuleModel.append({ruleJson: JSON.stringify({
                                                            id: "", desktopFileName: "",
                                                            resourceClass: "", windowRole: "",
                                                            normalizedTitle: "", outputName: "",
                                                            enabled: true})})
                        Accessible.name: text
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: AppTheme.spacing

                    SectionHeader {
                        Layout.fillWidth: true
                        title: i18n("Validation and compatibility")
                        description: i18n("Validate the draft, capture/restore, and check backend compatibility.")
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        text: (typeof activationService !== "undefined" && activationService.backendStatus !== undefined)
                              ? i18n("Backend state: %1 (%2)", activationService.backendStatus, activationService.backendId || "")
                              : i18n("Backend status unavailable in this context.")
                        color: AppTheme.textSecondary
                        wrapMode: Text.WordWrap
                        Accessible.name: text
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        visible: typeof activationService !== "undefined"
                                 && activationService.profileCompatibilityError !== undefined
                                 && activationService.profileCompatibilityError.length > 0
                        text: typeof activationService !== "undefined"
                              ? i18n("Compatibility error: %1", activationService.profileCompatibilityError)
                              : ""
                        color: AppTheme.negative
                        wrapMode: Text.WordWrap
                        Accessible.name: text
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: AppTheme.tightSpacing

                        Controls.Button {
                            text: i18n("Capture layout")
                            icon.name: "camera-photo"
                            enabled: !editor.loading && editor.workspaceId.length > 0
                                     && typeof activationService !== "undefined"
                            onClicked: activationService.captureWorkspaceLayout(editor.workspaceId)
                            Accessible.name: text
                        }

                        Controls.Button {
                            text: i18n("Restore layout")
                            icon.name: "view-restore"
                            enabled: !editor.loading && editor.workspaceId.length > 0
                                     && typeof activationService !== "undefined"
                            onClicked: activationService.restoreWorkspaceLayout(editor.workspaceId)
                            Accessible.name: text
                        }
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        text: i18n("Capture and restore depend on window manager capabilities. If the backend is limited, behavior may be partial.")
                        color: AppTheme.textSecondary
                        wrapMode: Text.WordWrap
                        Accessible.name: text
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: AppTheme.tightSpacing

            Item { Layout.fillWidth: true }

            Controls.Button {
                text: i18n("Cancel")
                icon.name: "dialog-cancel"
                activeFocusOnTab: true
                onClicked: {
                    editor.closeRequested()
                    if (typeof pageStack !== "undefined" && pageStack.depth > 1)
                        pageStack.pop()
                }
                Accessible.name: text
            }
            Controls.Button {
                text: i18n("Validate")
                icon.name: "document-check"
                activeFocusOnTab: true
                enabled: !editor.loading && editor.workspaceId.length > 0
                onClicked: editor.validateDraft()
                Accessible.name: text
            }
            Controls.Button {
                text: i18n("Save")
                icon.name: "document-save"
                activeFocusOnTab: true
                enabled: !editor.loading && editor.workspaceId.length > 0
                onClicked: editor.saveDraft()
                Accessible.name: text
            }
        }
    }

    Component.onCompleted: editor.load()
}
