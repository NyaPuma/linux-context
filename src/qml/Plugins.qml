import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.ScrollablePage {
    id: pluginsPage
    title: i18n("Plugins")

    Kirigami.Theme.inherit: false
    Kirigami.Theme.textColor: settingsModel.textColor
    Kirigami.Theme.disabledTextColor: settingsModel.disabledTextColor
    Kirigami.Theme.backgroundColor: settingsModel.backgroundColor
    Kirigami.Theme.highlightColor: settingsModel.highlightColor
    Kirigami.Theme.highlightedTextColor: settingsModel.highlightedTextColor
    Kirigami.Theme.negativeTextColor: settingsModel.negativeTextColor
    Kirigami.Theme.positiveTextColor: settingsModel.positiveTextColor

    Controls.Dialog {
        id: trustDialog
        title: i18n("Confiar em %1", trustDialog.pluginName)
        modal: true
        standardButtons: Controls.Dialog.NoButton
        width: Math.min(pluginsPage.width - Kirigami.Units.largeSpacing * 4, 520)

        property string pluginId: ""
        property string pluginName: ""
        property var pluginCapabilities: []

        ColumnLayout {
            width: parent.width
            spacing: Kirigami.Units.mediumSpacing

            Controls.Label {
                Layout.fillWidth: true
                text: i18n("Confiar apenas em plugins de origem conhecida. Nesta fase a aplicação lê só metadados: nenhum código nativo é carregado ou executado. A confiança fica guardada no teu perfil e pode habilitar capacidades futuras.")
                color: Kirigami.Theme.negativeTextColor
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
                    text: i18n("Cancelar")
                    onClicked: trustDialog.close()
                    Accessible.name: text
                }

                Controls.Button {
                    text: i18n("Confiar")
                    icon.name: "dialog-ok-apply"
                    onClicked: {
                        pluginRegistry.trust(trustDialog.pluginId)
                        trustDialog.close()
                    }
                    Accessible.name: text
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
        spacing: Kirigami.Units.largeSpacing

        Controls.Label {
            Layout.fillWidth: true
            text: i18n("Nesta fase os plugins são apenas metadados declarativos em ficheiros JSON. Nenhum código é carregado ou executado.")
            color: Kirigami.Theme.disabledTextColor
            wrapMode: Text.WordWrap
            Accessible.name: text
        }

        Controls.Label {
            Layout.fillWidth: true
            visible: pluginRegistry.plugins.length === 0
            text: i18n("Não existem manifestos válidos em $XDG_DATA_HOME/linuxcontext/plugins.")
            color: Kirigami.Theme.disabledTextColor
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
                    anchors.margins: Kirigami.Units.largeSpacing
                    spacing: Kirigami.Units.smallSpacing

                    Controls.Label {
                        Layout.fillWidth: true
                        text: modelData.id
                        font.weight: Font.DemiBold
                        wrapMode: Text.WordWrap
                        Accessible.name: text
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        text: i18n("Autor: %1 — Licença: %2", modelData.author, modelData.license)
                        wrapMode: Text.WordWrap
                        Accessible.name: text
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        text: i18n("Versão da API: %1", modelData.apiVersion)
                        wrapMode: Text.WordWrap
                        Accessible.name: text
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        visible: modelData.description.length > 0
                        text: modelData.description
                        color: Kirigami.Theme.disabledTextColor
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
                        text: i18n("Origem: %1", modelData.origin)
                        color: Kirigami.Theme.disabledTextColor
                        elide: Text.ElideMiddle
                        Accessible.name: text
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        text: !modelData.trusted ? i18n("Não confiável — desactivado")
                                                 : (modelData.enabled ? i18n("Confiável e activo")
                                                                      : i18n("Confiável, desactivado"))
                        color: modelData.trusted ? Kirigami.Theme.positiveTextColor
                                                 : Kirigami.Theme.negativeTextColor
                        wrapMode: Text.WordWrap
                        Accessible.name: text
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Kirigami.Units.smallSpacing

                        Controls.Button {
                            visible: !modelData.trusted
                            text: i18n("Confiar...")
                            icon.name: "security-high"
                            onClicked: trustDialog.ask(modelData.id, modelData.name,
                                                        modelData.capabilities)
                            Accessible.name: text
                        }

                        Controls.Button {
                            visible: modelData.trusted
                            text: i18n("Retirar confiança")
                            icon.name: "security-low"
                            onClicked: pluginRegistry.untrust(modelData.id)
                            Accessible.name: text
                        }

                        Controls.CheckBox {
                            text: i18n("Activar plugin")
                            enabled: modelData.trusted
                            checked: modelData.enabled
                            onToggled: pluginRegistry.setEnabled(modelData.id, checked)
                            Accessible.name: text
                        }
                    }
                }
            }
        }
    }
}
