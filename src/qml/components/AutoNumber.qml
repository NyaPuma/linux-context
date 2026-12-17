import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

// Numeric input in display units, with - / + steppers and a unit suffix.
// The owner keeps the source of truth and reacts to valueModified().
RowLayout {
    id: root

    property real value: 0
    property real from: 0
    property real to: 100
    property real step: 1
    property int decimals: 0
    property string suffix
    property string accessibleName

    signal valueModified(real value)

    function format(number) {
        return Number(number).toLocaleString(Qt.locale(), "f", root.decimals)
    }

    function parse(text) {
        try {
            return Number.fromLocaleString(Qt.locale(), text.trim())
        } catch (error) {
            return NaN
        }
    }

    function commit(requested) {
        if (isNaN(requested)) {
            field.text = root.format(root.value)
            return
        }
        const clamped = Math.max(root.from, Math.min(root.to, requested))
        const rounded = Number(clamped.toFixed(root.decimals))
        field.text = root.format(rounded)
        if (rounded !== root.value)
            root.valueModified(rounded)
    }

    spacing: AppTheme.tightSpacing

    AutoButton {
        kind: "ghost"
        iconOnly: true
        iconName: "list-remove"
        text: i18n("Decrease")
        enabled: root.value > root.from
        onClicked: root.commit(root.value - root.step)
    }

    AutoField {
        id: field
        mono: true
        horizontalAlignment: TextInput.AlignHCenter
        Layout.preferredWidth: AppTheme.fontSize * 5
        inputMethodHints: Qt.ImhFormattedNumbersOnly
        Accessible.name: root.accessibleName
        validator: DoubleValidator {
            bottom: root.from
            top: root.to
            decimals: root.decimals
            notation: DoubleValidator.StandardNotation
            locale: Qt.locale().name
        }
        onEditingFinished: root.commit(root.parse(text))
    }

    // Mirror external changes into the field, but never while the person is typing.
    Binding {
        target: field
        property: "text"
        value: root.format(root.value)
        when: !field.activeFocus
        restoreMode: Binding.RestoreNone
    }

    AutoButton {
        kind: "ghost"
        iconOnly: true
        iconName: "list-add"
        text: i18n("Increase")
        enabled: root.value < root.to
        onClicked: root.commit(root.value + root.step)
    }

    Controls.Label {
        visible: root.suffix.length > 0
        text: root.suffix
        color: AppTheme.textSecondary
        font.pixelSize: AppTheme.captionFontSize
        Layout.leftMargin: AppTheme.tightSpacing
    }
}
