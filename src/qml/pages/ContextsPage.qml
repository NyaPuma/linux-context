import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Dialogs as Dialogs
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

Kirigami.Page {
    id: root
    title: i18n("Os teus contexts")

    property string workspaceId: ""

    signal openContext(string contextId)
    signal openContexts()
    signal openSection(string section, string contextId)
    signal navigateBackRequested()

    property bool gridView: settingsModel.viewMode === "Grid"
    property bool favoritesOnly: false
    property string tagFilter: ""
    property string searchText: searchField.text
    property bool hasSearchFilter: root.searchText.trim().length > 0
    property int visibleCount: 0
    property bool hasLocalFilters: root.favoritesOnly || root.tagFilter.length > 0
    property bool onlyArchived: workspaceModel.totalCount > 0 && workspaceModel.count === 0
                                && !workspaceModel.showArchived && !root.hasSearchFilter
    property real gridCardMinimumWidth: Kirigami.Units.gridUnit * 18
    property real cardWidth: {
        if (!root.gridView)
            return cards.width

        const twoColumnMinimum = root.gridCardMinimumWidth * 2 + AppTheme.spacing
        return cards.width >= twoColumnMinimum
                ? (cards.width - AppTheme.spacing) / 2
                : cards.width
    }

    function matchesLocalFilters(favorite, tags) {
        if (root.favoritesOnly && !favorite)
            return false
        if (root.tagFilter.length > 0
                && !tags.join(", ").toLowerCase().includes(root.tagFilter.toLowerCase()))
            return false
        return true
    }

    function updateVisibleCount() {
        var c = 0
        for (var i = 0; i < workspaceModel.rowCount(); i++) {
            var idx = workspaceModel.index(i, 0)
            var favorite = workspaceModel.data(idx, Qt.UserRole + 8)
            var tags = workspaceModel.data(idx, Qt.UserRole + 7)
            if (root.matchesLocalFilters(favorite, tags || []))
                c++
        }
        root.visibleCount = c
    }

    function clearFilters() {
        root.favoritesOnly = false
        root.tagFilter = ""
        tagField.text = ""
        searchField.text = ""
        workspaceModel.showArchived = false
        workspaceModel.setSearchFilter("")
    }

    onFavoritesOnlyChanged: root.updateVisibleCount()
    onTagFilterChanged: root.updateVisibleCount()

    Connections {
        target: workspaceModel
        function onRowsInserted() { root.updateVisibleCount() }
        function onRowsRemoved() { root.updateVisibleCount() }
        function onModelReset() { root.updateVisibleCount() }
        function onLayoutChanged() { root.updateVisibleCount() }
        function onDataChanged() { root.updateVisibleCount() }
    }

    Component.onCompleted: root.updateVisibleCount()

    function activate(id) {
        if (settingsModel.confirmBeforeActivate) {
            previewDialog.openFor(id, true)
        } else {
            activationService.activateWorkspace(id)
            resultsDialog.open()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: AppTheme.spacing

        AppHeader {
            Layout.fillWidth: true
            title: root.title
            subtitle: i18n("Organiza o teu ambiente de trabalho")

            Controls.ToolButton {
                text: root.gridView ? i18n("Lista") : i18n("Grelha")
                icon.name: root.gridView ? "view-list-details" : "view-grid"
                activeFocusOnTab: true
                onClicked: settingsModel.setViewMode(root.gridView ? "List" : "Grid")
                Accessible.name: text
            }

            Controls.ToolButton {
                text: i18n("Back")
                icon.name: "go-previous"
                activeFocusOnTab: true
                onClicked: root.navigateBackRequested()
                Accessible.name: text
            }
        }

        Flow {
            id: filterBar
            objectName: "filterBar"
            Layout.fillWidth: true
            spacing: AppTheme.tightSpacing

            SearchField {
                id: searchField
                objectName: "contextsSearchField"
                width: filterBar.width >= Kirigami.Units.gridUnit * 30
                       ? Math.min(filterBar.width * 0.42, Kirigami.Units.gridUnit * 24)
                       : filterBar.width
                placeholderText: i18n("Search contexts...")
                Accessible.name: i18n("Search contexts")
                onTextChanged: workspaceModel.setSearchFilter(text)
            }

            Controls.TextField {
                id: tagField
                width: filterBar.width >= Kirigami.Units.gridUnit * 30
                       ? Math.min(filterBar.width * 0.24, Kirigami.Units.gridUnit * 12)
                       : filterBar.width
                placeholderText: i18n("Filtrar por etiqueta")
                onTextChanged: root.tagFilter = text
                activeFocusOnTab: true
                Accessible.name: i18n("Filtrar por etiqueta")
                Accessible.description: i18n("Mostra apenas contexts com a etiqueta indicada")
            }

            Controls.CheckBox {
                text: i18n("Favorites")
                checked: root.favoritesOnly
                onToggled: root.favoritesOnly = checked
                activeFocusOnTab: true
                Accessible.name: text
                Accessible.description: i18n("Mostra apenas contexts favoritos")
            }

            Controls.CheckBox {
                objectName: "includeArchivedFilter"
                text: i18n("Archiveds")
                checked: workspaceModel.showArchived
                onToggled: workspaceModel.showArchived = checked
                activeFocusOnTab: true
                Accessible.name: text
                Accessible.description: i18n("Inclui contexts arquivados na lista")
            }

            Controls.Button {
                id: createButton
                text: i18n("New context")
                icon.name: "list-add"
                activeFocusOnTab: true
                onClicked: createDialog.openForCreate()
                Accessible.name: text
            }

            Controls.Button {
                text: i18n("Importar")
                icon.name: "document-open"
                activeFocusOnTab: true
                onClicked: importDialog.open()
                Accessible.name: text
            }
        }

        StatusBadge {
            Layout.fillWidth: true
            visible: workspaceModel.errorMessage.length > 0
            text: workspaceModel.errorMessage
            severity: "error"
        }

        StatusBadge {
            Layout.fillWidth: true
            visible: workspaceModel.statusMessage.length > 0
            text: workspaceModel.statusMessage
            severity: "success"
        }

        StatusBadge {
            Layout.fillWidth: true
            visible: activationService.layoutStatus.length > 0
            text: activationService.layoutStatus
            severity: activationService.layoutStatus.startsWith(i18n("Failure")) ? "error"
                                                                              : "success"
        }

        StatusBadge {
            Layout.fillWidth: true
            visible: activationService.layoutProgress.length > 0
            text: activationService.layoutProgress
            severity: "info"
        }

        Controls.ScrollView {
            id: cardsScroll
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            visible: workspaceModel.count > 0 && (!root.hasLocalFilters || root.visibleCount !== 0)
            Accessible.name: i18n("Lista de contexts")

            Flow {
                id: cards
                width: cardsScroll.availableWidth
                height: childrenRect.height
                spacing: AppTheme.spacing

                Repeater {
                    id: contextRepeater
                    model: workspaceModel

                    delegate: ContextCard {
                        objectName: "contextCard"
                        required property string workspaceId
                        required property string name
                        required property string description
                        required property string iconName
                        required property string accentColor
                        required property var tags
                        required property bool favorite
                        required property bool archived

                        width: root.cardWidth
                        visible: root.matchesLocalFilters(favorite, tags)

                        onClicked: root.openContext(workspaceId)

                        menuItems: [
                            Controls.MenuItem {
                                text: i18n("Open context")
                                icon.name: "document-open"
                                activeFocusOnTab: true
                                Accessible.name: text
                                onTriggered: root.openContext(workspaceId)
                            },
                            Controls.MenuItem {
                                text: i18n("Activate context")
                                icon.name: "system-run"
                                activeFocusOnTab: true
                                Accessible.name: text
                                onTriggered: root.activate(workspaceId)
                            },
                            Controls.MenuItem {
                                text: i18n("Capturar janelas")
                                icon.name: "window-new"
                                activeFocusOnTab: true
                                Accessible.name: text
                                onTriggered: activationService.captureWorkspaceLayout(workspaceId)
                            },
                            Controls.MenuItem {
                                text: i18n("Repor janelas")
                                icon.name: "edit-undo"
                                activeFocusOnTab: true
                                Accessible.name: text
                                onTriggered: activationService.restoreWorkspaceLayout(workspaceId)
                            },
                            Controls.MenuItem {
                                text: favorite ? i18n("Remove dos favoritos") : i18n("Add aos favoritos")
                                icon.name: favorite ? "star" : "star-outline"
                                activeFocusOnTab: true
                                Accessible.name: text
                                onTriggered: workspaceModel.toggleFavorite(workspaceId)
                            },
                            Controls.MenuItem {
                                text: i18n("Duplicar")
                                icon.name: "edit-copy"
                                activeFocusOnTab: true
                                Accessible.name: text
                                onTriggered: workspaceModel.duplicateWorkspace(workspaceId)
                            },
                            Controls.MenuItem {
                                text: archived ? i18n("Restaurar") : i18n("Arquivar")
                                icon.name: archived ? "edit-undo" : "archive"
                                activeFocusOnTab: true
                                Accessible.name: text
                                onTriggered: workspaceModel.archiveWorkspace(workspaceId, !archived)
                            },
                            Controls.MenuItem {
                                enabled: root.searchText.length === 0 && !workspaceModel.showArchived
                                text: i18n("Subir")
                                icon.name: "go-up"
                                activeFocusOnTab: true
                                Accessible.name: text
                                onTriggered: workspaceModel.moveWorkspace(workspaceId, -1)
                            },
                            Controls.MenuItem {
                                enabled: root.searchText.length === 0 && !workspaceModel.showArchived
                                text: i18n("Descer")
                                icon.name: "go-down"
                                activeFocusOnTab: true
                                Accessible.name: text
                                onTriggered: workspaceModel.moveWorkspace(workspaceId, 1)
                            },
                            Controls.MenuItem {
                                text: i18n("Edit")
                                icon.name: "document-edit"
                                activeFocusOnTab: true
                                Accessible.name: text
                                onTriggered: editDialog.openFor(workspaceId, name, description,
                                                                tags, iconName, accentColor)
                            },
                            Controls.MenuItem {
                                text: i18n("Exportar")
                                icon.name: "document-save-as"
                                activeFocusOnTab: true
                                Accessible.name: text
                                onTriggered: {
                                    exportDialog.workspaceId = workspaceId
                                    exportDialog.open()
                                }
                            },
                            Controls.MenuItem {
                                text: i18n("Preview actions")
                                icon.name: "view-list-details"
                                activeFocusOnTab: true
                                Accessible.name: text
                                onTriggered: previewDialog.openFor(workspaceId, false)
                            },
                            Controls.MenuItem {
                                text: i18n("Edit layout")
                                icon.name: "document-edit"
                                activeFocusOnTab: true
                                Accessible.name: text
                                onTriggered: root.openSection("layout", workspaceId)
                            },
                            Controls.MenuItem {
                                text: i18n("Remove")
                                icon.name: "edit-delete"
                                activeFocusOnTab: true
                                Accessible.name: text
                                onTriggered: removeDialog.openFor(workspaceId, name)
                            }
                        ]
                    }
                }
            }
        }

        EmptyState {
            objectName: "contextsEmptyState"
            Layout.fillWidth: true
            visible: workspaceModel.errorMessage.length === 0
                     && (workspaceModel.count === 0
                         || (workspaceModel.count > 0 && root.hasLocalFilters
                             && root.visibleCount === 0))
            mode: "empty"
            title: {
                if (workspaceModel.count === 0) {
                    if (root.onlyArchived)
                        return i18n("Only archived contexts exist.")
                    if (root.hasSearchFilter)
                        return root.hasLocalFilters
                                ? i18n("None context corresponde aos filtros.")
                                : i18n("None context corresponde à pesquisa.")
                    return i18n("No contexts yet")
                }
                if (root.hasSearchFilter)
                    return i18n("None context corresponde aos filtros.")
                if (root.favoritesOnly && root.tagFilter.length === 0)
                    return i18n("There are no favorite contexts.")
                if (!root.favoritesOnly && root.tagFilter.length > 0)
                    return i18n("None context corresponde à etiqueta.")
                return i18n("None context corresponde aos filtros.")
            }
            message: {
                if (root.onlyArchived)
                    return i18n("Enable the Archived option to include these contexts in the list.")
                if (workspaceModel.totalCount === 0 && !root.hasSearchFilter)
                    return i18n("Create your first context to start organizing your work.")
                if (workspaceModel.count === 0 && root.hasSearchFilter)
                    return i18n("Tenta outra pesquisa ou limpa os filtros.")
                return i18n("Ajusta ou limpa os filtros para ver os contexts existentes.")
            }
            actionText: {
                if (root.onlyArchived)
                    return i18n("Show archived")
                if (workspaceModel.totalCount === 0 && !root.hasSearchFilter)
                    return i18n("New context")
                return i18n("Clear filters")
            }
            onActionTriggered: {
                if (root.onlyArchived)
                    workspaceModel.showArchived = true
                else if (workspaceModel.totalCount === 0 && !root.hasSearchFilter)
                    createDialog.openForCreate()
                else
                    root.clearFilters()
            }
        }

        Controls.Label {
            Layout.fillWidth: true
            text: i18n("Contexts can be edited, duplicated, reordered, marked as favorites, archived, searched, imported, exported, and activated. Window capture and restore work on Plasma Wayland with KWin 6 and a validated backend; in other environments they are rejected with an explicit status.")
            color: AppTheme.textSecondary
            font.pixelSize: AppTheme.captionFontSize
            wrapMode: Text.WordWrap
            Accessible.name: text
        }
    }

    ContextEditorDialog {
        id: createDialog
    }

    ContextEditorDialog {
        id: editDialog
    }

    RemoveContextDialog {
        id: removeDialog
    }

    ActivationPreviewDialog {
        id: previewDialog
        onActivationConfirmed: function(id) {
            activationService.activateWorkspace(id)
            resultsDialog.open()
        }
    }

    ActivationResultsDialog {
        id: resultsDialog
    }

    Dialogs.FileDialog {
        id: importDialog
        title: i18n("Import context")
        nameFilters: [i18n("Ficheiros JSON (*.json)")]
        onAccepted: workspaceModel.importWorkspaceFromFile(selectedFile)
    }

    Dialogs.FileDialog {
        id: exportDialog
        title: i18n("Export context")
        fileMode: Dialogs.FileDialog.SaveFile
        nameFilters: [i18n("Ficheiros JSON (*.json)")]
        property string workspaceId: ""
        onAccepted: workspaceModel.exportWorkspaceToFile(exportDialog.workspaceId, selectedFile)
    }
}
