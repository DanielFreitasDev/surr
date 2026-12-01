import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.formcard as FormCard

SurrPage {
    title: "Transcrição"
    subtitle: "Para onde vai o áudio: um serviço na nuvem, o seu servidor Whisper ou um modelo rodando neste computador."

    FormCard.FormHeader { title: "Serviço" }
    FormCard.FormCard {
        NoWheelComboBox {
            id: providerBox
            text: "Serviço"
            textRole: "label"
            valueRole: "id"
            model: [
                { id: "groq", label: "Groq (nuvem)" },
                { id: "cepify", label: "Whisper próprio" },
                { id: "local", label: "Local (neste computador)" }
            ]
            Component.onCompleted: currentIndex = indexOfValue(backend.provider)
            onActivated: backend.provider = currentValue
        }
        FormCard.FormDelegateSeparator { visible: backend.provider === "groq" }
        NoWheelComboBox {
            visible: backend.provider === "groq"
            text: "Modelo da Groq"
            textRole: "label"
            valueRole: "id"
            model: [
                { id: "whisper-large-v3-turbo", label: "whisper-large-v3-turbo (rápido)" },
                { id: "whisper-large-v3", label: "whisper-large-v3 (mais preciso)" }
            ]
            Component.onCompleted: currentIndex = indexOfValue(backend.groqModel)
            onActivated: backend.groqModel = currentValue
        }
        FormCard.FormDelegateSeparator { visible: backend.provider === "cepify" }
        FormCard.FormTextFieldDelegate {
            visible: backend.provider === "cepify"
            label: "Endereço do servidor"
            text: backend.cepifyBaseUrl
            placeholderText: "https://whisper.exemplo.com.br"
            onTextEdited: backend.cepifyBaseUrl = text
        }
        FormCard.FormDelegateSeparator {}
        NoWheelComboBox {
            text: "Idioma"
            textRole: "label"
            valueRole: "id"
            // Vazio = detecção automática: o parâmetro é omitido. A API
            // espera ISO-639-1, então "pt", nunca "pt-BR".
            model: [
                { id: "", label: "Automático" },
                { id: "pt", label: "Português" },
                { id: "en", label: "Inglês" },
                { id: "es", label: "Espanhol" }
            ]
            Component.onCompleted: currentIndex = indexOfValue(backend.language)
            onActivated: backend.language = currentValue
        }
        FormCard.FormDelegateSeparator { visible: backend.provider === "local" }
        FormCard.FormButtonDelegate {
            visible: backend.provider === "local"
            icon.name: "drive-harddisk"
            text: "Escolher e baixar modelos…"
            description: "O modelo local é escolhido na página Modelos locais."
            onClicked: root.currentPage = 1
        }
    }

    FormCard.FormHeader {
        title: "Credenciais"
        visible: backend.provider !== "local"
    }
    FormCard.FormCard {
        visible: backend.provider !== "local"
        FormCard.FormTextDelegate {
            text: backend.walletAvailable ? "As chaves ficam no KWallet" : "KWallet indisponível"
            description: backend.walletAvailable
                         ? "Nunca em arquivo de configuração. A variável de ambiente GROQ_API_KEY, se definida, tem prioridade sobre a carteira."
                         : "As chaves ficam num arquivo local com permissão restrita (0600)."
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormPasswordFieldDelegate {
            id: groqKeyField
            visible: backend.provider === "groq"
            label: "Chave da Groq"
            enabled: !backend.groqKeyFromEnvironment
            placeholderText: backend.groqKeyFromEnvironment
                             ? "definida pela variável de ambiente"
                             : (backend.hasGroqKey ? "•••••••• (configurada)" : "gsk_…")
        }
        FormCard.FormPasswordFieldDelegate {
            id: cepifyKeyField
            visible: backend.provider === "cepify"
            label: "Chave do servidor próprio"
            placeholderText: backend.hasCepifyKey ? "•••••••• (configurada)" : "chave da API"
        }
        FormCard.FormDelegateSeparator {}
        FormCard.AbstractFormDelegate {
            background: null
            contentItem: RowLayout {
                spacing: Kirigami.Units.smallSpacing
                QQC2.Button {
                    text: "Salvar chave"
                    icon.name: "document-save"
                    enabled: (backend.provider === "groq" ? groqKeyField.text : cepifyKeyField.text).length > 0
                    onClicked: {
                        if (backend.provider === "groq") {
                            backend.setGroqKey(groqKeyField.text); groqKeyField.text = ""
                        } else {
                            backend.setCepifyKey(cepifyKeyField.text); cepifyKeyField.text = ""
                        }
                    }
                }
                QQC2.Button {
                    text: "Apagar"
                    icon.name: "edit-delete"
                    enabled: backend.provider === "groq"
                             ? (backend.hasGroqKey && !backend.groqKeyFromEnvironment)
                             : backend.hasCepifyKey
                    onClicked: backend.provider === "groq" ? backend.clearGroqKey() : backend.clearCepifyKey()
                }
                QQC2.Button {
                    visible: backend.provider === "groq" && backend.legacyKeyAvailable() && !backend.hasGroqKey
                    text: "Importar a chave do Sussurro"
                    onClicked: backend.importLegacyKey()
                }
                Item { Layout.fillWidth: true }
                QQC2.Button {
                    text: "Testar conexão"
                    icon.name: "network-connect"
                    onClicked: backend.testProvider()
                }
            }
        }
    }
}
