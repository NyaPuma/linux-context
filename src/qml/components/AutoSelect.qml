import QtQuick
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

// ComboBox dressed like AutoField. Keeps the full ComboBox API
// (model, textRole, valueRole, currentValue, indexOfValue, activated...).
Controls.ComboBox {
    id: root

    property bool mono: false

    implicitHeight: Math.round(AppTheme.fontSize * 2.1)
    implicitWidth: AppTheme.fontSize * 9
    leftPadding: AppTheme.spacing * 1.5
    rightPadding: AppTheme.spacing * 1.5 + AppTheme.iconSizeSmall + AppTheme.tightSpacing
    font.pixelSize: AppTheme.captionFontSize * 1.02
    font.family: root.mono ? Kirigami.Theme.fixedWidthFont.family : Qt.application.font.family
    activeFocusOnTab: true
    hoverEnabled: true

    delegate: Controls.ItemDelegate {
        id: entry

        required property int index

        width: ListView.view ? ListView.view.width : root.width
        height: Math.round(AppTheme.fontSize * 2)
        highlighted: root.highlightedIndex === entry.index
        leftPadding: AppTheme.spacing * 1.5
        rightPadding: AppTheme.spacing

        contentItem: Controls.Label {
            text: root.textAt(entry.index)
            font: root.font
            color: AppTheme.textPrimary
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
        }

        background: Rectangle {
            radius: AppTheme.radius
            color: entry.highlighted ? AppTheme.surfaceHover : "transparent"

            Rectangle {
                visible: root.currentIndex === entry.index
                width: 3
                height: parent.height * 0.5
                radius: 1.5
                color: AppTheme.accent
                anchors.verticalCenter: parent.verticalCenter
            }
        }
    }

    indicator: Kirigami.Icon {
        x: root.width - width - AppTheme.spacing * 1.5
        y: Math.round((root.height - height) / 2)
        width: AppTheme.iconSizeSmall
        height: AppTheme.iconSizeSmall
        source: "arrow-down"
        isMask: true
        color: AppTheme.textSecondary
    }

    contentItem: Controls.Label {
        text: root.displayText
        font: root.font
        color: AppTheme.textPrimary
        elide: Text.ElideRight
        verticalAlignment: Text.AlignVCenter
    }

    background: Rectangle {
        radius: AppTheme.radius * 2
        color: root.hovered || root.popup.visible ? AppTheme.surfaceHover : AppTheme.surfaceAlt
        border.width: root.visualFocus || root.popup.visible ? 2 : 1
        border.color: root.visualFocus || root.popup.visible ? AppTheme.accent : AppTheme.border

        Behavior on color {
            ColorAnimation { duration: Kirigami.Units.shortDuration }
        }
    }

    popup: Controls.Popup {
        y: root.height + AppTheme.tightSpacing
        width: root.width
        padding: AppTheme.tightSpacing
        implicitHeight: Math.min(contentItem.implicitHeight + padding * 2, Kirigami.Units.gridUnit * 14)

        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: root.popup.visible ? root.delegateModel : null
            currentIndex: root.highlightedIndex
            Controls.ScrollIndicator.vertical: Controls.ScrollIndicator {}
        }

        background: Rectangle {
            radius: AppTheme.radius * 2
            color: AppTheme.surface
            border.width: 1
            border.color: AppTheme.border
        }
    }
}
