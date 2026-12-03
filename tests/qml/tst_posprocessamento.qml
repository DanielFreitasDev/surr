/*
 * Página Pós-processamento, com o backend e o "post" falsos: o que a pessoa
 * escolheu no campo Modelo não pode mudar sozinho.
 *
 * Até a 0.8.0, o campo era um combo editável do Qt, que troca o texto pelo
 * item atual da lista quando a lista muda; como o campo gravava tudo o que
 * mudava, "Buscar a lista de modelos" trocava o modelo escolhido pelo
 * primeiro da lista e o gravava no rascunho
 * (docs/learning/gotcha-combo-editavel-troca-o-texto.md). Cada caso fica
 * vermelho se isso voltar.
 */
import QtQuick
import QtTest
import "../../src/qml/pages"

Item {
    width: 900
    height: 1600

    // O rascunho da janela: v() lê, setV() grava e muda a revisão.
    QtObject {
        id: backend
        property int revision: 0
        property var draft: ({
            "PostProcess/enabled": true,
            "PostProcess/always": false,
            "PostProcess/provider": "ollama",
            "PostProcess/prompt": "natural",
            "PostProcess/timeoutSeconds": 30,
            "PostProcess.ollama/model": "surr-ditado:e2b",
            "PostProcess.ollama/baseUrl": ""
        })
        function v(key, rev) { return draft[key] !== undefined ? draft[key] : "" }
        function setV(key, value) {
            if (draft[key] === value) return
            draft[key] = value
            revision++
        }
        function showStatus(message) {}
    }

    QtObject {
        id: post
        signal surrModelInstalled(string ollamaName)
        property var providers: [{ id: "ollama", name: "Ollama (local)", baseUrl: "http://localhost:11434/v1",
                                   local: true, custom: false, needsKey: false, defaultModel: "", modelHint: "" }]
        property var prompts: [{ id: "natural", name: "Ditado natural" }]
        property var models: []
        property string modelsError: ""
        property var testResult: ({})
        property bool testing: false
        property int keysRevision: 0
        property var surrModels: [{ id: "surr-ditado-e2b", name: "surr-ditado", description: "", ollamaName: "surr-ditado:e2b",
                                    installed: true, state: "idle", message: "", progress: 0 }]
        function hasKey(provider, revision) { return false }
        function keySource(provider, revision) { return "" }
        function saveKey(provider, key) {}
        function clearKey(provider) {}
        // A lista chega com outro modelo em primeiro lugar.
        function listModels(provider) { models = ["gemma4:12b-it-qat", "nemotron-3.5-bolt:e4b", "surr-ditado:e2b"] }
        function promptText(id) { return "" }
        function savePrompt(id, name, text) {}
        function resetPrompt(id) {}
        function test(text) {}
        function refreshSurrModels() {}
        function installSurrModel(id) {}
        function cancelSurrModel(id) {}
    }

    PagePostProcess {
        id: page
        anchors.fill: parent
    }

    TestCase {
        name: "PosProcessamento"
        when: windowShown

        function modelo() { return backend.draft["PostProcess.ollama/model"] }

        function test_abrirNaoMudaOModelo() {
            wait(100)
            compare(modelo(), "surr-ditado:e2b")
            compare(backend.revision, 0, "abrir a página não pode sujar o rascunho")
        }

        function test_listaNaoTrocaOModeloEscolhido() {
            post.listModels("ollama")
            wait(100)
            compare(modelo(), "surr-ditado:e2b")
            post.models = ["outro-modelo"]
            wait(100)
            compare(modelo(), "surr-ditado:e2b")
        }
    }
}
