import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

Kirigami.Page {
    id: root
    title: i18n("Overview do context")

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
            subtitle: i18n("Identidade, estado e configuration do context seleccionado")

            Controls.ToolButton {
                text: i18n("Back")
                icon.name: "go-previous"
                activeFocusOnTab: true
                onClicked: root.navigateBackRequested()
                Accessible.name: text
            }
        }

        Controls.ScrollView {
            id: detailsScroll
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true

            ColumnLayout {
                width: detailsScroll.availableWidth
                spacing: AppTheme.spacing

                Repeater {
                    model: workspaceModel

                    delegate: Loader {
                        Layout.fillWidth: true
                        active: model.workspaceId === root.workspaceId

                        sourceComponent: Component {
                            ColumnLayout {
                                width: parent.width
                                spacing: AppTheme.tightSpacing

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: AppTheme.spacing

                                    Kirigami.Icon {
                                        source: model.iconName.length > 0 ? model.iconName : "folder"
                                        Layout.preferredWidth: Kirigami.Units.iconSizes.large
                                        Layout.preferredHeight: Kirigami.Units.iconSizes.large
                                        Accessible.name: i18n("Icon do context")
                                    }

                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 0

                                        Controls.Label {
                                            Layout.fillWidth: true
                                            text: model.name
                                            font.pixelSize: AppTheme.titleFontSize
                                            font.weight: Font.DemiBold
                                            wrapMode: Text.WordWrap
                                            Accessible.name: text
                                        }

                                        Controls.Label {
                                            Layout.fillWidth: true
                                            text: model.description.length > 0 ? model.description
                                                                               : i18n("No description")
                                            color: AppTheme.textSecondary
                                            wrapMode: Text.WordWrap
                                            Accessible.name: text
                                        }
                                    }

                                    StatusBadge {
                                        text: model.archived ? i18n("Archived") : i18n("Active")
                                        severity: model.archived ? "warning" : "success"
                                    }
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: AppTheme.tightSpacing

                                    Controls.Label {
                                        Layout.fillWidth: true
                                        visible: model.tags.length > 0
                                        text: i18n("Tags: %1", model.tags.join(", "))
                                        color: AppTheme.textSecondary
                                        wrapMode: Text.WordWrap
                                        Accessible.name: text
                                    }

                                    StatusBadge {
                                        visible: model.favorite
                                        text: i18n("Favorite")
                                        severity: "info"
                                    }
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: AppTheme.tightSpacing

                                    Rectangle {
                                        Layout.preferredWidth: Kirigami.Units.gridUnit
                                        Layout.preferredHeight: Kirigami.Units.gridUnit / 2
                                        radius: AppTheme.radius
                                        color: model.accentColor.length > 0 ? model.accentColor
                                                                            : AppTheme.accent
                                        Accessible.name: i18n("Color de destaque do context")
                                    }

                                    Controls.Label {
                                        Layout.fillWidth: true
                                        text: i18n("Color: %1", model.accentColor.length > 0
                                                                 ? model.accentColor
                                                                 : i18n("Predefinida"))
                                        color: AppTheme.textSecondary
                                        wrapMode: Text.WordWrap
                                        Accessible.name: text
                                    }
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: AppTheme.tightSpacing

                                    Controls.Button {
                                        text: i18n("Activate context")
                                        icon.name: "system-run"
                                        activeFocusOnTab: true
                                        enabled: !activationService.active
                                        onClicked: root.activate(model.workspaceId)
                                        Accessible.name: text
                                    }

                                    Controls.Button {
                                        text: i18n("Ver todos")
                                        icon.name: "view-list-details"
                                        activeFocusOnTab: true
                                        onClicked: root.openContexts()
                                        Accessible.name: text
                                    }
                                }

                                SectionHeader {
                                    Layout.fillWidth: true
                                    title: i18n("Estado do compositor")
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: AppTheme.tightSpacing

                                    StatusBadge {
                                        text: root.backendStatusLabel()
                                        severity: activationService.backendStatus === "supported"
                                                  ? "success"
                                                  : activationService.backendStatus === "checking" ? "info"
                                                                                                   : "error"
                                    }

                                    Controls.Label {
                                        Layout.fillWidth: true
                                        visible: activationService.backendStatus !== "checking"
                                        text: i18n("Compositor detectado: %1", activationService.compositor)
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

                                SectionHeader {
                                    Layout.fillWidth: true
                                    title: i18n("Configuration")
                                    description: i18n("Contagens lidas dos modelos da application.")
                                }

                                Controls.Label {
                                    Layout.fillWidth: true
                                    text: i18n("Actions: %1 — Layout profiles: %2 — Automations: %3",
                                               workspaceModel.launchEntries(model.workspaceId).length,
                                               workspaceModel.profiles(model.workspaceId).length,
                                               automationEngine.savedAutomations(model.workspaceId).length)
                                    wrapMode: Text.WordWrap
                                    Accessible.name: text
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: AppTheme.tightSpacing

                                    Controls.Button {
                                        text: i18n("Context actions")
                                        icon.name: "view-list-details"
                                        activeFocusOnTab: true
                                        onClicked: root.openSection("launch", model.workspaceId)
                                        Accessible.name: text
                                    }

                                    Controls.Button {
                                        text: i18n("Window layout")
                                        icon.name: "window-new"
                                        activeFocusOnTab: true
                                        onClicked: root.openSection("layout", model.workspaceId)
                                        Accessible.name: text
                                    }

                                    Controls.Button {
                                        text: i18n("Automations")
                                        icon.name: "system-run"
                                        activeFocusOnTab: true
                                        onClicked: root.openSection("automations", model.workspaceId)
                                        Accessible.name: text
                                    }
                                }
                            }
                        }
                    }
                }

                EmptyState {
                    Layout.fillWidth: true
                    Layout.topMargin: AppTheme.spacing
                    visible: root.workspaceId.length === 0
                    title: i18n("None context seleccionado")
                    message: i18n("Select a context from the list to see its details.")
                    actionText: i18n("Ir para contexts")
                    onActionTriggered: root.openContexts()
                }
            }
        }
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
}
