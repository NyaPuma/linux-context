import QtQuick

QtObject {
    id: root

    property var model: null
    property string selectedWorkspaceId: ""

    signal selectionInvalidated()

    function workspaceExists(id) {
        if (!id || id.length === 0 || !root.model)
            return false
        return root.model.containsWorkspace(String(id))
    }

    function ensureSelectionValid() {
        if (root.selectedWorkspaceId.length > 0 && !root.workspaceExists(root.selectedWorkspaceId))
            root.selectionInvalidated()
    }

    property Connections _modelConnections: Connections {
        target: root.model
        function onRowsRemoved() { root.ensureSelectionValid() }
        function onModelReset() { root.ensureSelectionValid() }
        function onDataChanged() { root.ensureSelectionValid() }
        function onCountChanged() { root.ensureSelectionValid() }
    }
}
