import QtQml
import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import QtQuick.Dialogs as Dialogs
import org.kde.kirigami as Kirigami

Kirigami.ApplicationWindow {
    id: root

    width: 1080
    height: 720
    minimumWidth: 760
    minimumHeight: 540
    title: i18n("Linux Context")

    // Propagate the chosen theme to every control; the C++ default palette alone
    // is captured before runtime theme changes (e.g. Light set in Preferences).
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

    property bool gridView: settingsModel.viewMode === "Grid"
    property real densityScale: settingsModel.density === "Compact" ? 0.8 : 1
    property real cardWidth: gridView
                             ? Math.max(Kirigami.Units.gridUnit * 20,
                                        workspaceGrid.width / 2 - Kirigami.Units.largeSpacing)
                             : workspaceList.width

    function activateWorkspace(workspaceId) {
        if (settingsModel.confirmBeforeActivate) {
            previewDialog.workspaceId = workspaceId
            previewDialog.confirmActivation = true
            activationService.showPreview(workspaceId)
            previewDialog.open()
        } else {
            activationService.activateWorkspace(workspaceId)
            activationDialog.open()
        }
    }

    Shortcut {
        sequence: settingsModel.shortcut
        enabled: settingsModel.shortcut.length > 0
        onActivated: {
            const firstItem = root.gridView ? workspaceGrid.itemAtIndex(0)
                                            : workspaceList.itemAtIndex(0)
            if (firstItem) {
                root.activateWorkspace(firstItem.workspaceId)
            }
        }
    }

    pageStack.initialPage: Kirigami.Page {
        id: homePage
        title: i18n("Os teus contextos")

        Kirigami.Theme.inherit: false
        Kirigami.Theme.textColor: settingsModel.textColor
        Kirigami.Theme.disabledTextColor: settingsModel.disabledTextColor
        Kirigami.Theme.backgroundColor: settingsModel.backgroundColor
        Kirigami.Theme.highlightColor: settingsModel.highlightColor
        Kirigami.Theme.highlightedTextColor: settingsModel.highlightedTextColor
        Kirigami.Theme.negativeTextColor: settingsModel.negativeTextColor
        Kirigami.Theme.positiveTextColor: settingsModel.positiveTextColor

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
            spacing: Kirigami.Units.largeSpacing * root.densityScale

            RowLayout {
                Layout.fillWidth: true
                spacing: Kirigami.Units.largeSpacing * root.densityScale

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing

                    Controls.Label {
                        text: i18n("Organiza o teu ambiente de trabalho")
                        font.pixelSize: Kirigami.Units.gridUnit * 1.5 * root.densityScale
                        font.weight: Font.DemiBold
                        wrapMode: Text.WordWrap
                    }

                    Controls.Label {
                        text: i18n("Cria contextos para actividades, projectos e rotinas diferentes.")
                        color: Kirigami.Theme.disabledTextColor
                        wrapMode: Text.WordWrap
                    }
                }

                Controls.TextField {
                    id: searchField
                    Layout.fillWidth: true
                    placeholderText: i18n("Pesquisar contextos...")
                    onTextChanged: workspaceModel.setSearchFilter(text)
                    Accessible.name: i18n("Pesquisar contextos")
                    Accessible.description: i18n("Filtra por nome, descrição ou etiquetas")
                }

                Controls.CheckBox {
                    text: i18n("Arquivados")
                    checked: workspaceModel.showArchived
                    onToggled: workspaceModel.showArchived = checked
                    Accessible.name: text
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Kirigami.Units.largeSpacing * root.densityScale

                Controls.Button {
                    text: i18n("Novo contexto")
                    icon.name: "list-add"
                    onClicked: createDialog.open()
                    Accessible.name: text
                }

                Controls.Button {
                    text: i18n("Importar")
                    icon.name: "document-open"
                    onClicked: importDialog.open()
                    Accessible.name: text
                }

                Controls.Button {
                    text: i18n("Preferências")
                    icon.name: "configure"
                    onClicked: pageStack.push(Qt.resolvedUrl("Preferences.qml"))
                    Accessible.name: text
                }

                Controls.Button {
                    text: i18n("Acções do contexto")
                    icon.name: "view-list-details"
                    onClicked: pageStack.push(Qt.resolvedUrl("LaunchEditor.qml"))
                    Accessible.name: text
                }

                Controls.Button {
                    text: i18n("Automatizações")
                    icon.name: "system-run"
                    onClicked: pageStack.push(Qt.resolvedUrl("AutomationEditor.qml"))
                    Accessible.name: text
                }

                Controls.Button {
                    text: i18n("Plugins")
                    icon.name: "plugin"
                    onClicked: pageStack.push(Qt.resolvedUrl("Plugins.qml"))
                    Accessible.name: text
                }

                Item { Layout.fillWidth: true }
            }

            Controls.Label {
                Layout.fillWidth: true
                visible: workspaceModel.errorMessage.length > 0
                text: workspaceModel.errorMessage
                color: Kirigami.Theme.negativeTextColor
                wrapMode: Text.WordWrap
                Accessible.name: text
            }

            Controls.Label {
                Layout.fillWidth: true
                visible: workspaceModel.statusMessage.length > 0
                text: workspaceModel.statusMessage
                color: Kirigami.Theme.positiveTextColor
                wrapMode: Text.WordWrap
                Accessible.name: text
            }

            Controls.Button {
                id: capabilitiesToggle
                Layout.fillWidth: true
                checkable: true
                text: i18n("Capacidades do compositor: %1", homePage.backendStatusLabel())
                icon.name: activationService.backendStatus === "supported" ? "dialog-ok"
                                                                          : "dialog-warning"
                Accessible.name: text
                Accessible.description: i18n("Mostra o estado real do backend de janelas")
            }

            Controls.Label {
                Layout.fillWidth: true
                visible: activationService.layoutStatus.length > 0
                text: activationService.layoutStatus
                color: activationService.layoutStatus.startsWith(i18n("Falha"))
                       ? Kirigami.Theme.negativeTextColor : Kirigami.Theme.positiveTextColor
                wrapMode: Text.WordWrap
                Accessible.name: text
            }

            Controls.Label {
                Layout.fillWidth: true
                visible: activationService.layoutProgress.length > 0
                text: activationService.layoutProgress
                color: Kirigami.Theme.disabledTextColor
                wrapMode: Text.WordWrap
                Accessible.name: text
            }

            Controls.Frame {
                Layout.fillWidth: true
                visible: capabilitiesToggle.checked
                width: parent.width

                ColumnLayout {
                    width: parent.width
                    spacing: Kirigami.Units.smallSpacing

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Kirigami.Units.smallSpacing

                        Controls.BusyIndicator {
                            visible: activationService.backendStatus === "checking"
                            running: visible
                            Accessible.name: i18n("A verificar capacidades")
                        }

                        Controls.Label {
                            Layout.fillWidth: true
                            visible: activationService.backendStatus === "checking"
                            text: i18n("A verificar capacidades do compositor...")
                            color: Kirigami.Theme.disabledTextColor
                            wrapMode: Text.WordWrap
                        }

                        Controls.Label {
                            Layout.fillWidth: true
                            visible: activationService.backendStatus !== "checking"
                            text: i18n("Backend: %1 — %2", activationService.backendId,
                                       homePage.backendStatusLabel())
                            color: activationService.backendStatus === "supported"
                                   ? Kirigami.Theme.positiveTextColor
                                   : Kirigami.Theme.negativeTextColor
                            wrapMode: Text.WordWrap
                            Accessible.name: text
                        }

                        Controls.Button {
                            text: i18n("Actualizar")
                            icon.name: "view-refresh"
                            onClicked: activationService.refreshBackendStatus()
                            Accessible.name: text
                        }
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        visible: activationService.backendStatus !== "checking"
                        text: i18n("Compositor detectado: %1", activationService.compositor)
                        color: Kirigami.Theme.disabledTextColor
                        wrapMode: Text.WordWrap
                        Accessible.name: text
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        visible: activationService.backendStatus !== "checking"
                                 && activationService.backendStatus !== "supported"
                                 && activationService.backendMessage.length > 0
                        text: activationService.backendMessage
                        color: Kirigami.Theme.negativeTextColor
                        wrapMode: Text.WordWrap
                        Accessible.name: text
                    }

                    Repeater {
                        model: activationService.backendStatus === "supported"
                               ? activationService.backendCapabilities : []

                        delegate: RowLayout {
                            Layout.fillWidth: true
                            spacing: Kirigami.Units.smallSpacing

                            Controls.Label {
                                Layout.fillWidth: true
                                text: modelData.name
                                wrapMode: Text.WordWrap
                                Accessible.name: text
                            }

                            Controls.Label {
                                text: modelData.supported ? i18n("Suportada") : i18n("Não suportada")
                                color: modelData.supported ? Kirigami.Theme.positiveTextColor
                                                           : Kirigami.Theme.disabledTextColor
                                Accessible.name: text
                            }
                        }
                    }
                }
            }

            Controls.Label {
                Layout.fillWidth: true
                visible: workspaceModel.count === 0
                text: searchField.text.length > 0
                      ? i18n("Nenhum contexto corresponde à pesquisa.")
                      : i18n("Ainda não existem contextos. Cria o primeiro para começares a organizar o teu trabalho.")
                color: Kirigami.Theme.disabledTextColor
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                wrapMode: Text.WordWrap
                Layout.fillHeight: true
                Accessible.name: text
            }

            Component {
                id: workspaceCardComponent

                Controls.Frame {
                    id: workspaceCard
                    required property string workspaceId
                    required property string name
                    required property string description
                    required property string iconName
                    required property string accentColor
                    required property var tags
                    required property bool favorite
                    required property bool archived

                    width: root.cardWidth
                    padding: Kirigami.Units.largeSpacing * root.densityScale
                    Accessible.name: i18n("Contexto %1", workspaceCard.name)
                    Accessible.description: workspaceCard.description

                    function activate() {
                        root.activateWorkspace(workspaceCard.workspaceId)
                    }

                    function captureLayout() {
                        activationService.captureWorkspaceLayout(workspaceCard.workspaceId)
                    }

                    function restoreLayout() {
                        activationService.restoreWorkspaceLayout(workspaceCard.workspaceId)
                    }

                    function toggleFavorite() {
                        workspaceModel.toggleFavorite(workspaceCard.workspaceId)
                    }

                    function duplicate() {
                        workspaceModel.duplicateWorkspace(workspaceCard.workspaceId)
                    }

                    function toggleArchive() {
                        workspaceModel.archiveWorkspace(workspaceCard.workspaceId,
                                                        !workspaceCard.archived)
                    }

                    function requestRemoval() {
                        removeDialog.workspaceId = workspaceCard.workspaceId
                        removeDialog.workspaceName = workspaceCard.name
                        removeDialog.open()
                    }

                    Controls.Menu {
                        id: workspaceMenu
                        Accessible.name: i18n("Acções rápidas do contexto %1", workspaceCard.name)

                        Controls.MenuItem {
                            text: i18n("Activar contexto")
                            icon.name: "system-run"
                            activeFocusOnTab: true
                            Accessible.name: text
                            onTriggered: workspaceCard.activate()
                        }

                        Controls.MenuItem {
                            text: i18n("Capturar janelas")
                            icon.name: "window-new"
                            activeFocusOnTab: true
                            Accessible.name: text
                            onTriggered: workspaceCard.captureLayout()
                        }

                        Controls.MenuItem {
                            text: i18n("Repor janelas")
                            icon.name: "edit-undo"
                            activeFocusOnTab: true
                            Accessible.name: text
                            onTriggered: workspaceCard.restoreLayout()
                        }

                        Controls.MenuItem {
                            text: workspaceCard.favorite ? i18n("Remover dos favoritos")
                                                         : i18n("Adicionar aos favoritos")
                            icon.name: workspaceCard.favorite ? "star" : "star-outline"
                            activeFocusOnTab: true
                            Accessible.name: text
                            onTriggered: workspaceCard.toggleFavorite()
                        }

                        Controls.MenuItem {
                            text: i18n("Duplicar")
                            icon.name: "edit-copy"
                            activeFocusOnTab: true
                            Accessible.name: text
                            onTriggered: workspaceCard.duplicate()
                        }

                        Controls.MenuItem {
                            text: workspaceCard.archived ? i18n("Restaurar") : i18n("Arquivar")
                            icon.name: workspaceCard.archived ? "edit-undo" : "archive"
                            activeFocusOnTab: true
                            Accessible.name: text
                            onTriggered: workspaceCard.toggleArchive()
                        }

                        Controls.MenuItem {
                            text: i18n("Remover")
                            icon.name: "edit-delete"
                            activeFocusOnTab: true
                            Accessible.name: text
                            onTriggered: workspaceCard.requestRemoval()
                        }
                    }

                    Controls.ContextMenu.menu: workspaceMenu

                    RowLayout {
                        anchors.fill: parent
                        spacing: Kirigami.Units.largeSpacing * root.densityScale

                        Rectangle {
                            Layout.fillHeight: true
                            Layout.preferredWidth: Kirigami.Units.smallSpacing
                            color: workspaceCard.accentColor.length > 0
                                   ? workspaceCard.accentColor : Kirigami.Theme.highlightColor
                            radius: Kirigami.Units.smallSpacing / 2
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: Kirigami.Units.smallSpacing

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: Kirigami.Units.smallSpacing

                                Kirigami.Icon {
                                    source: workspaceCard.iconName.length > 0
                                            ? workspaceCard.iconName : "folder"
                                    Layout.preferredWidth: Kirigami.Units.iconSizes.medium
                                    Layout.preferredHeight: Kirigami.Units.iconSizes.medium
                                    Accessible.name: i18n("Ícone do contexto")
                                }

                                Controls.Label {
                                    Layout.fillWidth: true
                                    text: workspaceCard.favorite
                                          ? "★ " + workspaceCard.name
                                          : workspaceCard.name
                                    font.weight: Font.DemiBold
                                    font.pixelSize: Kirigami.Units.gridUnit * root.densityScale
                                    elide: Text.ElideRight
                                    Accessible.name: text
                                }
                            }

                            Controls.Label {
                                Layout.fillWidth: true
                                text: workspaceCard.description.length > 0
                                      ? workspaceCard.description
                                      : i18n("Sem descrição")
                                color: Kirigami.Theme.disabledTextColor
                                wrapMode: Text.WordWrap
                            }

                            Controls.Label {
                                Layout.fillWidth: true
                                visible: workspaceCard.tags.length > 0
                                text: workspaceCard.tags.join(", ")
                                color: Kirigami.Theme.disabledTextColor
                                font.pixelSize: 12
                                elide: Text.ElideRight
                            }
                        }

                        Controls.ToolButton {
                            id: quickActionsButton
                            text: i18n("Acções rápidas")
                            icon.name: "application-menu"
                            display: Controls.AbstractButton.IconOnly
                            activeFocusOnTab: true
                            Accessible.name: text
                            Accessible.description: i18n("Abre o menu de acções do contexto")
                            onClicked: workspaceMenu.popup(quickActionsButton,
                                                           Qt.point(0, quickActionsButton.height))
                            Controls.ToolTip.visible: hovered
                            Controls.ToolTip.text: text
                        }

                        Controls.ToolButton {
                            text: i18n("Subir")
                            icon.name: "go-up"
                            display: Controls.AbstractButton.IconOnly
                            activeFocusOnTab: true
                            Accessible.name: text
                            enabled: searchField.text.length === 0 && !workspaceModel.showArchived
                            onClicked: workspaceModel.moveWorkspace(workspaceCard.workspaceId, -1)
                            Controls.ToolTip.visible: hovered
                            Controls.ToolTip.text: i18n("Mover para cima")
                        }

                        Controls.ToolButton {
                            text: i18n("Descer")
                            icon.name: "go-down"
                            display: Controls.AbstractButton.IconOnly
                            activeFocusOnTab: true
                            Accessible.name: text
                            enabled: searchField.text.length === 0 && !workspaceModel.showArchived
                            onClicked: workspaceModel.moveWorkspace(workspaceCard.workspaceId, 1)
                            Controls.ToolTip.visible: hovered
                            Controls.ToolTip.text: i18n("Mover para baixo")
                        }

                        Controls.ToolButton {
                            text: i18n("Favorito")
                            icon.name: workspaceCard.favorite ? "star" : "star-outline"
                            display: Controls.AbstractButton.IconOnly
                            activeFocusOnTab: true
                            Accessible.name: text
                            onClicked: workspaceCard.toggleFavorite()
                            Controls.ToolTip.visible: hovered
                            Controls.ToolTip.text: i18n("Alternar favorito")
                        }

                        Controls.ToolButton {
                            text: i18n("Editar")
                            icon.name: "document-edit"
                            display: Controls.AbstractButton.IconOnly
                            activeFocusOnTab: true
                            Accessible.name: text
                            onClicked: editDialog.openFor(workspaceCard.workspaceId,
                                                          workspaceCard.name,
                                                          workspaceCard.description,
                                                          workspaceCard.tags,
                                                          workspaceCard.iconName,
                                                          workspaceCard.accentColor)
                            Controls.ToolTip.visible: hovered
                            Controls.ToolTip.text: i18n("Editar contexto")
                        }

                        Controls.ToolButton {
                            text: i18n("Duplicar")
                            icon.name: "edit-copy"
                            display: Controls.AbstractButton.IconOnly
                            activeFocusOnTab: true
                            Accessible.name: text
                            onClicked: workspaceCard.duplicate()
                            Controls.ToolTip.visible: hovered
                            Controls.ToolTip.text: i18n("Duplicar contexto")
                        }

                        Controls.ToolButton {
                            text: i18n("Exportar")
                            icon.name: "document-save-as"
                            display: Controls.AbstractButton.IconOnly
                            activeFocusOnTab: true
                            Accessible.name: text
                            onClicked: {
                                exportDialog.workspaceId = workspaceCard.workspaceId
                                exportDialog.open()
                            }
                            Controls.ToolTip.visible: hovered
                            Controls.ToolTip.text: i18n("Exportar contexto")
                        }

                        Controls.ToolButton {
                            text: i18n("Pré-visualizar acções")
                            icon.name: "view-list-details"
                            display: Controls.AbstractButton.IconOnly
                            activeFocusOnTab: true
                            Accessible.name: text
                            onClicked: {
                                previewDialog.workspaceId = workspaceCard.workspaceId
                                previewDialog.confirmActivation = false
                                activationService.showPreview(workspaceCard.workspaceId)
                                previewDialog.open()
                            }
                            Controls.ToolTip.visible: hovered
                            Controls.ToolTip.text: text
                        }

                        Controls.ToolButton {
                            text: i18n("Activar contexto")
                            icon.name: "system-run"
                            display: Controls.AbstractButton.IconOnly
                            activeFocusOnTab: true
                            Accessible.name: text
                            onClicked: workspaceCard.activate()
                            Controls.ToolTip.visible: hovered
                            Controls.ToolTip.text: text
                        }

                        Controls.ToolButton {
                            text: i18n("Capturar janelas")
                            icon.name: "window-new"
                            display: Controls.AbstractButton.IconOnly
                            activeFocusOnTab: true
                            Accessible.name: text
                            onClicked: workspaceCard.captureLayout()
                            Controls.ToolTip.visible: hovered
                            Controls.ToolTip.text: i18n("Guarda a disposição actual das janelas")
                        }

                        Controls.ToolButton {
                            text: i18n("Repor janelas")
                            icon.name: "edit-undo"
                            display: Controls.AbstractButton.IconOnly
                            activeFocusOnTab: true
                            Accessible.name: text
                            onClicked: workspaceCard.restoreLayout()
                            Controls.ToolTip.visible: hovered
                            Controls.ToolTip.text: i18n("Repõe a disposição guardada, se existir")
                        }

                        Controls.ToolButton {
                            text: i18n("Editar disposição")
                            icon.name: "document-edit"
                            display: Controls.AbstractButton.IconOnly
                            activeFocusOnTab: true
                            Accessible.name: text
                            onClicked: pageStack.push(Qt.resolvedUrl("LayoutEditor.qml"),
                                                      {"workspaceId": workspaceCard.workspaceId})
                            Controls.ToolTip.visible: hovered
                            Controls.ToolTip.text: i18n("Edita regras, perfis e correspondências")
                        }

                        Controls.ToolButton {
                            text: workspaceCard.archived ? i18n("Restaurar") : i18n("Arquivar")
                            icon.name: workspaceCard.archived ? "edit-undo" : "archive"
                            display: Controls.AbstractButton.IconOnly
                            activeFocusOnTab: true
                            Accessible.name: text
                            onClicked: workspaceCard.toggleArchive()
                            Controls.ToolTip.visible: hovered
                            Controls.ToolTip.text: text
                        }

                        Controls.ToolButton {
                            text: i18n("Remover")
                            icon.name: "edit-delete"
                            display: Controls.AbstractButton.IconOnly
                            activeFocusOnTab: true
                            Accessible.name: text
                            onClicked: workspaceCard.requestRemoval()
                            Controls.ToolTip.visible: hovered
                            Controls.ToolTip.text: i18n("Remover contexto")
                        }
                    }
                }
            }

            ListView {
                id: workspaceList
                Layout.fillWidth: true
                Layout.fillHeight: true
                visible: workspaceModel.count > 0 && !root.gridView
                model: workspaceModel
                delegate: workspaceCardComponent
                clip: true
                spacing: Kirigami.Units.mediumSpacing * root.densityScale
                focus: !root.gridView
                keyNavigationEnabled: true
                Accessible.name: i18n("Lista de contextos")
            }

            GridView {
                id: workspaceGrid
                Layout.fillWidth: true
                Layout.fillHeight: true
                visible: workspaceModel.count > 0 && root.gridView
                model: workspaceModel
                delegate: workspaceCardComponent
                cellWidth: root.cardWidth
                cellHeight: Kirigami.Units.gridUnit * 9 * root.densityScale
                clip: true
                focus: root.gridView
                keyNavigationEnabled: true
                Accessible.name: i18n("Grelha de contextos")
            }

            Controls.Label {
                Layout.fillWidth: true
                text: i18n("Os contextos podem ser editados, duplicados, ordenados, marcados como favoritos, arquivados, pesquisados, importados, exportados e activados. A captura e reposição de janelas funcionam em Plasma Wayland com KWin 6 e backend validado; noutros ambientes são recusadas com estado explícito.")
                color: Kirigami.Theme.disabledTextColor
                font.pixelSize: Math.max(Kirigami.Units.gridUnit * 0.75, 10)
                wrapMode: Text.WordWrap
                Accessible.name: text
            }
        }
    }

    Controls.Dialog {
        id: createDialog
        title: i18n("Criar contexto")
        modal: true
        standardButtons: Controls.Dialog.NoButton
        width: Math.min(root.width - Kirigami.Units.largeSpacing * 4, 520)

        ColumnLayout {
            width: parent.width
            spacing: Kirigami.Units.mediumSpacing

            Controls.Label {
                text: i18n("Nome")
            }

            Controls.TextField {
                id: nameField
                Layout.fillWidth: true
                placeholderText: i18n("Ex.: Desenvolvimento")
                onAccepted: createDialog.createWorkspace()
                Accessible.name: i18n("Nome do contexto")
            }

            Controls.Label {
                text: i18n("Descrição (opcional)")
            }

            Controls.TextArea {
                id: descriptionField
                Layout.fillWidth: true
                Layout.preferredHeight: Kirigami.Units.gridUnit * 5
                placeholderText: i18n("Aplicações, projectos e tarefas deste contexto")
                wrapMode: TextEdit.Wrap
                Accessible.name: i18n("Descrição do contexto")
            }

            Controls.Label {
                Layout.fillWidth: true
                visible: workspaceModel.errorMessage.length > 0
                text: workspaceModel.errorMessage
                color: Kirigami.Theme.negativeTextColor
                wrapMode: Text.WordWrap
                Accessible.name: text
            }

            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }

                Controls.Button {
                    text: i18n("Cancelar")
                    onClicked: createDialog.close()
                    Accessible.name: text
                }

                Controls.Button {
                    text: i18n("Criar")
                    icon.name: "dialog-ok-apply"
                    enabled: nameField.text.trim().length > 0
                    onClicked: createDialog.createWorkspace()
                    Accessible.name: text
                }
            }
        }

        function createWorkspace() {
            if (workspaceModel.createWorkspace(nameField.text, descriptionField.text)) {
                nameField.clear()
                descriptionField.clear()
                createDialog.close()
            }
        }

        onOpened: {
            workspaceModel.clearError()
            nameField.forceActiveFocus()
        }
    }

    Controls.Dialog {
        id: editDialog
        title: i18n("Editar contexto")
        modal: true
        standardButtons: Controls.Dialog.NoButton
        width: Math.min(root.width - Kirigami.Units.largeSpacing * 4, 520)

        property string workspaceId: ""

        ColumnLayout {
            width: parent.width
            spacing: Kirigami.Units.mediumSpacing

            Controls.Label {
                text: i18n("Nome")
            }

            Controls.TextField {
                id: editNameField
                Layout.fillWidth: true
                onAccepted: editDialog.save()
                Accessible.name: i18n("Nome do contexto")
            }

            Controls.Label {
                text: i18n("Descrição (opcional)")
            }

            Controls.TextArea {
                id: editDescriptionField
                Layout.fillWidth: true
                Layout.preferredHeight: Kirigami.Units.gridUnit * 5
                wrapMode: TextEdit.Wrap
                Accessible.name: i18n("Descrição do contexto")
            }

            Controls.Label {
                text: i18n("Ícone (nome do tema, ex.: folder)")
            }

            Controls.TextField {
                id: editIconField
                Layout.fillWidth: true
                placeholderText: i18n("Ex.: applications-games")
                onAccepted: editDialog.save()
                Accessible.name: i18n("Ícone do contexto")
            }

            Controls.Label {
                text: i18n("Cor de destaque (#RRGGBB ou #RRGGBBAA)")
            }

            Controls.TextField {
                id: editColorField
                Layout.fillWidth: true
                placeholderText: i18n("Ex.: #3daee9")
                onAccepted: editDialog.save()
                Accessible.name: i18n("Cor de destaque do contexto")
                Accessible.description: i18n("Hexadecimal com seis ou oito dígitos")
            }

            Controls.Label {
                text: i18n("Etiquetas (separadas por vírgula)")
            }

            Controls.TextField {
                id: editTagsField
                Layout.fillWidth: true
                placeholderText: i18n("Ex.: foco, código")
                onAccepted: editDialog.save()
                Accessible.name: i18n("Etiquetas do contexto")
            }

            Controls.Label {
                Layout.fillWidth: true
                visible: workspaceModel.errorMessage.length > 0
                text: workspaceModel.errorMessage
                color: Kirigami.Theme.negativeTextColor
                wrapMode: Text.WordWrap
                Accessible.name: text
            }

            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }

                Controls.Button {
                    text: i18n("Cancelar")
                    onClicked: editDialog.close()
                    Accessible.name: text
                }

                Controls.Button {
                    text: i18n("Guardar")
                    icon.name: "document-save"
                    enabled: editNameField.text.trim().length > 0
                    onClicked: editDialog.save()
                    Accessible.name: text
                }
            }
        }

        function openFor(id, name, description, tags, iconName, accentColor) {
            workspaceModel.clearError()
            editDialog.workspaceId = id
            editNameField.text = name
            editDescriptionField.text = description
            editIconField.text = iconName
            editColorField.text = accentColor
            editTagsField.text = tags.join(", ")
            editDialog.open()
        }

        function save() {
            if (workspaceModel.updateWorkspace(editDialog.workspaceId,
                                               editNameField.text,
                                               editDescriptionField.text,
                                               editTagsField.text.split(","),
                                               editIconField.text,
                                               editColorField.text)) {
                editDialog.close()
            }
        }

        onOpened: editNameField.forceActiveFocus()
    }

    Dialogs.FileDialog {
        id: importDialog
        title: i18n("Importar contexto")
        nameFilters: [i18n("Ficheiros JSON (*.json)")]
        onAccepted: workspaceModel.importWorkspaceFromFile(selectedFile)
    }

    Dialogs.FileDialog {
        id: exportDialog
        title: i18n("Exportar contexto")
        fileMode: Dialogs.FileDialog.SaveFile
        nameFilters: [i18n("Ficheiros JSON (*.json)")]
        property string workspaceId: ""
        onAccepted: workspaceModel.exportWorkspaceToFile(exportDialog.workspaceId, selectedFile)
    }

    Controls.Dialog {
        id: removeDialog
        title: i18n("Remover contexto")
        modal: true
        standardButtons: Controls.Dialog.NoButton
        width: Math.min(root.width - Kirigami.Units.largeSpacing * 4, 520)

        property string workspaceId: ""
        property string workspaceName: ""

        ColumnLayout {
            width: parent.width
            spacing: Kirigami.Units.mediumSpacing

            Controls.Label {
                Layout.fillWidth: true
                text: i18n("Vais remover o contexto '%1' e todas as suas acções, disposições e automatizações. Esta operação não pode ser anulada.",
                           removeDialog.workspaceName)
                wrapMode: Text.WordWrap
                Accessible.name: text
            }

            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }

                Controls.Button {
                    text: i18n("Cancelar")
                    onClicked: removeDialog.close()
                    Accessible.name: text
                }

                Controls.Button {
                    text: i18n("Remover")
                    icon.name: "edit-delete"
                    onClicked: {
                        workspaceModel.removeWorkspace(removeDialog.workspaceId)
                        removeDialog.close()
                    }
                    Accessible.name: text
                }
            }
        }
    }

    Controls.Dialog {
        id: previewDialog
        title: previewDialog.confirmActivation ? i18n("Confirmar acções")
                                               : i18n("Pré-visualização das acções")
        modal: true
        standardButtons: Controls.Dialog.NoButton
        width: Math.min(root.width - Kirigami.Units.largeSpacing * 4, 600)
        height: Math.min(root.height - Kirigami.Units.largeSpacing * 4, 480)

        property string workspaceId: ""
        property bool confirmActivation: false

        ColumnLayout {
            anchors.fill: parent
            spacing: Kirigami.Units.smallSpacing

            Controls.Label {
                Layout.fillWidth: true
                visible: activationService.previewStatus === "error"
                text: i18n("Não foi possível pré-visualizar as acções: %1",
                           activationService.previewList.length > 0
                           ? activationService.previewList[0] : i18n("erro desconhecido"))
                color: Kirigami.Theme.negativeTextColor
                wrapMode: Text.WordWrap
                Accessible.name: text
            }

            Controls.Label {
                Layout.fillWidth: true
                visible: activationService.previewStatus === "empty"
                text: i18n("Este contexto não tem acções para pré-visualizar.")
                color: Kirigami.Theme.disabledTextColor
                wrapMode: Text.WordWrap
                Accessible.name: text
            }

            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                visible: activationService.previewStatus === "ready"
                model: activationService.previewList
                clip: true
                spacing: Kirigami.Units.smallSpacing
                focus: true
                keyNavigationEnabled: true
                Accessible.name: i18n("Acções do contexto")

                delegate: Controls.Label {
                    width: ListView.view.width
                    text: modelData
                    wrapMode: Text.WordWrap
                    Accessible.name: text
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }

                Controls.Button {
                    visible: !previewDialog.confirmActivation
                    text: i18n("Fechar")
                    onClicked: previewDialog.close()
                    Accessible.name: text
                }

                Controls.Button {
                    visible: previewDialog.confirmActivation
                    text: i18n("Cancelar")
                    onClicked: previewDialog.close()
                    Accessible.name: text
                }

                Controls.Button {
                    visible: previewDialog.confirmActivation
                    text: i18n("Executar acções")
                    icon.name: "system-run"
                    enabled: activationService.previewStatus === "ready" && !activationService.active
                    Accessible.name: text
                    onClicked: {
                        previewDialog.close()
                        activationService.activateWorkspace(previewDialog.workspaceId)
                        activationDialog.open()
                    }
                }
            }
        }
    }

    Controls.Dialog {
        id: activationDialog
        title: i18n("Resultados da activação")
        modal: true
        standardButtons: Controls.Dialog.Close
        width: Math.min(root.width - Kirigami.Units.largeSpacing * 4, 600)
        height: Math.min(root.height - Kirigami.Units.largeSpacing * 4, 480)

        ColumnLayout {
            anchors.fill: parent
            spacing: Kirigami.Units.smallSpacing

            RowLayout {
                Layout.fillWidth: true
                visible: activationService.active && activationService.resultList.length === 0

                Controls.BusyIndicator {
                    running: visible
                    Accessible.name: i18n("A activar contexto")
                }

                Controls.Label {
                    Layout.fillWidth: true
                    text: i18n("A activar as acções do contexto...")
                    color: Kirigami.Theme.disabledTextColor
                    wrapMode: Text.WordWrap
                    Accessible.name: text
                }
            }

            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                visible: activationService.resultList.length > 0
                model: activationService.resultList
                clip: true
                spacing: Kirigami.Units.smallSpacing
                focus: true
                keyNavigationEnabled: true
                Accessible.name: i18n("Resultados da activação")

                delegate: Controls.Label {
                    width: ListView.view.width
                    text: modelData
                    wrapMode: Text.WordWrap
                    Accessible.name: text
                }
            }

            Controls.Label {
                Layout.fillWidth: true
                visible: !activationService.active && activationService.resultList.length > 0
                text: i18n("Activação terminada. Cada linha indica sucesso ou falha.")
                color: Kirigami.Theme.disabledTextColor
                wrapMode: Text.WordWrap
                Accessible.name: text
            }

            Controls.Button {
                Layout.alignment: Qt.AlignRight
                text: i18n("Cancelar")
                icon.name: "dialog-cancel"
                enabled: activationService.active
                onClicked: activationService.cancelActivation()
                Accessible.name: text
            }
        }
    }
}
