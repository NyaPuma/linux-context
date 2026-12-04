import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

Kirigami.Page {
    id: root
    title: i18n("Overview")

    property string workspaceId: ""

    signal openContext(string contextId)
    signal openContexts()
    signal openSection(string section, string contextId)
    signal navigateBackRequested()

    function backendStatusLabel() {
        switch (activationService.backendStatus) {
        case "checking":
            return i18n("A verificar capacidades...")
        case "supported":
            return i18n("Backend %1 pronto", activationService.backendId)
        case "unavailable":
            return i18n("Backend unavailable")
        case "unsupported":
            return i18n("Backend not supported")
        case "permission-required":
            return i18n("Permission required")
        default:
            return i18n("Backend failure")
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: AppTheme.spacing

        AppHeader {
            Layout.fillWidth: true
            title: i18n("Linux Context")
            subtitle: i18n("Organiza o teu ambiente de trabalho")
        }

        Controls.Label {
            Layout.fillWidth: true
            text: i18n("Cria contexts para actividades, projectos e rotinas diferentes.")
            color: AppTheme.textSecondary
            wrapMode: Text.WordWrap
            Accessible.name: text
        }

        Surface {
            Layout.fillWidth: true

            ColumnLayout {
                Layout.fillWidth: true
                spacing: AppTheme.tightSpacing

                SectionHeader {
                    Layout.fillWidth: true
                    title: i18n("Quick access")
                }

                Flow {
                    Layout.fillWidth: true
                    Layout.preferredHeight: childrenRect.height
                    spacing: AppTheme.tightSpacing

                    Controls.Button {
                        width: Kirigami.Units.gridUnit * 11
                        text: i18n("Os teus contexts")
                        icon.name: "folder"
                        activeFocusOnTab: true
                        onClicked: root.openContexts()
                        Accessible.name: text
                    }

                    Controls.Button {
                        width: Kirigami.Units.gridUnit * 11
                        text: i18n("Context actions")
                        icon.name: "view-list-details"
                        activeFocusOnTab: true
                        onClicked: root.openSection("launch", root.workspaceId)
                        Accessible.name: text
                    }

                    Controls.Button {
                        width: Kirigami.Units.gridUnit * 11
                        text: i18n("Window layout")
                        icon.name: "window-new"
                        activeFocusOnTab: true
                        onClicked: root.openSection("layout", root.workspaceId)
                        Accessible.name: text
                    }

                    Controls.Button {
                        width: Kirigami.Units.gridUnit * 11
                        text: i18n("Automations")
                        icon.name: "system-run"
                        activeFocusOnTab: true
                        onClicked: root.openSection("automations", root.workspaceId)
                        Accessible.name: text
                    }

                    Controls.Button {
                        width: Kirigami.Units.gridUnit * 11
                        text: i18n("Plugins")
                        icon.name: "plugin"
                        activeFocusOnTab: true
                        onClicked: root.openSection("plugins", "")
                        Accessible.name: text
                    }

                    Controls.Button {
                        width: Kirigami.Units.gridUnit * 11
                        text: i18n("Preferences")
                        icon.name: "configure"
                        activeFocusOnTab: true
                        onClicked: root.openSection("preferences", "")
                        Accessible.name: text
                    }
                }
            }
        }

        SectionHeader {
            Layout.fillWidth: true
            title: i18n("Favorites")
            description: i18n("Shows visible favorites; includes archived ones in Contexts.")

            Controls.ToolButton {
                text: i18n("Ver todos")
                icon.name: "view-list-details"
                activeFocusOnTab: true
                onClicked: root.openContexts()
                Accessible.name: text
            }
        }

        Controls.ScrollView {
            id: favoritesScroll
            objectName: "overviewFavoritesList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            visible: workspaceModel.errorMessage.length === 0
                     && workspaceModel.favoriteWorkspaces.length > 0

            ColumnLayout {
                width: favoritesScroll.availableWidth
                spacing: AppTheme.tightSpacing

                Repeater {
                    id: favoritesRepeater
                    model: workspaceModel.favoriteWorkspaces

                    delegate: Surface {
                        objectName: "overviewFavoriteCard"
                        Layout.fillWidth: true
                        interactive: true
                        Accessible.name: i18n("Context favorito %1", modelData.name)
                        onClicked: root.openContext(modelData.workspaceId)

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: AppTheme.tightSpacing

                            Kirigami.Icon {
                                source: modelData.iconName.length > 0 ? modelData.iconName : "folder"
                                Layout.preferredWidth: Kirigami.Units.iconSizes.medium
                                Layout.preferredHeight: Kirigami.Units.iconSizes.medium
                                Accessible.name: i18n("Icon do context")
                            }

                            Controls.Label {
                                Layout.fillWidth: true
                                text: modelData.name
                                font.weight: Font.DemiBold
                                elide: Text.ElideRight
                                Accessible.name: text
                            }
                        }
                    }
                }
            }
        }

        EmptyState {
            objectName: "overviewNoFavoritesState"
            Layout.fillWidth: true
            visible: workspaceModel.errorMessage.length === 0 && workspaceModel.totalCount > 0
                     && workspaceModel.favoriteWorkspaces.length === 0
            title: i18n("You don't have visible favorites yet")
            message: i18n("Marca um context como favorito ou activa Archiveds em Contexts.")
            actionText: i18n("Ver contexts")
            onActionTriggered: root.openContexts()
        }

        EmptyState {
            objectName: "overviewNoContextsState"
            Layout.fillWidth: true
            visible: workspaceModel.errorMessage.length === 0 && workspaceModel.totalCount === 0
            title: i18n("No contexts yet")
            message: i18n("Create your first context to start organizing your work.")
            actionText: i18n("Ver todos")
            onActionTriggered: root.openContexts()
        }

        EmptyState {
            objectName: "overviewErrorState"
            Layout.fillWidth: true
            visible: workspaceModel.errorMessage.length > 0
            mode: "error"
            title: i18n("Could not display contexts")
            message: workspaceModel.errorMessage
            actionText: i18n("Open contexts")
            onActionTriggered: root.openContexts()
        }

        Surface {
            Layout.fillWidth: true

            ColumnLayout {
                Layout.fillWidth: true
                spacing: AppTheme.tightSpacing

                SectionHeader {
                    Layout.fillWidth: true
                    title: i18n("Estado do compositor")
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: AppTheme.tightSpacing

                    StatusBadge {
                        text: root.backendStatusLabel()
                        severity: activationService.backendStatus === "supported" ? "success"
                                  : activationService.backendStatus === "checking" ? "info"
                                                                                   : "error"
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        visible: activationService.backendStatus !== "checking"
                        text: i18n("Backend: %1", activationService.backendId)
                        color: AppTheme.textSecondary
                        wrapMode: Text.WordWrap
                        Accessible.name: text
                    }

                    Controls.Button {
                        text: i18n("Actualizar")
                        icon.name: "view-refresh"
                        activeFocusOnTab: true
                        onClicked: activationService.refreshBackendStatus()
                        Accessible.name: text
                    }
                }
            }
        }
    }
}
