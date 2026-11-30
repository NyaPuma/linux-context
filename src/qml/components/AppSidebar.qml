import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

Controls.Control {
    id: root

    property string activeSection: "overview"
    property string activeContextSection: "context-overview"
    property string selectedWorkspaceId: ""
    property bool compact: false
    property bool showContextSections: selectedWorkspaceId.length > 0
    property int _modelRev: 0

    signal sectionRequested(string section)
    signal contextSectionRequested(string section)

    Connections {
        target: workspaceModel
        function onDataChanged() { root._modelRev += 1 }
        function onRowsRemoved() { root._modelRev += 1 }
        function onRowsInserted() { root._modelRev += 1 }
        function onModelReset() { root._modelRev += 1 }
    }

    function selectedWorkspaceName() {
        const _rev = root._modelRev
        const id = root.selectedWorkspaceId
        if (id.length === 0)
            return ""
        for (let i = 0; i < workspaceModel.rowCount(); ++i) {
            const idx = workspaceModel.index(i, 0)
            if (String(workspaceModel.data(idx, Qt.UserRole + 1)) === id)
                return String(workspaceModel.data(idx, Qt.UserRole + 2) || "")
        }
        return ""
    }

    function selectedWorkspaceIcon() {
        const _rev = root._modelRev
        const id = root.selectedWorkspaceId
        if (id.length === 0)
            return ""
        for (let i = 0; i < workspaceModel.rowCount(); ++i) {
            const idx = workspaceModel.index(i, 0)
            if (String(workspaceModel.data(idx, Qt.UserRole + 1)) === id)
                return String(workspaceModel.data(idx, Qt.UserRole + 5) || "")
        }
        return ""
    }

    function selectedWorkspaceAccentColor() {
        const _rev = root._modelRev
        const id = root.selectedWorkspaceId
        if (id.length === 0)
            return ""
        for (let i = 0; i < workspaceModel.rowCount(); ++i) {
            const idx = workspaceModel.index(i, 0)
            if (String(workspaceModel.data(idx, Qt.UserRole + 1)) === id)
                return String(workspaceModel.data(idx, Qt.UserRole + 6) || "")
        }
        return ""
    }

    padding: AppTheme.tightSpacing
    Accessible.name: i18n("Navegação lateral")

    background: Rectangle {
        color: AppTheme.surface
        border.color: AppTheme.border
        border.width: 0
        Rectangle {
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            width: 1
            color: AppTheme.border
        }
    }

    contentItem: ColumnLayout {
        spacing: AppTheme.tightSpacing

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: root.compact ? 0 : AppTheme.tightSpacing
            Layout.rightMargin: root.compact ? 0 : AppTheme.tightSpacing
            spacing: AppTheme.tightSpacing

            Kirigami.Icon {
                Layout.alignment: Qt.AlignVCenter | (root.compact ? Qt.AlignHCenter : Qt.AlignLeft)
                Layout.preferredWidth: Kirigami.Units.iconSizes.medium
                Layout.preferredHeight: Kirigami.Units.iconSizes.medium
                source: "preferences-desktop-virtual"
            }

            Controls.Label {
                visible: !root.compact
                Layout.fillWidth: true
                text: i18n("Linux Context")
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: AppTheme.border
        }

        NavButton {
            Layout.fillWidth: true
            compact: root.compact
            text: i18n("Visão geral")
            icon.name: "go-home"
            selected: root.activeSection === "overview"
            onClicked: root.sectionRequested("overview")
        }

        NavButton {
            Layout.fillWidth: true
            compact: root.compact
            text: i18n("Contextos")
            icon.name: "folder"
            selected: root.activeSection === "contexts"
            onClicked: root.sectionRequested("contexts")
        }

        NavButton {
            Layout.fillWidth: true
            compact: root.compact
            text: i18n("Plugins")
            icon.name: "plugins"
            selected: root.activeSection === "plugins"
            onClicked: root.sectionRequested("plugins")
        }

        NavButton {
            Layout.fillWidth: true
            compact: root.compact
            text: i18n("Preferências")
            icon.name: "settings-configure"
            selected: root.activeSection === "preferences"
            onClicked: root.sectionRequested("preferences")
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            visible: root.showContextSections
            color: AppTheme.border
        }

        RowLayout {
            visible: root.showContextSections
            Layout.fillWidth: true
            Layout.leftMargin: root.compact ? 0 : AppTheme.tightSpacing
            Layout.rightMargin: root.compact ? 0 : AppTheme.tightSpacing
            spacing: AppTheme.tightSpacing

            Kirigami.Icon {
                Layout.alignment: Qt.AlignVCenter | (root.compact ? Qt.AlignHCenter : Qt.AlignLeft)
                Layout.preferredWidth: Kirigami.Units.iconSizes.small
                Layout.preferredHeight: Kirigami.Units.iconSizes.small
                source: root.selectedWorkspaceIcon().length > 0 ? root.selectedWorkspaceIcon() : "folder"
                visible: root.compact || root.selectedWorkspaceName().length > 0
            }

            Rectangle {
                visible: root.selectedWorkspaceAccentColor().length > 0 && !root.compact
                Layout.preferredWidth: Kirigami.Units.gridUnit / 2
                Layout.preferredHeight: Kirigami.Units.gridUnit / 2
                radius: width / 2
                color: root.selectedWorkspaceAccentColor()
                Accessible.name: i18n("Cor do contexto")
            }

            Controls.Label {
                visible: !root.compact
                Layout.fillWidth: true
                text: root.selectedWorkspaceName().length > 0
                      ? i18n("Contexto: %1", root.selectedWorkspaceName())
                      : i18n("Contexto")
                font.pixelSize: AppTheme.captionFontSize
                color: AppTheme.textSecondary
                elide: Text.ElideRight
            }
        }

        NavButton {
            Layout.fillWidth: true
            visible: root.showContextSections
            compact: root.compact
            text: i18n("Resumo")
            icon.name: "view-list-details"
            selected: root.activeSection === "context" && root.activeContextSection === "context-overview"
            onClicked: root.contextSectionRequested("context-overview")
        }

        NavButton {
            Layout.fillWidth: true
            visible: root.showContextSections
            compact: root.compact
            text: i18n("Aplicações")
            icon.name: "system-run"
            selected: root.activeSection === "context" && root.activeContextSection === "launch"
            onClicked: root.contextSectionRequested("launch")
        }

        NavButton {
            Layout.fillWidth: true
            visible: root.showContextSections
            compact: root.compact
            text: i18n("Disposição")
            icon.name: "window-new"
            selected: root.activeSection === "context" && root.activeContextSection === "layout"
            onClicked: root.contextSectionRequested("layout")
        }

        NavButton {
            Layout.fillWidth: true
            visible: root.showContextSections
            compact: root.compact
            text: i18n("Automatizações")
            icon.name: "media-playlist-repeat"
            selected: root.activeSection === "context" && root.activeContextSection === "automations"
            onClicked: root.contextSectionRequested("automations")
        }

        Item { Layout.fillHeight: true }
    }
}
