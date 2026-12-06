/*
 * The Post-processing page, with a fake backend and "post": what the person
 * chose in the Model field must not change by itself.
 *
 * Until 0.8.0, the field was a Qt editable combo, which replaces the text with
 * the current list item when the list changes; since the field saved everything
 * that changed, "Fetch the model list" replaced the chosen model with the
 * first one in the list and saved it in the draft
 * (docs/learning/gotcha-editable-combo-replaces-text.md). Each case turns red
 * if that comes back.
 */
import QtQuick
import QtTest
import "../../src/qml/pages"

Item {
    width: 900
    height: 1600

    // The window draft: v() reads, setV() writes and bumps the revision.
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
        property var prompts: [{ id: "natural", name: "Natural dictation" }]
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
        // The list arrives with another model first.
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
        name: "PostProcessing"
        when: windowShown

        function model() { return backend.draft["PostProcess.ollama/model"] }

        function test_openingDoesNotChangeTheModel() {
            wait(100)
            compare(model(), "surr-ditado:e2b")
            compare(backend.revision, 0, "opening the page must not dirty the draft")
        }

        function test_listDoesNotReplaceTheChosenModel() {
            post.listModels("ollama")
            wait(100)
            compare(model(), "surr-ditado:e2b")
            post.models = ["another-model"]
            wait(100)
            compare(model(), "surr-ditado:e2b")
        }
    }
}
