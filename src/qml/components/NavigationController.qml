import QtQuick

QtObject {
    id: root

    property string activeSection: "overview"
    property string activeContextSection: "context-overview"
    property string selectedWorkspaceId: ""
    property var model: null

    readonly property NavigationHistory navHistory: NavigationHistory {}

    signal applied(string section, string contextSection, string workspaceId)

    function workspaceExists(id) {
        if (!id || id.length === 0 || !root.model)
            return false
        for (let i = 0; i < root.model.rowCount(); ++i) {
            const idx = root.model.index(i, 0)
            if (String(root.model.data(idx, Qt.UserRole + 1)) === String(id))
                return true
        }
        return false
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
        root.applied(root.activeSection, root.activeContextSection, root.selectedWorkspaceId)
    }

    function openContextSection(section, workspaceId) {
        if (workspaceId && workspaceId.length > 0)
            root.selectedWorkspaceId = String(workspaceId)
        if (root.selectedWorkspaceId.length === 0 || !root.workspaceExists(root.selectedWorkspaceId)) {
            root.clearSelectionToContexts(false)
            return
        }
        const next = { section: "context", contextSection: section, workspaceId: root.selectedWorkspaceId }
        if (root.isSameDest(root.currentDest(), next))
            return
        root.pushCurrent()
        root.activeSection = "context"
        root.activeContextSection = section
        root.applied(root.activeSection, root.activeContextSection, root.selectedWorkspaceId)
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
        root.applied(root.activeSection, root.activeContextSection, root.selectedWorkspaceId)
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
            root.applyDest(prev)
            return
        }
        if (root.activeSection !== "overview") {
            if (root.selectedWorkspaceId.length > 0 && !root.workspaceExists(root.selectedWorkspaceId))
                root.selectedWorkspaceId = ""
            root.activeSection = "overview"
            root.activeContextSection = "context-overview"
            root.applied(root.activeSection, root.activeContextSection, root.selectedWorkspaceId)
        }
    }

    function applyDest(dest) {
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
            root.applied(root.activeSection, root.activeContextSection, root.selectedWorkspaceId)
            return
        }

        root.activeSection = section
        root.activeContextSection = contextSection
        if (workspaceId.length > 0 && root.workspaceExists(workspaceId))
            root.selectedWorkspaceId = workspaceId
        else if (root.selectedWorkspaceId.length > 0 && !root.workspaceExists(root.selectedWorkspaceId))
            root.selectedWorkspaceId = ""
        root.applied(root.activeSection, root.activeContextSection, root.selectedWorkspaceId)
    }
}
