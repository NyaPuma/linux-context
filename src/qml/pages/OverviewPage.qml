import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

Kirigami.Page {
    id: root
    title: i18n("Visão geral")

    property string workspaceId: ""
    property int favoritesCount: 0

    signal openContext(string contextId)
    signal openContexts()
    signal openSection(string section, string contextId)
    signal navigateBackRequested()

    function updateFavoritesCount() {
        var c = 0
        for (var i = 0; i < favoritesRepeater.count; i++) {
            var item = favoritesRepeater.itemAt(i)
            if (item && item.visible)
                c++
        }
        root.favoritesCount = c
    }

    Connections {
        target: workspaceModel
        function onRowsInserted() { Qt.callLater(root.updateFavoritesCount) }
        function onRowsRemoved() { Qt.callLater(root.updateFavoritesCount) }
        function onModelReset() { Qt.callLater(root.updateFavoritesCount) }
        function onLayoutChanged() { Qt.callLater(root.updateFavoritesCount) }
        function onDataChanged() { Qt.callLater(root.updateFavoritesCount) }
    }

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
            text: i18n("Cria contextos para actividades, projectos e rotinas diferentes.")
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
                    title: i18n("Acesso rápido")
                }

                Flow {
                    Layout.fillWidth: true
                    Layout.preferredHeight: childrenRect.height
                    spacing: AppTheme.tightSpacing

                    Controls.Button {
                        width: Kirigami.Units.gridUnit * 11
                        text: i18n("Os teus contextos")
                        icon.name: "folder"
                        activeFocusOnTab: true
                        onClicked: root.openContexts()
                        Accessible.name: text
                    }

                    Controls.Button {
                        width: Kirigami.Units.gridUnit * 11
                        text: i18n("Acções do contexto")
                        icon.name: "view-list-details"
                        activeFocusOnTab: true
                        onClicked: root.openSection("launch", root.workspaceId)
                        Accessible.name: text
                    }

                    Controls.Button {
                        width: Kirigami.Units.gridUnit * 11
                        text: i18n("Disposição de janelas")
                        icon.name: "window-new"
                        activeFocusOnTab: true
                        onClicked: root.openSection("layout", root.workspaceId)
                        Accessible.name: text
                    }

                    Controls.Button {
                        width: Kirigami.Units.gridUnit * 11
                        text: i18n("Automatizações")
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
                        text: i18n("Preferências")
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
            title: i18n("Favoritos")
            description: i18n("Os contextos marcados como favoritos aparecem aqui.")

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
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            visible: workspaceModel.count > 0 && root.favoritesCount > 0

            ColumnLayout {
                width: favoritesScroll.availableWidth
                spacing: AppTheme.tightSpacing

                Repeater {
                    id: favoritesRepeater
                    model: workspaceModel

                    delegate: Surface {
                        Layout.fillWidth: true
                        visible: model.favorite
                        interactive: true
                        Accessible.name: i18n("Contexto favorito %1", model.name)
                        onClicked: root.openContext(model.workspaceId)

                        Component.onCompleted: Qt.callLater(root.updateFavoritesCount)
                        onVisibleChanged: Qt.callLater(root.updateFavoritesCount)

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: AppTheme.tightSpacing

                            Kirigami.Icon {
                                source: model.iconName.length > 0 ? model.iconName : "folder"
                                Layout.preferredWidth: Kirigami.Units.iconSizes.medium
                                Layout.preferredHeight: Kirigami.Units.iconSizes.medium
                                Accessible.name: i18n("Ícone do contexto")
                            }

                            Controls.Label {
                                Layout.fillWidth: true
                                text: model.name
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
            Layout.fillWidth: true
            visible: workspaceModel.count > 0 && root.favoritesCount === 0
            title: i18n("Ainda não tens contextos favoritos")
            message: i18n("Marca um contexto como favorito para o veres aqui.")
            actionText: i18n("Ver contextos")
            onActionTriggered: root.openContexts()
        }

        EmptyState {
            Layout.fillWidth: true
            visible: workspaceModel.count === 0
            title: i18n("Ainda não existem contextos")
            message: i18n("Cria o primeiro contexto para começares a organizar o teu trabalho.")
            actionText: i18n("Ver todos")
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
