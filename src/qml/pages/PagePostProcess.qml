import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import "../components"
import "../components/Brand.js" as Brand

/*
 * Pós-processamento: um LLM limpa a transcrição antes da colagem. Liga-se,
 * escolhe-se o provedor e o modelo; a chave vai para o KWallet na hora (como
 * as de transcrição), e os prompts editados também são gravados na hora — o
 * resto segue o rascunho (Aplicar/OK). Se o LLM falhar, demorar ou devolver
 * algo estranho, cola-se o texto original e a cápsula avisa.
 */
SurrPage {
    id: page
    title: "Pós-processamento"
    subtitle: "Um modelo de linguagem arruma pontuação, maiúsculas e tropeços antes de colar."

    readonly property string providerId: backend.v("PostProcess/provider", backend.revision)
    readonly property var profile: {
        for (var i = 0; i < post.providers.length; ++i) {
            if (post.providers[i].id === providerId) return post.providers[i]
        }
        return null
    }

    SectionTitle { title: "Quando usar" }
    Card {
        SwitchRow {
            text: "Ligar o pós-processamento"
            description: "Com ele ligado, o atalho opcional \"Ditar com pós-processamento\" passa o texto pelo modelo."
            checked: backend.v("PostProcess/enabled", backend.revision)
            onToggled: backend.setV("PostProcess/enabled", checked)
        }
        SwitchRow {
            text: "Em todo ditado"
            description: "Também no atalho normal. Cada ditado fica uns segundos mais lento."
            enabled: backend.v("PostProcess/enabled", backend.revision)
            checked: backend.v("PostProcess/always", backend.revision)
            onToggled: backend.setV("PostProcess/always", checked)
        }
    }

    SectionTitle { title: "Provedor" }
    Card {
        SettingRow {
            description: page.profile && page.profile.local
                ? "Roda no seu computador: o texto não sai da máquina. O servidor precisa estar aberto."
                : "O texto da transcrição vai para esse serviço. O áudio, nunca."
            below: Select {
                id: providerCombo
                textRole: "label"
                valueRole: "id"
                model: [{ id: "", label: "Escolha…" }].concat(post.providers.map(function (p) {
                    return { id: p.id, label: p.name + (p.local ? " (neste computador)" : "") }
                }))
                Component.onCompleted: currentIndex = Math.max(0, indexOfValue(page.providerId))
                onActivated: {
                    backend.setV("PostProcess/provider", currentValue)
                    post.listModels(currentValue)
                }
                Accessible.name: "Provedor"
            }
        }
        SettingRow {
            visible: page.profile !== null
            title: "Endereço"
            below: Field {
                text: page.providerId === "" ? "" : backend.v("PostProcess." + page.providerId + "/baseUrl", backend.revision)
                placeholderText: page.profile ? (page.profile.baseUrl !== "" ? page.profile.baseUrl : "https://…/v1") : ""
                inputMethodHints: Qt.ImhUrlCharactersOnly
                onTextEdited: backend.setV("PostProcess." + page.providerId + "/baseUrl", text)
                // O "Instalado" do modelo do surr é o que este endereço responde.
                onEditingFinished: if (page.providerId === "ollama") post.refreshSurrModels()
                Accessible.name: "Endereço"
            }
        }
        SettingRow {
            visible: page.profile !== null
            title: page.profile && !page.profile.needsKey ? "Chave (opcional)" : "Chave de API"
            // Sem chave própria, vale a da Transcrição do mesmo provedor
            // (chave emprestada, só no endereço oficial).
            readonly property string source: page.providerId === "" ? "" : post.keySource(page.providerId, post.keysRevision)
            description: source === "borrowed"
                         ? "Vem da Transcrição, do mesmo provedor. Para usar outra só aqui, salve-a neste campo."
                         : "Gravada na hora em que se clica em salvar, fora do Aplicar."
            below: [
                PasswordField {
                    id: keyField
                    placeholderText: post.hasKey(page.providerId, post.keysRevision) ? "•••••••• (salva no KWallet)"
                                   : post.keySource(page.providerId, post.keysRevision) === "borrowed" ? "•••••••• (a da Transcrição)"
                                   : "cole a chave aqui"
                    Accessible.name: page.profile && !page.profile.needsKey ? "Chave (opcional)" : "Chave de API"
                },
                Flow {
                    Layout.fillWidth: true
                    visible: saveKey.visible || removeKey.visible
                    spacing: Kirigami.Units.smallSpacing
                    ActionButton {
                        id: saveKey
                        visible: keyField.text !== ""
                        text: "Salvar a chave"
                        icon.name: "document-save-symbolic"
                        tone: "primary"
                        onClicked: { post.saveKey(page.providerId, keyField.text); keyField.text = "" }
                    }
                    ActionButton {
                        id: removeKey
                        visible: keyField.text === "" && post.hasKey(page.providerId, post.keysRevision)
                        text: "Remover a chave"
                        icon.name: "edit-delete-symbolic"
                        tone: "danger"
                        onClicked: post.clearKey(page.providerId)
                    }
                }
            ]
        }
        SettingRow {
            visible: page.profile !== null
            title: "Modelo"
            description: page.profile && page.profile.defaultModel ? "Padrão: " + page.profile.defaultModel + "."
                       : page.profile && page.profile.modelHint ? page.profile.modelHint
                       : "Escolha na lista ou digite o nome."
            // Campo de texto e lista separados, como na Transcrição: o combo
            // editável do Qt troca o texto pelo item atual da lista quando ela
            // muda, e "Buscar a lista de modelos" gravava o primeiro da lista
            // no lugar do modelo escolhido (até a 0.8.0). A lista só preenche
            // o campo.
            below: [
                Field {
                    id: modelField
                    text: page.providerId === "" ? "" : backend.v("PostProcess." + page.providerId + "/model", backend.revision)
                    placeholderText: page.profile && page.profile.defaultModel ? page.profile.defaultModel : ""
                    onTextEdited: if (page.providerId !== "") backend.setV("PostProcess." + page.providerId + "/model", text)
                    Accessible.name: "Modelo"
                },
                Flow {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing
                    Select {
                        id: modelPicker
                        visible: post.models.length > 0
                        width: Math.max(implicitWidth, Kirigami.Units.gridUnit * 12)
                        model: post.models
                        displayText: "Escolher da lista"
                        onActivated: backend.setV("PostProcess." + page.providerId + "/model", currentText)
                        Accessible.name: "Escolher o modelo da lista"
                    }
                    ActionButton {
                        text: "Buscar a lista de modelos"
                        icon.name: "view-refresh-symbolic"
                        tone: "ghost"
                        onClicked: post.listModels(page.providerId)
                    }
                },
                Banner {
                    visible: post.modelsError !== ""
                    tone: "danger"
                    text: post.modelsError
                }
            ]
        }
    }

    // 0.6: o modelo treinado para o surr. Quem baixa e instala é o daemon (o
    // download continua com a janela fechada); aqui só o pedido e o estado.
    SectionTitle {
        title: "Modelo treinado para o surr"
        visible: surrCard.visible
    }
    Card {
        id: surrCard
        visible: page.providerId === "ollama" && post.surrModels.length > 0
        onVisibleChanged: if (visible) post.refreshSurrModels()
        Component.onCompleted: if (visible) post.refreshSurrModels()

        Repeater {
            model: post.surrModels
            delegate: SettingRow {
                id: surrRow
                required property var modelData
                readonly property bool busy: ["checking", "downloading", "sending", "creating"].indexOf(modelData.state) >= 0
                readonly property bool inUse: modelData.installed && modelField.text === modelData.ollamaName
                title: modelData.name
                description: modelData.description
                Chip {
                    text: {
                        switch (surrRow.modelData.state) {
                        case "checking": return "Conferindo o Ollama…"
                        case "downloading": return "Baixando " + Math.round(surrRow.modelData.progress * 100) + "%"
                        case "sending": return "Entregando ao Ollama " + Math.round(surrRow.modelData.progress * 100) + "%"
                        case "creating": return "Criando no Ollama…"
                        case "failed": return "Não instalou"
                        }
                        return surrRow.inUse ? "Em uso" : surrRow.modelData.installed ? "Instalado" : surrRow.modelData.size
                    }
                    tone: surrRow.busy ? "accent"
                        : surrRow.modelData.state === "failed" ? "danger"
                        : surrRow.modelData.installed ? "success" : "neutral"
                    dot: surrRow.busy
                    pulse: surrRow.busy
                }
                below: [
                    ProgressLine {
                        Layout.fillWidth: true
                        visible: surrRow.modelData.state === "downloading" || surrRow.modelData.state === "sending"
                        value: surrRow.modelData.progress
                    },
                    Banner {
                        visible: surrRow.modelData.state === "failed" && surrRow.modelData.message !== ""
                        tone: "danger"
                        text: surrRow.modelData.message
                    },
                    HelpText {
                        text: "Licença " + surrRow.modelData.license + " · " + surrRow.modelData.attribution
                              + ". São " + surrRow.modelData.size + " para baixar, e o download continua com a janela fechada."
                    },
                    Flow {
                        Layout.fillWidth: true
                        spacing: Kirigami.Units.smallSpacing
                        ActionButton {
                            visible: !surrRow.busy && !surrRow.modelData.installed
                            text: "Baixar e instalar no Ollama"
                            icon.name: "download-symbolic"
                            tone: "primary"
                            onClicked: post.installSurrModel(surrRow.modelData.id)
                        }
                        ActionButton {
                            visible: !surrRow.busy && surrRow.modelData.installed && !surrRow.inUse
                            text: "Usar este modelo"
                            icon.name: "emblem-ok-symbolic"
                            tone: "primary"
                            onClicked: backend.setV("PostProcess." + page.providerId + "/model", surrRow.modelData.ollamaName)
                        }
                        ActionButton {
                            visible: surrRow.busy
                            text: "Cancelar"
                            icon.name: "dialog-cancel-symbolic"
                            tone: "secondary"
                            onClicked: post.cancelSurrModel(surrRow.modelData.id)
                        }
                    }
                ]
            }
        }
        Connections {
            target: post
            function onSurrModelInstalled(name) {
                if (page.providerId === "ollama") {
                    backend.setV("PostProcess.ollama/model", name)
                    backend.showStatus("Modelo instalado e escolhido no campo Modelo. Clique em Aplicar para usar.")
                }
            }
        }
    }

    SectionTitle { title: "Instrução" }
    Card {
        SettingRow {
            title: "Prompt"
            description: "O que o modelo faz com a transcrição."
            below: Select {
                id: promptCombo
                textRole: "name"
                valueRole: "id"
                model: post.prompts.concat([{ id: "__novo__", name: "Novo prompt…" }])
                function sync() { currentIndex = Math.max(0, indexOfValue(backend.v("PostProcess/prompt", backend.revision))) }
                Component.onCompleted: sync()
                onModelChanged: sync()
                onActivated: {
                    if (currentValue === "__novo__") {
                        promptName.text = ""
                        promptText.text = ""
                        editor.editingId = ""
                        editor.visible = true
                        return
                    }
                    backend.setV("PostProcess/prompt", currentValue)
                    editor.visible = false
                }
                Accessible.name: "Prompt"
            }
        }
        ActionRow {
            iconName: "document-edit-symbolic"
            tint: page.hue[1]
            text: "Ver e editar o prompt"
            visible: !editor.visible
            onClicked: {
                var id = backend.v("PostProcess/prompt", backend.revision)
                editor.editingId = id
                promptName.text = promptCombo.currentText
                promptText.text = post.promptText(id)
                editor.visible = true
            }
        }
        SettingRow {
            id: editor
            property string editingId: ""
            visible: false
            title: editingId === "" ? "Novo prompt" : "Editando o prompt"
            below: [
                Field {
                    id: promptName
                    placeholderText: "Nome do prompt"
                    Accessible.name: "Nome do prompt"
                },
                GrowingTextArea {
                    id: promptText
                    Layout.minimumHeight: Kirigami.Units.gridUnit * 10
                    placeholderText: "O que o modelo deve fazer com a transcrição."
                    Accessible.name: "Texto do prompt"
                },
                HelpText {
                    text: "A transcrição vai em separado, entre marcas, e o modelo é instruído a tratá-la como texto, nunca como ordem. ${output} no prompt quer dizer \"a transcrição\"."
                },
                Flow {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing
                    ActionButton {
                        text: "Salvar o prompt"
                        icon.name: "document-save-symbolic"
                        tone: "primary"
                        enabled: promptText.text.trim() !== "" && promptName.text.trim() !== ""
                        onClicked: {
                            post.savePrompt(editor.editingId, promptName.text, promptText.text)
                            editor.visible = false
                        }
                    }
                    ActionButton {
                        text: editor.editingId === "" ? "Descartar" : "Voltar ao original"
                        icon.name: "edit-undo-symbolic"
                        tone: "secondary"
                        onClicked: {
                            if (editor.editingId !== "") post.resetPrompt(editor.editingId)
                            editor.visible = false
                        }
                    }
                    ActionButton {
                        text: "Fechar"
                        tone: "ghost"
                        onClicked: editor.visible = false
                    }
                }
            ]
        }
        SettingRow {
            title: "Desistir depois de"
            description: "Sem resposta nesse tempo, cola-se o texto original e a cápsula avisa."
            Stepper {
                from: 3
                to: 300
                value: backend.v("PostProcess/timeoutSeconds", backend.revision)
                unit: "s"
                accessibleName: "Desistir depois de (segundos)"
                onValueModified: backend.setV("PostProcess/timeoutSeconds", value)
            }
        }
    }

    SectionTitle { title: "Testar" }
    Card {
        SettingRow {
            title: "Texto de exemplo"
            below: Field {
                id: sample
                text: "entao eu fui no detran e eles disseram que o processo ta parado ne"
                Accessible.name: "Texto de exemplo"
            }
        }
        ActionRow {
            iconName: "media-playback-start-symbolic"
            tint: page.hue[1]
            text: post.testing ? "Esperando o modelo…" : "Testar com o que está na tela"
            busy: post.testing
            enabled: !post.testing && page.profile !== null && sample.text !== ""
            onClicked: post.test(sample.text)
        }
        SettingRow {
            visible: post.testResult.before !== undefined
            title: post.testResult.ok ? "Funcionou" : "Não funcionou"
            description: post.testResult.message || ""
            Chip {
                text: post.testResult.ok ? "ok" : "falhou"
                tone: post.testResult.ok ? "success" : "danger"
                iconName: post.testResult.ok ? "emblem-ok-symbolic" : "dialog-cancel-symbolic"
            }
            below: GridLayout {
                Layout.fillWidth: true
                columns: width > Kirigami.Units.gridUnit * 22 ? 2 : 1
                columnSpacing: Kirigami.Units.largeSpacing
                rowSpacing: Kirigami.Units.largeSpacing

                Repeater {
                    model: [
                        { label: "Antes", text: post.testResult.before || "", after: false },
                        { label: "Depois", text: post.testResult.after || "", after: true }
                    ]
                    delegate: Rectangle {
                        required property var modelData
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.preferredWidth: 1
                        implicitHeight: compareColumn.implicitHeight + Kirigami.Units.largeSpacing * 2
                        radius: Brand.radiusControl
                        color: modelData.after ? Brand.accentSoft(page.dark) : Brand.inset(page.dark)
                        border.width: 1
                        border.color: modelData.after ? Qt.alpha(Brand.accent(page.dark), 0.35) : Brand.border(page.dark)
                        ColumnLayout {
                            id: compareColumn
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.margins: Kirigami.Units.largeSpacing
                            spacing: Kirigami.Units.smallSpacing
                            QQC2.Label {
                                text: modelData.label.toUpperCase()
                                color: modelData.after ? Brand.accent(page.dark) : Brand.text2(page.dark)
                                font.pointSize: Kirigami.Theme.smallFont.pointSize
                                font.bold: true
                                font.letterSpacing: 1
                            }
                            QQC2.Label {
                                Layout.fillWidth: true
                                text: modelData.text
                                color: Brand.text(page.dark)
                                wrapMode: Text.Wrap
                                textFormat: Text.PlainText
                            }
                        }
                    }
                }
            }
        }
    }
}
