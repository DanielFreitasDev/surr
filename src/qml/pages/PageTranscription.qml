import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import "../components"
import "../components/Brand.js" as Brand

SurrPage {
    id: page
    title: "Transcrição"
    subtitle: "Para onde vai o áudio: um serviço na nuvem, o seu servidor Whisper ou um modelo rodando neste computador."

    // O serviço em três cartões lado a lado: as três opções e o que cada uma
    // significa ficam à vista, sem abrir lista nenhuma.
    SectionTitle { title: "Serviço" }
    GridLayout {
        Layout.fillWidth: true
        columns: width > Kirigami.Units.gridUnit * 24 ? 3 : 1
        columnSpacing: Kirigami.Units.largeSpacing
        rowSpacing: Kirigami.Units.largeSpacing

        Repeater {
            model: [
                { id: "groq", label: "Groq", detail: "Na nuvem. Rápido e preciso; precisa de chave.", icon: "weather-overcast-symbolic", hue: 0 },
                { id: "cepify", label: "Whisper próprio", detail: "O seu servidor, com a sua chave.", icon: "network-server-symbolic", hue: 5 },
                { id: "local", label: "Local", detail: "Neste computador, sem internet. O áudio não sai daqui.", icon: "computer-laptop-symbolic", hue: 1 }
            ]
            delegate: ChoiceCard {
                required property var modelData
                Layout.fillHeight: true
                text: modelData.label
                description: modelData.detail
                iconName: modelData.icon
                hue: Brand.hue(modelData.hue)
                selected: backend.provider === modelData.id
                onClicked: backend.provider = modelData.id
            }
        }
    }

    SectionTitle { title: "Detalhes" }
    Card {
        SettingRow {
            visible: backend.provider === "groq"
            title: "Modelo da Groq"
            description: backend.groqModel === "whisper-large-v3"
                         ? "whisper-large-v3: o mais preciso."
                         : "whisper-large-v3-turbo: o mais rápido."
            below: Segmented {
                options: [
                    { value: "whisper-large-v3-turbo", label: "Turbo · rápido" },
                    { value: "whisper-large-v3", label: "Large v3 · mais preciso" }
                ]
                value: backend.groqModel
                onActivated: (value) => backend.groqModel = value
            }
        }
        SettingRow {
            visible: backend.provider === "cepify"
            title: "Endereço do servidor"
            below: Field {
                text: backend.cepifyBaseUrl
                placeholderText: "https://whisper.exemplo.com.br"
                inputMethodHints: Qt.ImhUrlCharactersOnly
                onTextEdited: backend.cepifyBaseUrl = text
                Accessible.name: "Endereço do servidor"
            }
        }
        SettingRow {
            title: "Idioma"
            // Vazio = detecção automática: o parâmetro é omitido. A API
            // espera ISO-639-1, então "pt", nunca "pt-BR".
            description: "Automático descobre sozinho; fixar o idioma evita trocas em frases curtas."
            below: Segmented {
                options: [
                    { value: "", label: "Automático" },
                    { value: "pt", label: "Português" },
                    { value: "en", label: "Inglês" },
                    { value: "es", label: "Espanhol" }
                ]
                value: backend.language
                onActivated: (value) => backend.language = value
            }
        }
        ActionRow {
            visible: backend.provider === "local"
            iconName: "drive-harddisk-symbolic"
            text: "Escolher e baixar modelos…"
            description: "O modelo local é escolhido na página Modelos locais."
            onClicked: root.currentPage = 1
        }
    }

    SectionTitle {
        title: "Credenciais"
        visible: backend.provider !== "local"
    }
    Card {
        visible: backend.provider !== "local"
        SettingRow {
            iconName: backend.walletAvailable ? "security-high-symbolic" : "data-warning"
            tint: backend.walletAvailable ? Brand.success(page.dark) : Brand.warning(page.dark)
            title: backend.walletAvailable ? "As chaves ficam no KWallet" : "KWallet indisponível"
            description: backend.walletAvailable
                         ? "Nunca em arquivo de configuração. A variável de ambiente GROQ_API_KEY, se definida, tem prioridade sobre a carteira."
                         : "As chaves ficam num arquivo local com permissão restrita (0600)."
        }
        SettingRow {
            visible: backend.provider === "groq"
            title: "Chave da Groq"
            below: PasswordField {
                id: groqKeyField
                enabled: !backend.groqKeyFromEnvironment
                placeholderText: backend.groqKeyFromEnvironment
                                 ? "definida pela variável de ambiente"
                                 : (backend.hasGroqKey ? "•••••••• (configurada)" : "gsk_…")
                Accessible.name: "Chave da Groq"
            }
        }
        SettingRow {
            visible: backend.provider === "cepify"
            title: "Chave do servidor próprio"
            below: PasswordField {
                id: cepifyKeyField
                placeholderText: backend.hasCepifyKey ? "•••••••• (configurada)" : "chave da API"
                Accessible.name: "Chave do servidor próprio"
            }
        }
        SettingRow {
            below: Flow {
                Layout.fillWidth: true
                spacing: Kirigami.Units.smallSpacing
                ActionButton {
                    text: "Salvar chave"
                    icon.name: "document-save-symbolic"
                    tone: "primary"
                    enabled: (backend.provider === "groq" ? groqKeyField.text : cepifyKeyField.text).length > 0
                    onClicked: {
                        if (backend.provider === "groq") {
                            backend.setGroqKey(groqKeyField.text); groqKeyField.text = ""
                        } else {
                            backend.setCepifyKey(cepifyKeyField.text); cepifyKeyField.text = ""
                        }
                    }
                }
                ActionButton {
                    text: "Apagar"
                    icon.name: "edit-delete-symbolic"
                    tone: "danger"
                    enabled: backend.provider === "groq"
                             ? (backend.hasGroqKey && !backend.groqKeyFromEnvironment)
                             : backend.hasCepifyKey
                    onClicked: backend.provider === "groq" ? backend.clearGroqKey() : backend.clearCepifyKey()
                }
                ActionButton {
                    visible: backend.provider === "groq" && backend.legacyKeyAvailable() && !backend.hasGroqKey
                    text: "Importar a chave do Sussurro"
                    icon.name: "document-import-symbolic"
                    tone: "ghost"
                    onClicked: backend.importLegacyKey()
                }
                ActionButton {
                    text: "Testar conexão"
                    icon.name: "network-connect-symbolic"
                    tone: "secondary"
                    onClicked: backend.testProvider()
                }
            }
        }
    }
}
