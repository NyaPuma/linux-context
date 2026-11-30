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

    signal sectionRequested(string section)
    signal contextSectionRequested(string section)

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

        Controls.Label {
            visible: root.showContextSections && !root.compact
            Layout.fillWidth: true
            Layout.leftMargin: AppTheme.tightSpacing
            text: i18n("Contexto")
            font.pixelSize: AppTheme.captionFontSize
            color: AppTheme.textSecondary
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
