import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.linuxcontext.app

Controls.Frame {
    id: profileRow
    signal profileFieldChanged(int profileIndex, string key, var value)
    signal ruleFieldChanged(int profileIndex, int ruleIndex, string key, var value, bool numeric)
    signal removeRuleRequested(int profileIndex, int ruleIndex)
    signal addRuleRequested(int profileIndex)
    signal restoreProfileRequested(string profileId)
    signal removeProfileRequested(int profileIndex)
    required property int profileIndex
    required property string profileJson
    property bool workspaceAvailable: false
    property var form: JSON.parse(profileRow.profileJson)
    Layout.fillWidth: true

    ColumnLayout {
        anchors.fill: parent
        spacing: AppTheme.spacing

        SectionHeader {
            Layout.fillWidth: true
            title: profileRow.form.name.length > 0 ? profileRow.form.name : i18n("Perfil %1", profileRow.profileIndex + 1)
            description: profileRow.form.isDefault ? i18n("Perfil por omissão") : i18n("Perfil de disposição")
        }

        GridLayout {
            Layout.fillWidth: true
            columns: 2
            rowSpacing: AppTheme.tightSpacing
            columnSpacing: AppTheme.tightSpacing

            Controls.Label { text: i18n("Nome"); Accessible.name: text }
            Controls.TextField {
                Layout.fillWidth: true
                text: profileRow.form.name
                onTextEdited: profileRow.profileFieldChanged(profileRow.profileIndex, "name", text)
                Accessible.name: i18n("Nome do perfil")
            }

            Controls.Label { text: i18n("Saída"); Accessible.name: text }
            Controls.TextField {
                Layout.fillWidth: true
                text: profileRow.form.outputKey
                onTextEdited: profileRow.profileFieldChanged(profileRow.profileIndex, "outputKey", text)
                Accessible.name: i18n("Nome da saída do perfil")
            }

            Controls.Label { text: i18n("Serial da saída"); Accessible.name: text }
            Controls.TextField {
                Layout.fillWidth: true
                text: profileRow.form.outputSerial
                onTextEdited: profileRow.profileFieldChanged(profileRow.profileIndex, "outputSerial", text)
                Accessible.name: i18n("Serial da saída do perfil")
            }

            Controls.Label { text: i18n("Largura"); Accessible.name: text }
            Controls.SpinBox {
                Layout.fillWidth: true
                from: 0; to: 100000
                value: profileRow.form.width
                onValueModified: profileRow.profileFieldChanged(profileRow.profileIndex, "width", value)
                Accessible.name: i18n("Largura da saída")
            }

            Controls.Label { text: i18n("Altura"); Accessible.name: text }
            Controls.SpinBox {
                Layout.fillWidth: true
                from: 0; to: 100000
                value: profileRow.form.height
                onValueModified: profileRow.profileFieldChanged(profileRow.profileIndex, "height", value)
                Accessible.name: i18n("Altura da saída")
            }

            Controls.Label { text: i18n("Escala (%)"); Accessible.name: text }
            Controls.SpinBox {
                Layout.fillWidth: true
                from: 1; to: 1000
                value: profileRow.form.scalePercent
                onValueModified: profileRow.profileFieldChanged(profileRow.profileIndex, "scalePercent", value)
                Accessible.name: i18n("Escala do perfil em porcentagem")
            }

            Controls.CheckBox {
                Layout.columnSpan: 2
                text: i18n("Perfil por omissão")
                checked: profileRow.form.isDefault
                onToggled: profileRow.profileFieldChanged(profileRow.profileIndex, "isDefault", checked)
                Accessible.name: text
            }
        }

        Controls.Label {
            Layout.fillWidth: true
            text: i18n("Regras de janela (%1)", profileRow.form.rules.length)
            font.weight: Font.DemiBold
            Accessible.name: text
        }

        Repeater {
            model: profileRow.form.rules

            delegate: Controls.Frame {
                id: ruleRow
                required property int index
                required property var modelData
                Layout.fillWidth: true

                ColumnLayout {
                    anchors.fill: parent
                    spacing: AppTheme.tightSpacing

                    GridLayout {
                        Layout.fillWidth: true
                        columns: 2
                        rowSpacing: AppTheme.tightSpacing
                        columnSpacing: AppTheme.tightSpacing

                        Controls.TextField {
                            Layout.fillWidth: true
                            placeholderText: i18n("Aplicação (appId)")
                            text: ruleRow.modelData.selector.desktopFileName
                            onTextEdited: profileRow.ruleFieldChanged(profileRow.profileIndex, ruleRow.index, "desktopFileName", text, false)
                            Accessible.name: i18n("Identificador da aplicação")
                        }
                        Controls.TextField {
                            Layout.fillWidth: true
                            placeholderText: i18n("Classe do recurso")
                            text: ruleRow.modelData.selector.resourceClass
                            onTextEdited: profileRow.ruleFieldChanged(profileRow.profileIndex, ruleRow.index, "resourceClass", text, false)
                            Accessible.name: i18n("Classe do recurso")
                        }
                        Controls.TextField {
                            Layout.fillWidth: true
                            placeholderText: i18n("Papel da janela")
                            text: ruleRow.modelData.selector.windowRole
                            onTextEdited: profileRow.ruleFieldChanged(profileRow.profileIndex, ruleRow.index, "windowRole", text, false)
                            Accessible.name: i18n("Papel da janela")
                        }
                        Controls.TextField {
                            Layout.fillWidth: true
                            placeholderText: i18n("Título normalizado")
                            text: ruleRow.modelData.selector.normalizedTitle
                            onTextEdited: profileRow.ruleFieldChanged(profileRow.profileIndex, ruleRow.index, "normalizedTitle", text, false)
                            Accessible.name: i18n("Título normalizado")
                        }
                        Controls.TextField {
                            Layout.fillWidth: true
                            placeholderText: i18n("Nome da saída")
                            text: ruleRow.modelData.selector.outputName
                            onTextEdited: profileRow.ruleFieldChanged(profileRow.profileIndex, ruleRow.index, "outputName", text, false)
                            Accessible.name: i18n("Nome da saída da regra")
                        }
                        Controls.TextField {
                            Layout.fillWidth: true
                            placeholderText: i18n("Serial da saída")
                            text: ruleRow.modelData.selector.outputSerial
                            onTextEdited: profileRow.ruleFieldChanged(profileRow.profileIndex, ruleRow.index, "outputSerial", text, false)
                            Accessible.name: i18n("Serial da saída da regra")
                        }
                        Controls.TextField {
                            Layout.fillWidth: true
                            placeholderText: i18n("ID da regra do utilizador")
                            text: ruleRow.modelData.selector.userRuleId
                            onTextEdited: profileRow.ruleFieldChanged(profileRow.profileIndex, ruleRow.index, "userRuleId", text, false)
                            Accessible.name: i18n("Identificador da regra do utilizador")
                        }
                        Controls.SpinBox {
                            Layout.fillWidth: true
                            from: 0; to: 100000
                            value: ruleRow.modelData.desktop
                            onValueModified: profileRow.ruleFieldChanged(profileRow.profileIndex, ruleRow.index, "desktop", value, true)
                            Accessible.name: i18n("Área de trabalho virtual")
                        }
                        Controls.SpinBox {
                            Layout.fillWidth: true
                            from: -1; to: 100000
                            value: ruleRow.modelData.screen
                            onValueModified: profileRow.ruleFieldChanged(profileRow.profileIndex, ruleRow.index, "screen", value, true)
                            Accessible.name: i18n("Ecrã da janela")
                        }
                        Controls.SpinBox {
                            Layout.fillWidth: true
                            from: -100000; to: 100000
                            value: ruleRow.modelData.x
                            onValueModified: profileRow.ruleFieldChanged(profileRow.profileIndex, ruleRow.index, "x", value, true)
                            Accessible.name: i18n("Posição x da janela")
                        }
                        Controls.SpinBox {
                            Layout.fillWidth: true
                            from: -100000; to: 100000
                            value: ruleRow.modelData.y
                            onValueModified: profileRow.ruleFieldChanged(profileRow.profileIndex, ruleRow.index, "y", value, true)
                            Accessible.name: i18n("Posição y da janela")
                        }
                        Controls.SpinBox {
                            Layout.fillWidth: true
                            from: 0; to: 100000
                            value: ruleRow.modelData.width
                            onValueModified: profileRow.ruleFieldChanged(profileRow.profileIndex, ruleRow.index, "width", value, true)
                            Accessible.name: i18n("Largura da janela")
                        }
                        Controls.SpinBox {
                            Layout.fillWidth: true
                            from: 0; to: 100000
                            value: ruleRow.modelData.height
                            onValueModified: profileRow.ruleFieldChanged(profileRow.profileIndex, ruleRow.index, "height", value, true)
                            Accessible.name: i18n("Altura da janela")
                        }
                    }

                    Controls.Button {
                        text: i18n("Remover regra")
                        icon.name: "list-remove"
                    onClicked: profileRow.removeRuleRequested(profileRow.profileIndex, ruleRow.index)
                        Accessible.name: text
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: AppTheme.tightSpacing

            Controls.Button {
                text: i18n("Adicionar regra")
                icon.name: "list-add"
                onClicked: profileRow.addRuleRequested(profileRow.profileIndex)
                Accessible.name: text
            }
            Controls.Button {
                text: i18n("Restaurar este perfil")
                icon.name: "view-restore"
                enabled: profileRow.workspaceAvailable && profileRow.form.id.length > 0
                onClicked: profileRow.restoreProfileRequested(profileRow.form.id)
                Accessible.name: text
            }
            Controls.Button {
                text: i18n("Remover perfil")
                icon.name: "list-remove"
                onClicked: profileRow.removeProfileRequested(profileRow.profileIndex)
                Accessible.name: text
                Accessible.description: i18n("Remove este perfil e recarrega a lista de perfis.")
            }
        }
    }
}
