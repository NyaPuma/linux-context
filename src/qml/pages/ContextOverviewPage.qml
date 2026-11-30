import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

Kirigami.Page {
    id: root
    title: i18n("Visão geral do contexto")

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
            return i18n("Backend indisponível")
        case "unsupported":
            return i18n("Backend não suportado")
        case "permission-required":
            return i18n("Permissão necessária")
        default:
            return i18n("Falha no backend")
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
            subtitle: i18n("Identidade, estado e configuração do contexto seleccionado")

            Controls.ToolButton {
                text: i18n("Voltar")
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
                                        Accessible.name: i18n("Ícone do contexto")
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
                                                                               : i18n("Sem descrição")
                                            color: AppTheme.textSecondary
                                            wrapMode: Text.WordWrap
                                            Accessible.name: text
                                        }
                                    }

                                    StatusBadge {
                                        text: model.archived ? i18n("Arquivado") : i18n("Activo")
                                        severity: model.archived ? "warning" : "success"
                                    }
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: AppTheme.tightSpacing

                                    Controls.Label {
                                        Layout.fillWidth: true
                                        visible: model.tags.length > 0
                                        text: i18n("Etiquetas: %1", model.tags.join(", "))
                                        color: AppTheme.textSecondary
                                        wrapMode: Text.WordWrap
                                        Accessible.name: text
                                    }

                                    StatusBadge {
                                        visible: model.favorite
                                        text: i18n("Favorito")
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
                                        Accessible.name: i18n("Cor de destaque do contexto")
                                    }

                                    Controls.Label {
                                        Layout.fillWidth: true
                                        text: i18n("Cor: %1", model.accentColor.length > 0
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
                                        text: i18n("Activar contexto")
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
                                    title: i18n("Configuração")
                                    description: i18n("Contagens lidas dos modelos da aplicação.")
                                }

                                Controls.Label {
                                    Layout.fillWidth: true
                                    text: i18n("Acções: %1 — Perfis de disposição: %2 — Automatizações: %3",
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
                                        text: i18n("Acções do contexto")
                                        icon.name: "view-list-details"
                                        activeFocusOnTab: true
                                        onClicked: root.openSection("launch", model.workspaceId)
                                        Accessible.name: text
                                    }

                                    Controls.Button {
                                        text: i18n("Disposição de janelas")
                                        icon.name: "window-new"
                                        activeFocusOnTab: true
                                        onClicked: root.openSection("layout", model.workspaceId)
                                        Accessible.name: text
                                    }

                                    Controls.Button {
                                        text: i18n("Automatizações")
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
                    icon.name: "folder"
                    title: i18n("Nenhum contexto seleccionado")
                    description: i18n("Escolhe um contexto na lista para ver os detalhes.")
                    actionText: i18n("Ir para contextos")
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
