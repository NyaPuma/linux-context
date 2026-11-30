import QtQuick

QtObject {
    id: root

    property var entries: []

    function sameDest(a, b) {
        if (!a || !b)
            return false
        return String(a.section || "") === String(b.section || "")
            && String(a.contextSection || "") === String(b.contextSection || "")
            && String(a.workspaceId || "") === String(b.workspaceId || "")
    }

    // Pushes current destination before navigation. Consecutive duplicates are ignored;
    // longer A,B,A loops are left to stack semantics (back pops) to keep behavior predictable.
    function push(entry) {
        if (!entry)
            return false
        const normalized = {
            section: String(entry.section || "overview"),
            contextSection: String(entry.contextSection || "context-overview"),
            workspaceId: String(entry.workspaceId || "")
        }
        const top = root.entries.length > 0 ? root.entries[root.entries.length - 1] : null
        if (sameDest(top, normalized))
            return false
        const next = root.entries.slice()
        next.push(normalized)
        root.entries = next
        return true
    }

    function pop() {
        if (root.entries.length === 0)
            return null
        const next = root.entries.slice()
        const prev = next.pop()
        root.entries = next
        return prev
    }

    function clear() {
        root.entries = []
    }

    function canGoBack() {
        return root.entries.length > 0
    }
}
