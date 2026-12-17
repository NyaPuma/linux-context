import QtQuick
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

// Text input on a quiet well. `mono` is for machine values (ids, paths, URLs).
Controls.TextField {
    id: root

    property bool mono: false
    property bool invalid: false

    implicitHeight: Math.round(AppTheme.fontSize * 2.1)
    leftPadding: AppTheme.spacing * 1.5
    rightPadding: AppTheme.spacing * 1.5
    verticalAlignment: TextInput.AlignVCenter
    font.pixelSize: AppTheme.captionFontSize * 1.02
    font.family: root.mono ? Kirigami.Theme.fixedWidthFont.family : Qt.application.font.family
    color: AppTheme.textPrimary
    placeholderTextColor: Qt.alpha(AppTheme.textSecondary, 0.75)
    selectionColor: Qt.alpha(AppTheme.accent, 0.35)
    selectedTextColor: AppTheme.textPrimary
    selectByMouse: true
    activeFocusOnTab: true
    hoverEnabled: true

    background: Rectangle {
        radius: AppTheme.radius * 2
        color: root.activeFocus ? AppTheme.surface
                                : root.hovered ? AppTheme.surfaceHover : AppTheme.surfaceAlt
        border.width: root.activeFocus || root.invalid ? 2 : 1
        border.color: root.invalid ? AppTheme.negative
                                   : root.activeFocus ? AppTheme.accent : AppTheme.border

        Behavior on border.color {
            ColorAnimation { duration: Kirigami.Units.shortDuration }
        }
    }
}
