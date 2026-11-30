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

    property alias selectedWorkspaceId: nav.selectedWorkspaceId
    property alias activeSection: nav.activeSection
    property alias activeContextSection: nav.activeContextSection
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

    NavigationController {
        id: nav
        model: workspaceModel
        onApplied: function(section, contextSection, workspaceId) {
            sidebarDrawer.close()
            if (section === "context")
                contentStack.replace(null, root.pageForContextSection(contextSection), { workspaceId: workspaceId })
            else
                contentStack.replace(null, root.pageForSection(section), { workspaceId: root.selectedWorkspaceId })
        }
    }

    function openSection(section) {
        sidebarDrawer.close()
        nav.openSection(section)
    }

    function openContextSection(section, workspaceId) {
        sidebarDrawer.close()
        nav.openContextSection(section, workspaceId)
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

    WorkspaceSelectionGuard {
        id: selectionGuard
        model: workspaceModel
        selectedWorkspaceId: root.selectedWorkspaceId
        onSelectionInvalidated: nav.clearSelectionToContexts(false)
    }

    function workspaceExists(id) {
        return nav.workspaceExists(id)
    }

    function clearSelectionToContexts(pushCurrent) {
        nav.clearSelectionToContexts(pushCurrent)
    }

    function ensureSelectionValid() {
        selectionGuard.ensureSelectionValid()
    }

    function goBack() {
        nav.goBack()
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
