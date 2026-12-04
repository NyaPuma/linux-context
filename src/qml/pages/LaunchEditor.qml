import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

Kirigami.Page {
    id: editor
    title: i18n("Context actions")

    property string editingId: ""
    // When set by the wrapper page, preselects this context; empty keeps the ComboBox.
    property string workspaceId: ""

    property var typeIds: ["application", "file", "url"]
    property var typeNames: [i18n("Application (.desktop)"), i18n("Ficheiro ou pasta"), i18n("URL")]

    readonly property bool contextMode: editor.workspaceId.length > 0
    readonly property bool hasUsableContext: editor.contextMode
                                             ? workspaceModel.containsWorkspace(editor.workspaceId)
                                             : workspaceModel.count > 0
    property int _modelRev: 0

    Connections {
        target: workspaceModel
        function onDataChanged() { editor._modelRev += 1 }
        function onRowsRemoved() { editor._modelRev += 1 }
        function onRowsInserted() { editor._modelRev += 1 }
        function onModelReset() { editor._modelRev += 1 }
    }

    function workspaceName() {
        const _rev = editor._modelRev
        const id = editor.workspaceId
        if (id.length === 0)
            return ""
        return String(workspaceModel.workspaceInfo(id).name || "")
    }

    function workspaceIcon() {
        const _rev = editor._modelRev
        const id = editor.workspaceId
        if (id.length === 0)
            return ""
        return String(workspaceModel.workspaceInfo(id).iconName || "")
    }

    function selectWorkspace() {
        if (!editor.contextMode)
            return
        const index = workspaceCombo.indexOfValue(editor.workspaceId)
        if (index >= 0)
            workspaceCombo.currentIndex = index
    }

    function selectedWorkspaceId() {
        if (editor.contextMode)
            return editor.workspaceId
        return workspaceCombo.currentValue !== undefined ? String(workspaceCombo.currentValue) : ""
    }

    function clearForm() {
        editor.editingId = ""
        typeCombo.currentIndex = 0
        desktopField.clear()
        pathField.clear()
        argsField.clear()
        workdirField.clear()
        orderField.value = 0
    }

    function refresh() {
        entryModel.clear()
        const rows = workspaceModel.launchEntries(editor.selectedWorkspaceId())
        for (let index = 0; index < rows.length; ++index) {
            entryModel.append(rows[index])
        }
        workspaceModel.clearError()
    }

    function saveEntry() {
        const argumentsText = argsField.text.trim()
        const argumentList = argumentsText.length > 0
                             ? argumentsText.split(",").map(value => value.trim()).filter(value => value.length > 0)
                             : []
        const type = editor.typeIds[typeCombo.currentIndex]
        const ok = editor.editingId.length > 0
                   ? workspaceModel.updateLaunchEntry(editor.editingId, desktopField.text,
                                                      pathField.text, argumentList, workdirField.text,
                                                      type, orderField.value)
                   : workspaceModel.addLaunchEntry(editor.selectedWorkspaceId(), desktopField.text,
                                                   pathField.text, argumentList, workdirField.text,
                                                   type, orderField.value)
        if (ok) {
            editor.clearForm()
            editor.refresh()
            activationService.showPreview(editor.selectedWorkspaceId())
        }
    }

    ListModel {
        id: entryModel
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: AppTheme.spacing

        RowLayout {
            Layout.fillWidth: true
            spacing: AppTheme.tightSpacing
            visible: editor.contextMode

            Kirigami.Icon {
                Layout.preferredWidth: AppTheme.iconSizeMedium
                Layout.preferredHeight: AppTheme.iconSizeMedium
                source: editor.workspaceIcon().length > 0 ? editor.workspaceIcon() : "folder"
                Accessible.name: i18n("Icon do context")
            }

            Controls.Label {
                Layout.fillWidth: true
                text: editor.workspaceName().length > 0 ? editor.workspaceName() : i18n("Context seleccionado")
                font.weight: Font.DemiBold
                wrapMode: Text.WordWrap
                Accessible.name: text
            }

            StatusBadge {
                visible: editor.contextMode
                text: i18n("Context")
                severity: "info"
            }
        }

        Controls.ComboBox {
            id: workspaceCombo
            Layout.fillWidth: true
            visible: !editor.contextMode
            model: workspaceModel
            textRole: "name"
            valueRole: "workspaceId"
            enabled: editor.hasUsableContext
            onActivated: {
                editor.clearForm()
                editor.refresh()
            }
            Accessible.name: i18n("Context das actions")
        }

        Controls.Label {
            Layout.fillWidth: true
            visible: !editor.hasUsableContext
            text: workspaceModel.totalCount === 0
                  ? i18n("Cria primeiro um context para definir as suas actions.")
                  : i18n("No context is visible. Clear the search or show archived in Contexts.")
            color: AppTheme.textSecondary
            wrapMode: Text.WordWrap
        }

        Controls.ScrollView {
            id: editorScroll
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true

            ColumnLayout {
                width: editorScroll.availableWidth
                spacing: AppTheme.sectionSpacing

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: AppTheme.spacing

                    SectionHeader {
                        Layout.fillWidth: true
                        title: i18n("Action")
                        description: i18n("Define o tipo, o destino e os detalhes da action.")
                    }

                    Controls.Frame {
                        Layout.fillWidth: true

                        ColumnLayout {
                            anchors.fill: parent
                            spacing: AppTheme.spacing

                            GridLayout {
                                Layout.fillWidth: true
                                columns: 2
                                columnSpacing: AppTheme.spacing
                                rowSpacing: AppTheme.tightSpacing

                                Controls.Label {
                                    text: i18n("Tipo")
                                    font.weight: Font.DemiBold
                                }
                                Controls.ComboBox {
                                    id: typeCombo
                                    Layout.fillWidth: true
                                    model: editor.typeNames
                                    enabled: editor.hasUsableContext
                                    Accessible.name: i18n("Action type")
                                }

                                Controls.Label {
                                    visible: editor.typeIds[typeCombo.currentIndex] === "application"
                                    text: i18n("Application")
                                    font.weight: Font.DemiBold
                                }
                                Controls.TextField {
                                    id: desktopField
                                    Layout.fillWidth: true
                                    visible: editor.typeIds[typeCombo.currentIndex] === "application"
                                    placeholderText: i18n("ID .desktop, ex.: org.kde.kate.desktop")
                                    enabled: editor.hasUsableContext
                                    Accessible.name: i18n("Application identifier")
                                }

                                Controls.Label {
                                    visible: editor.typeIds[typeCombo.currentIndex] !== "application"
                                    text: i18n("Destino")
                                    font.weight: Font.DemiBold
                                }
                                Controls.TextField {
                                    id: pathField
                                    Layout.fillWidth: true
                                    visible: editor.typeIds[typeCombo.currentIndex] !== "application"
                                    placeholderText: editor.typeIds[typeCombo.currentIndex] === "url"
                                                     ? i18n("URL http, https, mailto ou file")
                                                     : i18n("Caminho local do ficheiro ou pasta")
                                    enabled: editor.hasUsableContext
                                    Accessible.name: i18n("Caminho ou URL da action")
                                }

                                Controls.Label {
                                    visible: editor.typeIds[typeCombo.currentIndex] === "application"
                                    text: i18n("Argumentos")
                                    font.weight: Font.DemiBold
                                }
                                Controls.TextField {
                                    id: argsField
                                    Layout.fillWidth: true
                                    visible: editor.typeIds[typeCombo.currentIndex] === "application"
                                    placeholderText: i18n("Comma-separated arguments")
                                    enabled: editor.hasUsableContext
                                    Accessible.name: i18n("Argumentos da application")
                                }

                                Controls.Label {
                                    visible: editor.typeIds[typeCombo.currentIndex] === "application"
                                    text: i18n("Pasta de trabalho")
                                    font.weight: Font.DemiBold
                                }
                                Controls.TextField {
                                    id: workdirField
                                    Layout.fillWidth: true
                                    visible: editor.typeIds[typeCombo.currentIndex] === "application"
                                    placeholderText: i18n("Pasta de trabalho (opcional)")
                                    enabled: editor.hasUsableContext
                                    Accessible.name: i18n("Pasta de trabalho")
                                }

                                Controls.Label {
                                    text: i18n("Ordem")
                                    font.weight: Font.DemiBold
                                }
                                Controls.SpinBox {
                                    id: orderField
                                    Layout.fillWidth: true
                                    from: 0
                                    to: 9999
                                    enabled: editor.hasUsableContext
                                    Accessible.name: i18n("Ordem da action")
                                }
                            }

                            Controls.Label {
                                Layout.fillWidth: true
                                visible: workspaceModel.errorMessage.length > 0
                                text: workspaceModel.errorMessage
                                color: AppTheme.negative
                                wrapMode: Text.WordWrap
                                Accessible.name: text
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: AppTheme.tightSpacing

                                Controls.Button {
                                    text: editor.editingId.length > 0 ? i18n("Save changes") : i18n("Add action")
                                    icon.name: "document-save"
                                    enabled: editor.hasUsableContext
                                    onClicked: editor.saveEntry()
                                    Accessible.name: text
                                }

                                Controls.Button {
                                    text: i18n("Clear form")
                                    icon.name: "edit-clear"
                                    onClicked: editor.clearForm()
                                    Accessible.name: text
                                }

                                Item { Layout.fillWidth: true }

                                Controls.Button {
                                    text: i18n("Preview")
                                    icon.name: "view-list-details"
                                    enabled: editor.hasUsableContext
                                    onClicked: activationService.showPreview(editor.selectedWorkspaceId())
                                    Accessible.name: text
                                }
                            }
                        }
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: AppTheme.spacing

                    SectionHeader {
                        Layout.fillWidth: true
                        title: i18n("Configured actions (%1)", entryModel.count)
                        description: i18n("Edita, remove ou reordena as actions do context.")
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        visible: entryModel.count === 0
                        text: i18n("Ainda not existem actions neste context.")
                        color: AppTheme.textSecondary
                        wrapMode: Text.WordWrap
                    }

                    Repeater {
                        model: entryModel

                        delegate: Controls.Frame {
                            id: actionRow
                            required property int index
                            required property string desktopId
                            required property string path
                            required property string type
                            required property int sortOrder
                            Layout.fillWidth: true

                            RowLayout {
                                anchors.fill: parent
                                spacing: AppTheme.tightSpacing

                                Controls.Label {
                                    Layout.fillWidth: true
                                    text: actionRow.sortOrder + ". " + actionRow.type + " — "
                                          + (actionRow.desktopId.length > 0 ? actionRow.desktopId
                                                                             : actionRow.path)
                                    wrapMode: Text.WordWrap
                                    Accessible.name: text
                                }

                                Controls.ToolButton {
                                    text: i18n("Edit action")
                                    icon.name: "document-edit"
                                    display: Controls.AbstractButton.IconOnly
                                    onClicked: {
                                        editor.editingId = entryModel.get(actionRow.index).id
                                        const item = entryModel.get(actionRow.index)
                                        typeCombo.currentIndex = Math.max(0, editor.typeIds.indexOf(item.type))
                                        desktopField.text = item.desktopId
                                        pathField.text = item.path
                                        argsField.text = item.arguments.join(", ")
                                        workdirField.text = item.workingDirectory
                                        orderField.value = item.sortOrder
                                    }
                                    Accessible.name: text
                                }

                                Controls.ToolButton {
                                    text: i18n("Remove action")
                                    icon.name: "list-remove"
                                    display: Controls.AbstractButton.IconOnly
                                    onClicked: {
                                        const id = entryModel.get(actionRow.index).id
                                        if (workspaceModel.removeLaunchEntry(id)) {
                                            if (editor.editingId === id)
                                                editor.clearForm()
                                            editor.refresh()
                                        }
                                    }
                                    Accessible.name: text
                                }
                            }
                        }
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: AppTheme.spacing

                    SectionHeader {
                        Layout.fillWidth: true
                        title: i18n("Preview")
                        description: i18n("Commands resolved before activating the context.")
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        visible: activationService.previewStatus === "empty"
                        text: i18n("Este context not tem actions para preview.")
                        color: AppTheme.textSecondary
                        wrapMode: Text.WordWrap
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        visible: activationService.previewStatus === "error"
                        text: i18n("Could not preview actions: %1",
                                   activationService.previewList.length > 0
                                   ? activationService.previewList[0] : i18n("erro desconhecido"))
                        color: AppTheme.negative
                        wrapMode: Text.WordWrap
                    }

                    Repeater {
                        model: activationService.previewStatus === "ready" ? activationService.previewList : []

                        delegate: Controls.Label {
                            Layout.fillWidth: true
                            text: modelData
                            color: AppTheme.textSecondary
                            wrapMode: Text.WordWrap
                            Accessible.name: text
                        }
                    }
                }
            }
        }
    }

    onWorkspaceIdChanged: editor.selectWorkspace()

    Component.onCompleted: {
        editor.selectWorkspace()
        editor.refresh()
    }
}
