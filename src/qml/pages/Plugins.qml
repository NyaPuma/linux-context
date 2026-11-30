import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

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
        width: Math.min(pluginsPage.width - AppTheme.spacing * 4, 520)

        property string pluginId: ""
        property string pluginName: ""
        property var pluginCapabilities: []

        ColumnLayout {
            width: parent.width
            spacing: AppTheme.mediumSpacing

            Controls.Label {
                Layout.fillWidth: true
                text: i18n("Confiar apenas em plugins de origem conhecida. Nesta fase a aplicação lê só metadados: nenhum código nativo é carregado ou executado. A confiança fica guardada no teu perfil e pode habilitar capacidades futuras.")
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
                    text: i18n("Cancelar")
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
                    Accessible.description: i18n("Confirma a confiança neste plugin")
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
            text: i18n("Nesta fase os plugins são apenas metadados declarativos em ficheiros JSON. Nenhum código é carregado ou executado.")
            color: AppTheme.textSecondary
            wrapMode: Text.WordWrap
            Accessible.name: text
        }

        Controls.Label {
            Layout.fillWidth: true
            visible: pluginRegistry.plugins.length === 0
            text: i18n("Não existem manifestos válidos em $XDG_DATA_HOME/linuxcontext/plugins.")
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
                        text: i18n("Autor: %1 — Licença: %2 — Versão da API: %3",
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
                        text: i18n("Confiança: %1",
                                   !modelData.trusted ? i18n("Não confiável")
                                                      : i18n("Confiável"))
                        color: modelData.trusted ? AppTheme.positive : AppTheme.negative
                        wrapMode: Text.WordWrap
                        Accessible.name: text
                    }

                    Controls.Label {
                        Layout.fillWidth: true
                        text: i18n("Activação: %1",
                                   modelData.enabled ? i18n("Activo")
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
                        text: i18n("Limitações: metadados declarativos apenas; nenhum código é carregado ou executado. As capacidades declaradas podem ser usadas em fases futuras.")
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
                            Accessible.description: i18n("Marca este plugin como confiável após confirmação")
                        }

                        Controls.Button {
                            visible: modelData.trusted
                            text: i18n("Retirar confiança")
                            icon.name: "security-low"
                            activeFocusOnTab: true
                            onClicked: pluginRegistry.untrust(modelData.id)
                            Accessible.name: text
                            Accessible.description: i18n("Remove a confiança e desactiva o plugin")
                        }

                        Controls.CheckBox {
                            text: i18n("Activar plugin")
                            enabled: modelData.trusted
                            checked: modelData.enabled
                            activeFocusOnTab: true
                            onToggled: pluginRegistry.setEnabled(modelData.id, checked)
                            Accessible.name: text
                            Accessible.description: enabled ? i18n("Activa ou desactiva o plugin confiável")
                                                            : i18n("Confie no plugin antes de o activar")
                        }
                    }
                }
            }
        }
    }
}
