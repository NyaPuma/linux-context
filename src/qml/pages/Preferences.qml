import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.linuxcontext.app

Kirigami.ScrollablePage {
    id: preferencesPage
    title: i18n("Preferências")

    Kirigami.Theme.inherit: false
    Kirigami.Theme.textColor: settingsModel.textColor
    Kirigami.Theme.disabledTextColor: settingsModel.disabledTextColor
    Kirigami.Theme.backgroundColor: settingsModel.backgroundColor
    Kirigami.Theme.highlightColor: settingsModel.highlightColor
    Kirigami.Theme.highlightedTextColor: settingsModel.highlightedTextColor
    Kirigami.Theme.negativeTextColor: settingsModel.negativeTextColor
    Kirigami.Theme.positiveTextColor: settingsModel.positiveTextColor

    ColumnLayout {
        width: preferencesPage.width
        spacing: AppTheme.spacing

        Controls.GroupBox {
            Layout.fillWidth: true
            title: i18n("Aparência")

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: AppTheme.spacing
                spacing: AppTheme.mediumSpacing

                Controls.Label {
                    Layout.fillWidth: true
                    text: i18n("Ajusta o tema, a densidade e a forma como os contextos são apresentados.")
                    color: AppTheme.textSecondary
                    font.pixelSize: AppTheme.captionFontSize
                    wrapMode: Text.WordWrap
                    Accessible.name: text
                }

                Controls.Label {
                    text: i18n("Tema")
                }

                Controls.ComboBox {
                    Layout.fillWidth: true
                    model: settingsModel.themes
                    currentIndex: Math.max(0, model.indexOf(settingsModel.theme))
                    activeFocusOnTab: true
                    onActivated: settingsModel.setTheme(model[index])
                    Accessible.name: i18n("Tema")
                    Accessible.description: i18n("Escolhe o tema da aplicação")
                }

                Controls.Label {
                    text: i18n("Densidade")
                }

                Controls.ComboBox {
                    Layout.fillWidth: true
                    model: settingsModel.densities
                    currentIndex: Math.max(0, model.indexOf(settingsModel.density))
                    activeFocusOnTab: true
                    onActivated: settingsModel.setDensity(model[index])
                    Accessible.name: i18n("Densidade")
                    Accessible.description: i18n("Escolhe a densidade visual da interface")
                }

                Controls.Label {
                    text: i18n("Apresentação dos contextos")
                }

                Controls.ComboBox {
                    Layout.fillWidth: true
                    model: settingsModel.viewModes
                    currentIndex: Math.max(0, model.indexOf(settingsModel.viewMode))
                    activeFocusOnTab: true
                    onActivated: settingsModel.setViewMode(model[index])
                    Accessible.name: i18n("Apresentação dos contextos")
                    Accessible.description: i18n("Escolhe entre lista ou grelha")
                }
            }
        }

        Controls.GroupBox {
            Layout.fillWidth: true
            title: i18n("Acções e atalhos")

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: AppTheme.spacing
                spacing: AppTheme.mediumSpacing

                Controls.Label {
                    Layout.fillWidth: true
                    text: i18n("Controla confirmações e atalhos locais de activação.")
                    color: AppTheme.textSecondary
                    font.pixelSize: AppTheme.captionFontSize
                    wrapMode: Text.WordWrap
                    Accessible.name: text
                }

                Controls.CheckBox {
                    Layout.fillWidth: true
                    text: i18n("Pedir confirmação antes de activar um contexto")
                    checked: settingsModel.confirmBeforeActivate
                    activeFocusOnTab: true
                    onToggled: settingsModel.setConfirmBeforeActivate(checked)
                    Accessible.name: text
                    Accessible.description: i18n("Quando activo, mostra uma pré-visualização antes de activar")
                }

                Controls.Label {
                    Layout.fillWidth: true
                    visible: !settingsModel.confirmBeforeActivate
                    text: i18n("Aviso: sem confirmação, o botão Activar e o atalho executam as acções sem pré-visualizar o comando resolvido (executável, argumentos e directório de trabalho). A validação do lançador continua activa.")
                    color: AppTheme.negative
                    wrapMode: Text.WordWrap
                    Accessible.name: text
                }

                Controls.Label {
                    text: i18n("Atalho para activar o primeiro contexto (ex.: Ctrl+Alt+L)")
                }

                Controls.TextField {
                    id: shortcutField
                    Layout.fillWidth: true
                    text: settingsModel.shortcut
                    placeholderText: i18n("Vazio desactiva o atalho")
                    activeFocusOnTab: true
                    onEditingFinished: {
                        if (!settingsModel.setShortcut(text)) {
                            shortcutMessage.text = i18n("Sequência de teclas inválida.")
                        } else {
                            shortcutMessage.text = ""
                        }
                        text = settingsModel.shortcut
                    }
                    Accessible.name: i18n("Atalho para activar o primeiro contexto")
                    Accessible.description: i18n("Define o atalho local; deixa vazio para desactivar")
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
                    text: i18n("O atalho local actua enquanto a janela da aplicação tiver foco.")
                    color: AppTheme.textSecondary
                    wrapMode: Text.WordWrap
                }
            }
        }

        Controls.GroupBox {
            Layout.fillWidth: true
            title: i18n("Atalhos globais por contexto")
            visible: settingsModel.globalShortcutContexts.length > 0

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: AppTheme.spacing
                spacing: AppTheme.mediumSpacing

                Controls.Label {
                    Layout.fillWidth: true
                    text: i18n("Os atalhos globais funcionam sem foco na aplicação e seguem a confirmação definida acima.")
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
                            placeholderText: i18n("Vazio desactiva")
                            activeFocusOnTab: true
                            onEditingFinished: {
                                if (text.length === 0) {
                                    settingsModel.clearGlobalShortcut(modelData.id)
                                } else {
                                    settingsModel.setGlobalShortcut(modelData.id, text)
                                }
                                // Mostrar sempre o valor que o daemon manteve, não o introduzido.
                                text = modelData.shortcut
                            }
                            Accessible.name: i18n("Atalho global para %1", modelData.name)
                            Accessible.description: i18n("Define o atalho global; deixa vazio para desactivar")
                        }

                        Controls.Button {
                            text: i18n("Limpar")
                            icon.name: "edit-clear"
                            display: Controls.AbstractButton.IconOnly
                            enabled: modelData.shortcut.length > 0
                            activeFocusOnTab: true
                            onClicked: settingsModel.clearGlobalShortcut(modelData.id)
                            Accessible.name: i18n("Limpar atalho global de %1", modelData.name)
                            Accessible.description: enabled ? i18n("Remove o atalho global definido")
                                                            : i18n("Não existe atalho global para limpar")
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
