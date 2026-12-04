import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

Kirigami.ScrollablePage {
    id: preferencesPage
    title: i18n("Preferences")

    ColumnLayout {
        width: preferencesPage.width
        spacing: AppTheme.spacing

        Controls.GroupBox {
            Layout.fillWidth: true
            title: i18n("Appearance")

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: AppTheme.spacing
                spacing: AppTheme.mediumSpacing

                Controls.Label {
                    Layout.fillWidth: true
                    text: i18n("Adjust the theme, density, and how contexts are displayed.")
                    color: AppTheme.textSecondary
                    font.pixelSize: AppTheme.captionFontSize
                    wrapMode: Text.WordWrap
                    Accessible.name: text
                }

                Controls.Label {
                    text: i18n("Theme")
                }

                Controls.ComboBox {
                    objectName: "themePreference"
                    Layout.fillWidth: true
                    model: settingsModel.themes
                    currentIndex: Math.max(0, model.indexOf(settingsModel.theme))
                    activeFocusOnTab: true
                    onActivated: settingsModel.setTheme(model[index])
                    Accessible.name: i18n("Theme")
                    Accessible.description: i18n("Choose the application theme")
                }

                Controls.Label {
                    text: i18n("Density")
                }

                Controls.ComboBox {
                    objectName: "densityPreference"
                    Layout.fillWidth: true
                    model: settingsModel.densities
                    currentIndex: Math.max(0, model.indexOf(settingsModel.density))
                    activeFocusOnTab: true
                    onActivated: settingsModel.setDensity(model[index])
                    Accessible.name: i18n("Density")
                    Accessible.description: i18n("Choose the interface visual density")
                }

                Controls.Label {
                    text: i18n("Context presentation")
                }

                Controls.ComboBox {
                    objectName: "contextViewPreference"
                    Layout.fillWidth: true
                    model: settingsModel.viewModes
                    currentIndex: Math.max(0, model.indexOf(settingsModel.viewMode))
                    activeFocusOnTab: true
                    onActivated: settingsModel.setViewMode(model[index])
                    Accessible.name: i18n("Context presentation")
                    Accessible.description: i18n("Choose between list or grid")
                }
            }
        }

        Controls.GroupBox {
            Layout.fillWidth: true
            title: i18n("Actions and shortcuts")

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: AppTheme.spacing
                spacing: AppTheme.mediumSpacing

                Controls.Label {
                    Layout.fillWidth: true
                    text: i18n("Control confirmations and local activation shortcuts.")
                    color: AppTheme.textSecondary
                    font.pixelSize: AppTheme.captionFontSize
                    wrapMode: Text.WordWrap
                    Accessible.name: text
                }

                Controls.CheckBox {
                    Layout.fillWidth: true
                    text: i18n("Ask for confirmation before activating a context")
                    checked: settingsModel.confirmBeforeActivate
                    activeFocusOnTab: true
                    onToggled: settingsModel.setConfirmBeforeActivate(checked)
                    Accessible.name: text
                    Accessible.description: i18n("When enabled, shows a preview before activating")
                }

                Controls.Label {
                    Layout.fillWidth: true
                    visible: !settingsModel.confirmBeforeActivate
                    text: i18n("Warning: without confirmation, the Activate button and the shortcut run actions without previewing the resolved command (executable, arguments, and working directory). Launcher validation remains active.")
                    color: AppTheme.negative
                    wrapMode: Text.WordWrap
                    Accessible.name: text
                }

                Controls.Label {
                    text: i18n("Shortcut to activate the first context (e.g.: Ctrl+Alt+L)")
                }

                Controls.TextField {
                    id: shortcutField
                    Layout.fillWidth: true
                    text: settingsModel.shortcut
                    placeholderText: i18n("Empty disables the shortcut")
                    activeFocusOnTab: true
                    onEditingFinished: {
                        if (!settingsModel.setShortcut(text)) {
                            shortcutMessage.text = i18n("Invalid key sequence.")
                        } else {
                            shortcutMessage.text = ""
                        }
                        text = settingsModel.shortcut
                    }
                    Accessible.name: i18n("Shortcut to activate the first context")
                    Accessible.description: i18n("Set the local shortcut; leave empty to disable")
                }

                Controls.Label {
                    id: shortcutMessage
                    Layout.fillWidth: true
                    color: AppTheme.negative
                    wrapMode: Text.WordWrap
                    visible: text.length > 0
                }

                Controls.Label {
                    Layout.fillWidth: true
                    text: i18n("The local shortcut works while the application window has focus.")
                    color: AppTheme.textSecondary
                    wrapMode: Text.WordWrap
                }
            }
        }

        Controls.GroupBox {
            Layout.fillWidth: true
            title: i18n("Global shortcuts per context")
            visible: settingsModel.globalShortcutContexts.length > 0

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: AppTheme.spacing
                spacing: AppTheme.mediumSpacing

                Controls.Label {
                    Layout.fillWidth: true
                    text: i18n("Global shortcuts work without application focus and follow the confirmation setting above.")
                    color: AppTheme.textSecondary
                    wrapMode: Text.WordWrap
                }

                Repeater {
                    model: settingsModel.globalShortcutContexts

                    delegate: RowLayout {
                        required property var modelData
                        Layout.fillWidth: true
                        spacing: AppTheme.tightSpacing

                        Controls.Label {
                            Layout.fillWidth: true
                            text: modelData.name
                            elide: Text.ElideRight
                            Accessible.name: text
                        }

                        Controls.TextField {
                            id: globalShortcutField
                            Layout.preferredWidth: Kirigami.Units.gridUnit * 14
                            text: modelData.shortcut
                            placeholderText: i18n("Empty disables")
                            activeFocusOnTab: true
                            onEditingFinished: {
                                if (text.length === 0) {
                                    settingsModel.clearGlobalShortcut(modelData.id)
                                } else {
                                    settingsModel.setGlobalShortcut(modelData.id, text)
                                }
                                // Mostrar sempre o valor que o daemon manteve, not o introduzido.
                                text = modelData.shortcut
                            }
                            Accessible.name: i18n("Global shortcut for %1", modelData.name)
                            Accessible.description: i18n("Set the global shortcut; leave empty to disable")
                        }

                        Controls.Button {
                            text: i18n("Clear")
                            icon.name: "edit-clear"
                            display: Controls.AbstractButton.IconOnly
                            enabled: modelData.shortcut.length > 0
                            activeFocusOnTab: true
                            onClicked: settingsModel.clearGlobalShortcut(modelData.id)
                            Accessible.name: i18n("Clear global shortcut for %1", modelData.name)
                            Accessible.description: enabled ? i18n("Remove the defined global shortcut")
                                                            : i18n("No global shortcut to clear")
                        }
                    }
                }

                Controls.Label {
                    Layout.fillWidth: true
                    visible: settingsModel.globalShortcutError.length > 0
                    text: settingsModel.globalShortcutError
                    color: AppTheme.negative
                    wrapMode: Text.WordWrap
                    Accessible.name: text
                }
            }
        }
    }
}
