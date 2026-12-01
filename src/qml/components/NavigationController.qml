import QtQuick

QtObject {
    id: root

    property string activeSection: "overview"
    property string activeContextSection: "context-overview"
    property string selectedWorkspaceId: ""
    property var model: null

    // Contract with Main.qml: push adds a forward route, pop restores the route
    // below it, and reset discards the stack before showing the new route.
    readonly property string pushTransition: "push"
    readonly property string popTransition: "pop"
    readonly property string resetTransition: "reset"

    readonly property NavigationHistory navHistory: NavigationHistory {}

    signal applied(string section, string contextSection, string workspaceId, string routeTransition)

    function workspaceExists(id) {
        if (!id || id.length === 0 || !root.model)
            return false
        return root.model.containsWorkspace(String(id))
    }

    function currentDest() {
        return {
            section: root.activeSection,
            contextSection: root.activeContextSection,
            workspaceId: root.selectedWorkspaceId
        }
    }

    function isSameDest(a, b) {
        if (!a || !b)
            return false
        return String(a.section || "") === String(b.section || "")
            && String(a.contextSection || "") === String(b.contextSection || "")
            && String(a.workspaceId || "") === String(b.workspaceId || "")
    }

    function pushCurrent() {
        navHistory.push(root.currentDest())
    }

    function openSection(section) {
        if (section === "context")
            return
        const next = { section: section, contextSection: root.activeContextSection, workspaceId: root.selectedWorkspaceId }
        if (root.isSameDest(root.currentDest(), next))
            return
        root.pushCurrent()
        root.activeSection = section
        root.applied(root.activeSection, root.activeContextSection, root.selectedWorkspaceId,
                     root.pushTransition)
    }

    function openContextSection(section, workspaceId) {
        const nextWorkspaceId = workspaceId && workspaceId.length > 0
                                ? String(workspaceId)
                                : root.selectedWorkspaceId
        if (nextWorkspaceId.length === 0 || !root.workspaceExists(nextWorkspaceId)) {
            root.clearSelectionToContexts(false)
            return
        }
        const next = { section: "context", contextSection: section, workspaceId: nextWorkspaceId }
        if (root.isSameDest(root.currentDest(), next))
            return
        // Preserve the current route's workspace before selecting the new one.
        root.pushCurrent()
        root.selectedWorkspaceId = nextWorkspaceId
        root.activeSection = "context"
        root.activeContextSection = section
        root.applied(root.activeSection, root.activeContextSection, root.selectedWorkspaceId,
                     root.pushTransition)
    }

    function clearSelectionToContexts(pushCurrent) {
        const shouldPush = pushCurrent === undefined ? false : pushCurrent
        if (shouldPush)
            root.pushCurrent()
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
        root.applied(root.activeSection, root.activeContextSection, root.selectedWorkspaceId,
                     root.resetTransition)
    }

    function goBack() {
        while (navHistory.canGoBack()) {
            const prev = navHistory.pop()
            if (!prev)
                break
            if (root.isSameDest(prev, root.currentDest()))
                continue
            if (String(prev.section || "") === "context") {
                const wid = String(prev.workspaceId || "")
                if (wid.length === 0 || !root.workspaceExists(wid))
                    continue
            }
            root.applyDest(prev, root.popTransition)
            return
        }
        if (root.activeSection !== "overview") {
            if (root.selectedWorkspaceId.length > 0 && !root.workspaceExists(root.selectedWorkspaceId))
                root.selectedWorkspaceId = ""
            root.activeSection = "overview"
            root.activeContextSection = "context-overview"
            root.applied(root.activeSection, root.activeContextSection, root.selectedWorkspaceId,
                         root.resetTransition)
        }
    }

    function applyDest(dest, routeTransition) {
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
            root.applied(root.activeSection, root.activeContextSection, root.selectedWorkspaceId,
                         routeTransition)
            return
        }

        root.activeSection = section
        root.activeContextSection = contextSection
        if (workspaceId.length > 0 && root.workspaceExists(workspaceId))
            root.selectedWorkspaceId = workspaceId
        else if (root.selectedWorkspaceId.length > 0 && !root.workspaceExists(root.selectedWorkspaceId))
            root.selectedWorkspaceId = ""
        root.applied(root.activeSection, root.activeContextSection, root.selectedWorkspaceId,
                     routeTransition)
    }
}
