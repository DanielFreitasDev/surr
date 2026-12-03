import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import "../components"
import "../components/Brand.js" as Brand

/*
 * Transcrição: duas modalidades. Local é o motor do surr, neste computador.
 * Nuvem é um provedor do catálogo (src/core/catalog/transcription.json) ou um
 * servidor seu: escolhe-se o provedor, a chave e o modelo. Provedor e modelo
 * seguem o rascunho (Aplicar/OK); a chave vai para o KWallet na hora, como
 * sempre. Sem chave própria, vale a do Pós-processamento do mesmo provedor
 * (chave emprestada), e salvar outra aqui separa as duas.
 */
SurrPage {
    id: page
    title: "Transcrição"
    subtitle: "Para onde vai o áudio: um provedor na nuvem, um servidor seu ou um modelo rodando neste computador."

    readonly property bool isLocal: backend.provider === "local"
    // O provedor da nuvem na tela: o ativo, ou o último usado enquanto o
    // Local está escolhido (voltar para a Nuvem devolve ele).
    readonly property string cloudId: isLocal ? backend.v("Transcription/cloudProvider", backend.revision)
                                              : backend.provider
    readonly property var profile: {
        for (var i = 0; i < stt.providers.length; ++i) {
            if (stt.providers[i].id === cloudId) return stt.providers[i]
        }
        return stt.providers.length > 0 ? stt.providers[0] : null
    }
    readonly property string providerId: profile ? profile.id : ""
    readonly property string keySource: profile ? stt.keySource(providerId, stt.keysRevision) : ""
    readonly property string baseUrl: profile && profile.custom
                                      ? backend.v("Transcription." + providerId + "/baseUrl", backend.revision) : ""
    readonly property string modelValue: profile ? backend.v("Transcription." + providerId + "/model", backend.revision) : ""
    // A lista que o provedor devolveu vale só para ele: trocar de provedor
    // volta às sugestões do catálogo.
    property string modelsFor: ""
    readonly property var modelChoices: {
        if (modelsFor === providerId && stt.models.length > 0) return stt.models
        var out = []
        if (profile) {
            for (var i = 0; i < profile.models.length; ++i) out.push(profile.models[i].id)
        }
        return out
    }

    onProviderIdChanged: modelsFor = ""

    // As duas modalidades lado a lado: o que cada uma significa fica à vista.
    SectionTitle { title: "Modalidade" }
    GridLayout {
        Layout.fillWidth: true
        columns: width > Kirigami.Units.gridUnit * 20 ? 2 : 1
        columnSpacing: Kirigami.Units.largeSpacing
        rowSpacing: Kirigami.Units.largeSpacing

        Repeater {
            model: [
                { id: "cloud", label: "Nuvem", detail: "Um provedor na internet ou um servidor seu. Você escolhe o provedor, a chave e o modelo.", icon: "weather-overcast-symbolic", hue: 0 },
                { id: "local", label: "Local", detail: "Neste computador, sem internet. O áudio não sai daqui.", icon: "computer-laptop-symbolic", hue: 1 }
            ]
            delegate: ChoiceCard {
                required property var modelData
                Layout.fillHeight: true
                text: modelData.label
                description: modelData.detail
                iconName: modelData.icon
                hue: Brand.hue(modelData.hue)
                selected: modelData.id === "local" ? page.isLocal : !page.isLocal
                // providerId, não cloudId: um id fora do catálogo aparece como
                // a Groq na tela, e é a Groq que tem de ser gravada.
                onClicked: backend.provider = modelData.id === "local" ? "local" : page.providerId
            }
        }
    }

    SectionTitle {
        title: "Provedor"
        visible: !page.isLocal
    }
    Card {
        visible: !page.isLocal
        SettingRow {
            description: page.profile ? page.profile.description : ""
            below: [
                Select {
                    id: providerCombo
                    textRole: "label"
                    valueRole: "id"
                    model: stt.providers.map(function (p) { return { id: p.id, label: p.name } })
                    Component.onCompleted: currentIndex = Math.max(0, indexOfValue(page.providerId))
                    Connections {
                        target: page
                        function onProviderIdChanged() {
                            providerCombo.currentIndex = Math.max(0, providerCombo.indexOfValue(page.providerId))
                        }
                    }
                    onActivated: {
                        backend.provider = currentValue
                        backend.setV("Transcription/cloudProvider", currentValue)
                    }
                    Accessible.name: "Provedor"
                },
                HelpText {
                    text: page.profile ? stt.privacyFor(page.providerId, page.baseUrl) : ""
                },
                HelpText {
                    visible: text !== ""
                    text: page.profile ? page.profile.vocabularyNote : ""
                }
            ]
        }
        SettingRow {
            visible: page.profile !== null && page.profile.custom
            title: "Endereço do servidor"
            description: page.providerId === "custom"
                         ? "A base do servidor, com ou sem /v1: speaches em http://localhost:8000, Ollama em http://localhost:11434, por exemplo."
                         : ""
            below: Field {
                text: page.baseUrl
                placeholderText: page.providerId === "cepify" ? "https://whisper.exemplo.com.br" : "http://localhost:8000"
                inputMethodHints: Qt.ImhUrlCharactersOnly
                onTextEdited: backend.setV("Transcription." + page.providerId + "/baseUrl", text)
                Accessible.name: "Endereço do servidor"
            }
        }
        SettingRow {
            visible: page.profile !== null
            title: "Modelo"
            description: {
                var note = page.profile ? stt.modelNote(page.providerId, modelField.text) : ""
                if (note !== "") return note
                if (page.providerId === "custom") return "O nome do modelo que o servidor espera."
                return "Digite o nome ou escolha da lista."
            }
            // Campo de texto e lista separados, de propósito: o combo
            // editável do Qt troca o texto pelo item atual da lista quando ela
            // muda (ao abrir e ao chegar a lista do provedor), e o modelo
            // escolhido sumiria. Aqui a lista só preenche o campo.
            below: [
                Field {
                    id: modelField
                    text: page.modelValue
                    placeholderText: page.providerId === "custom" ? "o nome que o servidor espera" : ""
                    onTextEdited: backend.setV("Transcription." + page.providerId + "/model", text)
                    Accessible.name: "Modelo"
                },
                Flow {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing
                    Select {
                        id: modelPicker
                        visible: page.modelChoices.length > 0
                        width: Math.max(implicitWidth, Kirigami.Units.gridUnit * 12)
                        model: page.modelChoices
                        displayText: "Escolher da lista"
                        onActivated: backend.setV("Transcription." + page.providerId + "/model", currentText)
                        Accessible.name: "Escolher o modelo da lista"
                    }
                    ActionButton {
                        visible: page.profile !== null && page.profile.listsModels
                        text: "Buscar a lista de modelos"
                        icon.name: "view-refresh-symbolic"
                        tone: "ghost"
                        onClicked: {
                            page.modelsFor = page.providerId
                            stt.listModels(page.providerId)
                        }
                    }
                },
                Banner {
                    visible: page.modelsFor === page.providerId && stt.modelsFailed
                    tone: "danger"
                    text: stt.modelsStatus
                },
                HelpText {
                    visible: page.modelsFor === page.providerId && !stt.modelsFailed && stt.modelsStatus !== ""
                    text: stt.modelsStatus
                }
            ]
        }
    }

    SectionTitle {
        title: "Chave de API"
        visible: !page.isLocal
    }
    Card {
        visible: !page.isLocal
        SettingRow {
            iconName: backend.walletAvailable ? "security-high-symbolic" : "data-warning"
            tint: backend.walletAvailable ? Brand.success(page.dark) : Brand.warning(page.dark)
            title: backend.walletAvailable ? "As chaves ficam no KWallet" : "KWallet indisponível"
            description: backend.walletAvailable
                         ? "Nunca em arquivo de configuração." + (page.providerId === "groq"
                             ? " A variável de ambiente GROQ_API_KEY, se definida, tem prioridade sobre a carteira." : "")
                         : "As chaves ficam num arquivo local com permissão restrita (0600)."
        }
        SettingRow {
            title: page.profile && !page.profile.needsKey ? "Chave (opcional)" : "Chave de API"
            description: {
                switch (page.keySource) {
                case "own": return "Salva no KWallet para a Transcrição."
                case "env": return "Vem da variável de ambiente GROQ_API_KEY."
                case "borrowed": return "Vem do Pós-processamento, do mesmo provedor. Para usar outra só aqui, salve-a neste campo."
                }
                if (page.profile && !page.profile.needsKey) return "Só se o servidor pedir."
                return "Cole a chave da sua conta no provedor."
            }
            below: [
                PasswordField {
                    id: keyField
                    enabled: page.keySource !== "env"
                    placeholderText: {
                        switch (page.keySource) {
                        case "own": return "•••••••• (salva no KWallet)"
                        case "env": return "definida pela variável de ambiente"
                        case "borrowed": return "•••••••• (a do Pós-processamento)"
                        }
                        return page.profile && page.profile.keyHint ? page.profile.keyHint : "cole a chave aqui"
                    }
                    Connections {
                        target: page
                        function onProviderIdChanged() { keyField.text = "" }
                    }
                    Accessible.name: "Chave de API"
                },
                Flow {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing
                    ActionButton {
                        visible: keyField.text !== ""
                        text: "Salvar a chave"
                        icon.name: "document-save-symbolic"
                        tone: "primary"
                        onClicked: { stt.saveKey(page.providerId, keyField.text); keyField.text = "" }
                    }
                    ActionButton {
                        visible: keyField.text === "" && page.keySource === "own"
                        text: "Remover a chave"
                        icon.name: "edit-delete-symbolic"
                        tone: "danger"
                        onClicked: stt.clearKey(page.providerId)
                    }
                    ActionButton {
                        visible: page.providerId === "groq" && page.keySource === "" && backend.legacyKeyAvailable()
                        text: "Importar a chave do Sussurro"
                        icon.name: "document-import-symbolic"
                        tone: "ghost"
                        onClicked: backend.importLegacyKey()
                    }
                    ActionButton {
                        visible: page.profile !== null && page.profile.keyUrl !== ""
                        text: "Onde criar a chave"
                        icon.name: "internet-services-symbolic"
                        tone: "ghost"
                        onClicked: Qt.openUrlExternally(page.profile.keyUrl)
                    }
                    ActionButton {
                        text: "Testar conexão"
                        icon.name: "network-connect-symbolic"
                        tone: "secondary"
                        onClicked: backend.testProvider()
                    }
                }
            ]
        }
    }

    SectionTitle { title: "Idioma" }
    Card {
        SettingRow {
            title: "Idioma da fala"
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
            visible: page.isLocal
            iconName: "drive-harddisk-symbolic"
            text: "Escolher e baixar modelos…"
            description: "O modelo local é escolhido na página Modelos locais."
            onClicked: root.currentPage = 1
        }
    }
}
