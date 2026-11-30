import QtQml
import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import QtQuick.Window
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

Kirigami.ApplicationWindow {
    id: root

    width: 1280
    height: 800
    minimumWidth: 560
    minimumHeight: 480
    visible: true
    title: i18n("Linux Context")

    property string selectedWorkspaceId: ""
    property string activeSection: "overview"
    property string activeContextSection: "context-overview"
    readonly property bool compactSidebar: width >= 620 && width < 900
    readonly property bool useDrawer: width < 620

    palette {
        window: settingsModel.backgroundColor
        windowText: settingsModel.textColor
        base: settingsModel.backgroundColor
        text: settingsModel.textColor
        button: settingsModel.backgroundColor
        buttonText: settingsModel.textColor
        highlight: settingsModel.highlightColor
        highlightedText: settingsModel.highlightedTextColor
        disabled {
            windowText: settingsModel.disabledTextColor
            text: settingsModel.disabledTextColor
        }
    }

    function openSection(section) {
        if (section === "context")
            return
        const next = { section: section, contextSection: root.activeContextSection, workspaceId: root.selectedWorkspaceId }
        if (root.isSameNavDest(root.currentNavDest(), next))
            return
        root.pushNav(root.currentNavDest())
        root.activeSection = section
        sidebarDrawer.close()
        contentStack.replace(null, pageForSection(section), stackProps(section))
    }

    function openContextSection(section, workspaceId) {
        if (workspaceId && workspaceId.length > 0)
            root.selectedWorkspaceId = workspaceId
        if (root.selectedWorkspaceId.length === 0 || !root.workspaceExists(root.selectedWorkspaceId)) {
            root.clearSelectionToContexts()
            return
        }
        const next = { section: "context", contextSection: section, workspaceId: root.selectedWorkspaceId }
        if (root.isSameNavDest(root.currentNavDest(), next)) {
            sidebarDrawer.close()
            return
        }
        root.pushNav(root.currentNavDest())
        root.activeSection = "context"
        root.activeContextSection = section
        sidebarDrawer.close()
        contentStack.replace(null, pageForContextSection(section), { workspaceId: root.selectedWorkspaceId })
    }

    function pageForSection(section) {
        switch (section) {
        case "contexts": return contextsPageComponent
        case "plugins": return pluginsPageComponent
        case "preferences": return preferencesPageComponent
        case "overview":
        default: return overviewPageComponent
        }
    }

    function pageForContextSection(section) {
        switch (section) {
        case "launch": return launchPageComponent
        case "layout": return layoutPageComponent
        case "automations": return automationsPageComponent
        case "context-overview":
        default: return contextOverviewPageComponent
        }
    }

    function stackProps(section) {
        return { workspaceId: root.selectedWorkspaceId }
    }

    NavigationHistory {
        id: navHistory
    }

    WorkspaceSelectionGuard {
        id: selectionGuard
        model: workspaceModel
        selectedWorkspaceId: root.selectedWorkspaceId
        onSelectionInvalidated: root.clearSelectionToContexts()
    }

    function workspaceExists(id) {
        return selectionGuard.workspaceExists(id)
    }

    function currentNavDest() {
        return {
            section: root.activeSection,
            contextSection: root.activeContextSection,
            workspaceId: root.selectedWorkspaceId
        }
    }

    function isSameNavDest(a, b) {
        if (!a || !b)
            return false
        return String(a.section || "") === String(b.section || "")
            && String(a.contextSection || "") === String(b.contextSection || "")
            && String(a.workspaceId || "") === String(b.workspaceId || "")
    }

    function pushNav(dest) {
        if (!dest)
            return
        const cur = root.currentNavDest()
        if (root.isSameNavDest(cur, dest))
            return
        navHistory.push(cur)
    }

    function applyNavDest(dest) {
        if (!dest)
            return
        const section = String(dest.section || "overview")
        const contextSection = String(dest.contextSection || "context-overview")
        const workspaceId = String(dest.workspaceId || "")

        if (section === "context") {
            if (workspaceId.length === 0 || !root.workspaceExists(workspaceId)) {
                root.clearSelectionToContexts(false)
                return
            }
            root.selectedWorkspaceId = workspaceId
            root.activeSection = "context"
            root.activeContextSection = contextSection
            sidebarDrawer.close()
            contentStack.replace(null, root.pageForContextSection(contextSection), { workspaceId: root.selectedWorkspaceId })
            return
        }

        root.activeSection = section
        root.activeContextSection = contextSection
        if (workspaceId.length > 0 && root.workspaceExists(workspaceId))
            root.selectedWorkspaceId = workspaceId
        sidebarDrawer.close()
        contentStack.replace(null, root.pageForSection(section), root.stackProps(section))
    }

    function clearSelectionToContexts(pushCurrent) {
        const shouldPush = pushCurrent === undefined ? false : pushCurrent
        if (shouldPush)
            root.pushNav(root.currentNavDest())
        // Drop history entries pointing to the removed/invalid selection.
        if (root.selectedWorkspaceId.length > 0) {
            const kept = []
            for (let i = 0; i < navHistory.entries.length; ++i) {
                const e = navHistory.entries[i]
                if (String(e.workspaceId || "") !== root.selectedWorkspaceId)
                    kept.push(e)
            }
            navHistory.entries = kept
        }
        root.selectedWorkspaceId = ""
        root.activeSection = "contexts"
        root.activeContextSection = "context-overview"
        sidebarDrawer.close()
        contentStack.replace(null, contextsPageComponent, { workspaceId: "" })
    }

    function ensureSelectionValid() {
        selectionGuard.ensureSelectionValid()
    }

    function goBack() {
        while (navHistory.canGoBack()) {
            const prev = navHistory.pop()
            if (!prev)
                break
            if (root.isSameNavDest(prev, root.currentNavDest()))
                continue
            if (String(prev.section || "") === "context") {
                const wid = String(prev.workspaceId || "")
                if (wid.length === 0 || !root.workspaceExists(wid))
                    continue
            }
            root.applyNavDest(prev)
            return
        }
        if (root.activeSection !== "overview")
            root.openSection("overview")
    }

    function activateWorkspace(workspaceId) {
        if (!workspaceId || workspaceId.length === 0)
            return
        if (settingsModel.confirmBeforeActivate) {
            previewDialog.openFor(workspaceId, true)
        } else {
            activationService.activateWorkspace(workspaceId)
            resultsDialog.open()
        }
    }

    Connections {
        target: instanceController
        function onRaiseRequested() {
            root.show()
            root.raise()
            root.requestActivate()
        }
    }

    Connections {
        target: globalShortcuts
        function onGlobalActivationRequested(workspaceId) {
            root.activateWorkspace(workspaceId)
        }
    }



    Shortcut {
        sequence: settingsModel.shortcut
        enabled: settingsModel.shortcut.length > 0
        onActivated: root.activateFirstWorkspace()
    }

    function activateFirstWorkspace() {
        for (let i = 0; i < workspaceModel.rowCount(); ++i) {
            const idx = workspaceModel.index(i, 0)
            const id = workspaceModel.data(idx, Qt.UserRole + 1)
            if (id && id.length > 0) {
                root.activateWorkspace(String(id))
                return
            }
        }
    }

    Shortcut {
        sequence: "Ctrl+K"
        onActivated: root.openSection("contexts")
    }
    Shortcut {
        sequence: "Alt+Left"
        onActivated: root.goBack()
    }
    Shortcut {
        sequence: "Esc"
        onActivated: {
            if (sidebarDrawer.opened)
                sidebarDrawer.close()
            else
                root.goBack()
        }
    }

    Component {
        id: overviewPageComponent
        OverviewPage {
            workspaceId: root.selectedWorkspaceId
            onOpenContext: function(workspaceId) { root.openContextSection("context-overview", workspaceId) }
            onOpenContexts: root.openSection("contexts")
            onOpenSection: function(section, workspaceId) {
                if (section === "plugins" || section === "preferences")
                    root.openSection(section)
                else
                    root.openContextSection(section === "launch" ? "launch" : section === "layout" ? "layout" : section === "automations" ? "automations" : "context-overview", workspaceId)
            }
        }
    }

    Component {
        id: contextsPageComponent
        ContextsPage {
            workspaceId: root.selectedWorkspaceId
            onOpenContext: function(workspaceId) { root.openContextSection("context-overview", workspaceId) }
            onOpenContexts: root.openSection("contexts")
            onOpenSection: function(section, workspaceId) { root.openContextSection(section, workspaceId) }
            onNavigateBackRequested: root.goBack()
        }
    }

    Component {
        id: contextOverviewPageComponent
        ContextOverviewPage {
            workspaceId: root.selectedWorkspaceId
            onOpenContexts: root.openSection("contexts")
            onOpenSection: function(section, workspaceId) { root.openContextSection(section, workspaceId) }
            onNavigateBackRequested: root.goBack()
        }
    }

    Component {
        id: launchPageComponent
        LaunchActionsPage {
            workspaceId: root.selectedWorkspaceId
            onNavigateBackRequested: root.goBack()
        }
    }

    Component {
        id: layoutPageComponent
        WindowLayoutPage {
            workspaceId: root.selectedWorkspaceId
            onNavigateBackRequested: root.goBack()
        }
    }

    Component {
        id: automationsPageComponent
        AutomationsPage {
            workspaceId: root.selectedWorkspaceId
            onNavigateBackRequested: root.goBack()
        }
    }

    Component {
        id: pluginsPageComponent
        PluginsPage {
            workspaceId: root.selectedWorkspaceId
            onNavigateBackRequested: root.goBack()
        }
    }

    Component {
        id: preferencesPageComponent
        PreferencesPage {
            workspaceId: root.selectedWorkspaceId
            onNavigateBackRequested: root.goBack()
        }
    }

    header: Controls.ToolBar {
        visible: root.useDrawer
        RowLayout {
            anchors.fill: parent
            Controls.ToolButton {
                icon.name: "application-menu"
                text: i18n("Menu")
                display: Controls.AbstractButton.IconOnly
                activeFocusOnTab: true
                onClicked: sidebarDrawer.open()
                Accessible.name: i18n("Abrir navegação")
            }
            Controls.Label {
                Layout.fillWidth: true
                text: root.title
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }
        }
    }

    Controls.Drawer {
        id: sidebarDrawer
        width: 224
        height: root.height
        modal: true
        interactive: root.useDrawer
        visible: false
        onClosed: if (root.useDrawer) visible = false
        background: Rectangle { color: AppTheme.surface }

        AppSidebar {
            anchors.fill: parent
            activeSection: root.activeSection
            activeContextSection: root.activeContextSection
            selectedWorkspaceId: root.selectedWorkspaceId
            compact: false
            onSectionRequested: function(section) { root.openSection(section) }
            onContextSectionRequested: function(section) { root.openContextSection(section, root.selectedWorkspaceId) }
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        AppSidebar {
            id: persistentSidebar
            Layout.fillHeight: true
            Layout.preferredWidth: root.compactSidebar ? 72 : 224
            visible: !root.useDrawer
            activeSection: root.activeSection
            activeContextSection: root.activeContextSection
            selectedWorkspaceId: root.selectedWorkspaceId
            compact: root.compactSidebar
            onSectionRequested: function(section) { root.openSection(section) }
            onContextSectionRequested: function(section) { root.openContextSection(section, root.selectedWorkspaceId) }
        }

        Controls.StackView {
            id: contentStack
            Layout.fillWidth: true
            Layout.fillHeight: true
            initialItem: overviewPageComponent
        }
    }

    ActivationPreviewDialog {
        id: previewDialog
        onActivationConfirmed: function(workspaceId) {
            activationService.activateWorkspace(workspaceId)
            resultsDialog.open()
        }
    }

    ActivationResultsDialog {
        id: resultsDialog
    }

    Component.onCompleted: {
        root.openSection("overview")
    }
}
