import QtQuick
import QtQuick.Controls as Controls
import org.linuxcontext.app

// Exclusive choice rendered as wrapping chips. Replaces small ComboBoxes.
Flow {
    id: root

    property var model: []
    property var icons: []
    property int currentIndex: -1

    signal activated(int index)

    spacing: AppTheme.tightSpacing * 1.5

    Accessible.role: Accessible.Grouping

    Repeater {
        model: root.model

        delegate: AutoChip {
            required property int index
            required property var modelData

            radio: true
            text: String(modelData)
            iconName: root.icons && index < root.icons.length ? root.icons[index] : ""
            on: root.currentIndex === index
            onClicked: root.activated(index)
        }
    }
}
