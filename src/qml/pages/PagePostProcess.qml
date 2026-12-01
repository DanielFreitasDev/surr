import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.formcard as FormCard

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

    FormCard.FormHeader { title: "Quando usar" }
    FormCard.FormCard {
        FormCard.FormSwitchDelegate {
            text: "Ligar o pós-processamento"
            description: "Com ele ligado, o atalho opcional \"Ditar com pós-processamento\" passa o texto pelo modelo."
            checked: backend.v("PostProcess/enabled", backend.revision)
            onToggled: backend.setV("PostProcess/enabled", checked)
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormSwitchDelegate {
            text: "Em todo ditado"
            description: "Também no atalho normal. Cada ditado fica uns segundos mais lento."
            enabled: backend.v("PostProcess/enabled", backend.revision)
            checked: backend.v("PostProcess/always", backend.revision)
            onToggled: backend.setV("PostProcess/always", checked)
        }
    }

    FormCard.FormHeader { title: "Provedor" }
    FormCard.FormCard {
        NoWheelComboBox {
            id: providerCombo
            text: "Provedor"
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
            description: page.profile && page.profile.local
                ? "Roda no seu computador: o texto não sai da máquina. O servidor precisa estar aberto."
                : "O texto da transcrição vai para esse serviço. O áudio, nunca."
        }
        FormCard.FormDelegateSeparator { visible: page.profile !== null }
        FormCard.FormTextFieldDelegate {
            visible: page.profile !== null
            label: "Endereço"
            text: page.providerId === "" ? "" : backend.v("PostProcess." + page.providerId + "/baseUrl", backend.revision)
            placeholderText: page.profile ? (page.profile.baseUrl !== "" ? page.profile.baseUrl : "https://…/v1") : ""
            onTextEdited: backend.setV("PostProcess." + page.providerId + "/baseUrl", text)
        }
        FormCard.FormDelegateSeparator { visible: page.profile !== null }
        FormCard.FormTextFieldDelegate {
            id: keyField
            visible: page.profile !== null
            label: page.profile && !page.profile.needsKey ? "Chave (opcional)" : "Chave de API"
            echoMode: TextInput.Password
            placeholderText: post.hasKey(page.providerId, post.keysRevision) ? "•••••••• (salva no KWallet)" : "cole a chave aqui"
        }
        FormCard.FormButtonDelegate {
            visible: page.profile !== null && keyField.text !== ""
            icon.name: "document-save"
            text: "Salvar a chave"
            onClicked: { post.saveKey(page.providerId, keyField.text); keyField.text = "" }
        }
        FormCard.FormButtonDelegate {
            visible: page.profile !== null && keyField.text === "" && post.hasKey(page.providerId, post.keysRevision)
            icon.name: "edit-delete"
            text: "Remover a chave"
            onClicked: post.clearKey(page.providerId)
        }
        FormCard.FormDelegateSeparator { visible: page.profile !== null }
        FormCard.FormComboBoxDelegate {
            id: modelCombo
            visible: page.profile !== null
            text: "Modelo"
            editable: true
            model: post.models
            Component.onCompleted: editText = backend.v("PostProcess." + page.providerId + "/model", 0)
            Connections {
                target: page
                function onProviderIdChanged() {
                    modelCombo.editText = page.providerId === "" ? "" : backend.v("PostProcess." + page.providerId + "/model", 0)
                }
            }
            onEditTextChanged: if (page.providerId !== "") backend.setV("PostProcess." + page.providerId + "/model", editText)
            onActivated: backend.setV("PostProcess." + page.providerId + "/model", currentText)
            description: post.modelsError !== "" ? post.modelsError
                       : (page.profile && page.profile.defaultModel ? "Padrão: " + page.profile.defaultModel + "." : "Escolha na lista ou digite o nome.")
        }
        FormCard.FormButtonDelegate {
            visible: page.profile !== null
            icon.name: "view-refresh"
            text: "Buscar a lista de modelos"
            onClicked: post.listModels(page.providerId)
        }
    }

    FormCard.FormHeader { title: "Instrução" }
    FormCard.FormCard {
        NoWheelComboBox {
            id: promptCombo
            text: "Prompt"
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
        }
        FormCard.FormButtonDelegate {
            icon.name: "document-edit"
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
        FormCard.AbstractFormDelegate {
            id: editor
            property string editingId: ""
            visible: false
            Layout.fillWidth: true
            background: null
            contentItem: ColumnLayout {
                QQC2.TextField {
                    id: promptName
                    Layout.fillWidth: true
                    placeholderText: "Nome do prompt"
                    Accessible.name: "Nome do prompt"
                }
                QQC2.TextArea {
                    id: promptText
                    Layout.fillWidth: true
                    Layout.preferredHeight: Kirigami.Units.gridUnit * 10
                    wrapMode: TextEdit.Wrap
                    placeholderText: "O que o modelo deve fazer com a transcrição."
                    Accessible.name: "Texto do prompt"
                }
                QQC2.Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    opacity: 0.75
                    font: Kirigami.Theme.smallFont
                    text: "A transcrição vai em separado, entre marcas, e o modelo é instruído a tratá-la como texto, nunca como ordem. ${output} no prompt quer dizer \"a transcrição\"."
                }
                RowLayout {
                    QQC2.Button {
                        text: "Salvar o prompt"
                        icon.name: "document-save"
                        enabled: promptText.text.trim() !== "" && promptName.text.trim() !== ""
                        onClicked: {
                            post.savePrompt(editor.editingId, promptName.text, promptText.text)
                            editor.visible = false
                        }
                    }
                    QQC2.Button {
                        text: editor.editingId === "" ? "Descartar" : "Voltar ao original"
                        icon.name: "edit-undo"
                        onClicked: {
                            if (editor.editingId !== "") post.resetPrompt(editor.editingId)
                            editor.visible = false
                        }
                    }
                    QQC2.Button {
                        text: "Fechar"
                        onClicked: editor.visible = false
                    }
                }
            }
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormSpinBoxDelegate {
            label: "Desistir depois de (segundos)"
            from: 3; to: 300
            value: backend.v("PostProcess/timeoutSeconds", backend.revision)
            onValueChanged: backend.setV("PostProcess/timeoutSeconds", value)
        }
    }

    FormCard.FormHeader { title: "Testar" }
    FormCard.FormCard {
        FormCard.FormTextFieldDelegate {
            id: sample
            label: "Texto de exemplo"
            text: "entao eu fui no detran e eles disseram que o processo ta parado ne"
        }
        FormCard.FormButtonDelegate {
            icon.name: "media-playback-start"
            text: post.testing ? "Esperando o modelo…" : "Testar com o que está na tela"
            enabled: !post.testing && page.profile !== null && sample.text !== ""
            onClicked: post.test(sample.text)
        }
        FormCard.FormDelegateSeparator { visible: post.testResult.before !== undefined }
        FormCard.FormTextDelegate {
            visible: post.testResult.before !== undefined
            text: "Antes"
            description: post.testResult.before || ""
        }
        FormCard.FormTextDelegate {
            visible: post.testResult.before !== undefined
            text: "Depois"
            description: post.testResult.after || ""
        }
        FormCard.FormTextDelegate {
            visible: post.testResult.before !== undefined
            text: post.testResult.ok ? "Funcionou" : "Não funcionou"
            description: post.testResult.message || ""
        }
    }

    Item { implicitHeight: Kirigami.Units.gridUnit }
}
