import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

Kirigami.ScrollablePage {
    id: pluginsPage
    title: i18n("Plugins")

    Controls.Dialog {
        id: trustDialog
        title: i18n("Confiar em %1", trustDialog.pluginName)
        modal: true
        standardButtons: Controls.Dialog.NoButton
        width: Math.min(pluginsPage.width - AppTheme.spacing * 4, 520)

        property string pluginId: ""
        property string pluginName: ""
        property var pluginCapabilities: []

        ColumnLayout {
            width: parent.width
            spacing: AppTheme.mediumSpacing

            Controls.Label {
                Layout.fillWidth: true
                text: i18n("Only trust plugins from known sources. In this phase the application reads only metadata: no native code is loaded or executed. Trust is stored in your profile and may enable future capabilities.")
                color: AppTheme.negative
                wrapMode: Text.WordWrap
                Accessible.name: text
            }

            Controls.Label {
                Layout.fillWidth: true
                text: i18n("Capacidades declaradas: %1", trustDialog.pluginCapabilities.join(", "))
                wrapMode: Text.WordWrap
                Accessible.name: text
            }

            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }

                Controls.Button {
                    text: i18n("Cancel")
                    activeFocusOnTab: true
                    onClicked: trustDialog.close()
                    Accessible.name: text
                }

                Controls.Button {
                    text: i18n("Confiar")
                    icon.name: "dialog-ok-apply"
                    activeFocusOnTab: true
                    onClicked: {
                        pluginRegistry.trust(trustDialog.pluginId)
                        trustDialog.close()
                    }
                    Accessible.name: text
                    Accessible.description: i18n("Confirms trust in this plugin")
                }
            }
        }

        function ask(id, name, capabilities) {
            trustDialog.pluginId = id
            trustDialog.pluginName = name
            trustDialog.pluginCapabilities = capabilities
            trustDialog.open()
        }
    }

    ColumnLayout {
        width: pluginsPage.width
        spacing: AppTheme.spacing

        Controls.Label {
            Layout.fillWidth: true
            text: i18n("In this phase plugins are only declarative metadata in JSON files. No code is loaded or executed.")
            color: AppTheme.textSecondary
            wrapMode: Text.WordWrap
            Accessible.name: text
        }

        Controls.Label {
            Layout.fillWidth: true
            visible: pluginRegistry.plugins.length === 0
            text: i18n("No valid manifests found in $XDG_DATA_HOME/linuxcontext/plugins.")
            color: AppTheme.textSecondary
            wrapMode: Text.WordWrap
            Accessible.name: text
        }

        Repeater {
            model: pluginRegistry.plugins

            delegate: Controls.GroupBox {
                Layout.fillWidth: true
                title: i18n("%1 %2", modelData.name, modelData.version)

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: AppTheme.spacing
                    spacing: AppTheme.tightSpacing

                    Controls.Label {
                        Layout.fillWidth: true
                        text: modelData.id
                        font.weight: Font.DemiBold
                        wrapMode: Text.WordWrap
                        Accessible.name: i18n("Identificador do plugin: %1", modelData.id)
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        visible: modelData.description.length > 0
                        text: modelData.description
                        color: AppTheme.textSecondary
                        wrapMode: Text.WordWrap
                        Accessible.name: text
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        text: i18n("Author: %1 — License: %2 — API version: %3",
                                   modelData.author, modelData.license, modelData.apiVersion)
                        wrapMode: Text.WordWrap
                        Accessible.name: text
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        text: i18n("Origem: %1", modelData.origin)
                        color: AppTheme.textSecondary
                        elide: Text.ElideMiddle
                        Accessible.name: text
                        Accessible.description: i18n("Local do manifesto do plugin")
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        text: i18n("Trust: %1",
                                   !modelData.trusted ? i18n("Not trusted")
                                                      : i18n("Trusted"))
                        color: modelData.trusted ? AppTheme.positive : AppTheme.negative
                        wrapMode: Text.WordWrap
                        Accessible.name: text
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        text: i18n("Activation: %1",
                                   modelData.enabled ? i18n("Active")
                                                     : i18n("Desactivado"))
                        color: modelData.enabled ? AppTheme.positive : AppTheme.textSecondary
                        wrapMode: Text.WordWrap
                        Accessible.name: text
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        text: i18n("Capacidades declaradas: %1", modelData.capabilities.join(", "))
                        wrapMode: Text.WordWrap
                        Accessible.name: text
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        text: i18n("Limitations: declarative metadata only; no code is loaded or executed. Declared capabilities may be used in future phases.")
                        color: AppTheme.textSecondary
                        font.pixelSize: AppTheme.captionFontSize
                        wrapMode: Text.WordWrap
                        Accessible.name: text
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: AppTheme.tightSpacing

                        Controls.Button {
                            visible: !modelData.trusted
                            text: i18n("Confiar...")
                            icon.name: "security-high"
                            activeFocusOnTab: true
                            onClicked: trustDialog.ask(modelData.id, modelData.name,
                                                        modelData.capabilities)
                            Accessible.name: text
                            Accessible.description: i18n("Marks this plugin as trusted after confirmation")
                        }

                        Controls.Button {
                            visible: modelData.trusted
                            text: i18n("Revoke trust")
                            icon.name: "security-low"
                            activeFocusOnTab: true
                            onClicked: pluginRegistry.untrust(modelData.id)
                            Accessible.name: text
                            Accessible.description: i18n("Removes trust and disables the plugin")
                        }

                        Controls.CheckBox {
                            text: i18n("Activate plugin")
                            enabled: modelData.trusted
                            checked: modelData.enabled
                            activeFocusOnTab: true
                            onToggled: pluginRegistry.setEnabled(modelData.id, checked)
                            Accessible.name: text
                            Accessible.description: enabled ? i18n("Enables or disables the trusted plugin")
                                                            : i18n("Trust the plugin before activating it")
                        }
                    }
                }
            }
        }
    }
}
