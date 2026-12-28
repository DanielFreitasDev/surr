import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n
import "../components"
import "../components/Brand.js" as Brand

/*
 * Post-processing: an LLM cleans up the transcription before pasting. You turn
 * it on and pick the provider and the model; the key goes to KWallet right away
 * (like the transcription ones), and edited prompts are also saved right away —
 * the rest follows the draft (Apply/OK). If the LLM fails, takes too long or
 * returns something odd, the original text is pasted and the capsule warns.
 */
SurrPage {
    id: page
    title: KI18n.i18n("Post-processing")
    subtitle: KI18n.i18n("A language model fixes punctuation, capitalization and stumbles before pasting.")

    readonly property string providerId: backend.v("PostProcess/provider", backend.revision)
    readonly property var profile: {
        for (var i = 0; i < post.providers.length; ++i) {
            if (post.providers[i].id === providerId) return post.providers[i]
        }
        return null
    }

    SectionTitle { title: KI18n.i18n("When to use") }
    Card {
        SwitchRow {
            text: KI18n.i18n("Turn on post-processing")
            description: KI18n.i18n("With it on, the optional \"Dictate with post-processing\" shortcut runs the text through the model.")
            checked: backend.v("PostProcess/enabled", backend.revision)
            onToggled: backend.setV("PostProcess/enabled", checked)
        }
        SwitchRow {
            text: KI18n.i18n("On every dictation")
            description: KI18n.i18n("Also on the regular shortcut. Each dictation takes a few seconds longer.")
            enabled: backend.v("PostProcess/enabled", backend.revision)
            checked: backend.v("PostProcess/always", backend.revision)
            onToggled: backend.setV("PostProcess/always", checked)
        }
    }

    SectionTitle { title: KI18n.i18n("Provider") }
    Card {
        SettingRow {
            description: page.profile && page.profile.local
                ? KI18n.i18n("Runs on your computer: the text never leaves the machine. The server needs to be running.")
                : KI18n.i18n("The transcription text goes to this service. The audio, never.")
            below: Select {
                id: providerCombo
                textRole: "label"
                valueRole: "id"
                model: [{ id: "", label: KI18n.i18n("Choose…") }].concat(post.providers.map(function (p) {
                    return { id: p.id, label: p.local ? KI18n.i18n("%1 (on this computer)", p.name) : p.name }
                }))
                Component.onCompleted: currentIndex = Math.max(0, indexOfValue(page.providerId))
                onActivated: {
                    backend.setV("PostProcess/provider", currentValue)
                    post.listModels(currentValue)
                }
                Accessible.name: KI18n.i18n("Provider")
            }
        }
        SettingRow {
            visible: page.profile !== null
            title: KI18n.i18n("Address")
            below: Field {
                text: page.providerId === "" ? "" : backend.v("PostProcess." + page.providerId + "/baseUrl", backend.revision)
                placeholderText: page.profile ? (page.profile.baseUrl !== "" ? page.profile.baseUrl : "https://…/v1") : ""
                inputMethodHints: Qt.ImhUrlCharactersOnly
                onTextEdited: backend.setV("PostProcess." + page.providerId + "/baseUrl", text)
                // The surr model's "Installed" is what this address answers.
                onEditingFinished: if (page.providerId === "ollama") post.refreshSurrModels()
                Accessible.name: KI18n.i18n("Address")
            }
        }
        SettingRow {
            visible: page.profile !== null
            title: page.profile && !page.profile.needsKey ? KI18n.i18n("Key (optional)") : KI18n.i18n("API key")
            // Without a key of its own, the Transcription key for the same
            // provider applies (borrowed key, only at the official address).
            readonly property string source: page.providerId === "" ? "" : post.keySource(page.providerId, post.keysRevision)
            description: source === "borrowed"
                         ? KI18n.i18n("Comes from Transcription, for the same provider. To use a different one only here, save it in this field.")
                         : KI18n.i18n("Saved the moment you click save, outside Apply.")
            below: [
                PasswordField {
                    id: keyField
                    placeholderText: post.hasKey(page.providerId, post.keysRevision) ? KI18n.i18n("•••••••• (saved in KWallet)")
                                   : post.keySource(page.providerId, post.keysRevision) === "borrowed" ? KI18n.i18n("•••••••• (the one from Transcription)")
                                   : KI18n.i18n("paste the key here")
                    Accessible.name: page.profile && !page.profile.needsKey ? KI18n.i18n("Key (optional)") : KI18n.i18n("API key")
                },
                Flow {
                    Layout.fillWidth: true
                    // Never from the buttons' own `visible`: inside a hidden row
                    // it always reads false, and the row never came back
                    // (docs/learning/bug-save-key-button-never-appeared.md).
                    visible: keyField.text !== "" || post.hasKey(page.providerId, post.keysRevision)
                    spacing: Kirigami.Units.smallSpacing
                    ActionButton {
                        id: saveKey
                        visible: keyField.text !== ""
                        text: KI18n.i18n("Save key")
                        icon.name: "document-save-symbolic"
                        tone: "primary"
                        onClicked: { post.saveKey(page.providerId, keyField.text); keyField.text = "" }
                    }
                    ActionButton {
                        id: removeKey
                        visible: keyField.text === "" && post.hasKey(page.providerId, post.keysRevision)
                        text: KI18n.i18n("Remove key")
                        icon.name: "edit-delete-symbolic"
                        tone: "danger"
                        onClicked: post.clearKey(page.providerId)
                    }
                }
            ]
        }
        SettingRow {
            visible: page.profile !== null
            title: KI18n.i18n("Model")
            description: page.profile && page.profile.defaultModel ? KI18n.i18n("Default: %1.", page.profile.defaultModel)
                       : page.profile && page.profile.modelHint ? page.profile.modelHint
                       : KI18n.i18n("Pick from the list or type the name.")
            // A text field and a list kept apart, as in Transcription: Qt's
            // editable combo replaces the text with the list's current item
            // when the list changes, and "Fetch the model list" saved the
            // first one in the list in place of the chosen model (up to 0.8.0).
            // The list only fills in the field.
            below: [
                Field {
                    id: modelField
                    text: page.providerId === "" ? "" : backend.v("PostProcess." + page.providerId + "/model", backend.revision)
                    placeholderText: page.profile && page.profile.defaultModel ? page.profile.defaultModel : ""
                    onTextEdited: if (page.providerId !== "") backend.setV("PostProcess." + page.providerId + "/model", text)
                    Accessible.name: KI18n.i18n("Model")
                },
                Flow {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing
                    Select {
                        id: modelPicker
                        visible: post.models.length > 0
                        width: Math.max(implicitWidth, Kirigami.Units.gridUnit * 12)
                        model: post.models
                        displayText: KI18n.i18n("Pick from the list")
                        onActivated: backend.setV("PostProcess." + page.providerId + "/model", currentText)
                        Accessible.name: KI18n.i18n("Pick the model from the list")
                    }
                    ActionButton {
                        text: KI18n.i18n("Fetch the model list")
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

    // 0.6: the model trained for surr. The daemon downloads and installs it (the
    // download goes on with the window closed); here only the request and the
    // state.
    SectionTitle {
        title: KI18n.i18n("Model trained for surr")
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
                        case "checking": return KI18n.i18n("Checking Ollama…")
                        case "downloading": return KI18n.i18n("Downloading %1%", Math.round(surrRow.modelData.progress * 100))
                        case "sending": return KI18n.i18n("Handing over to Ollama %1%", Math.round(surrRow.modelData.progress * 100))
                        case "creating": return KI18n.i18n("Creating in Ollama…")
                        case "failed": return KI18n.i18nc("@label status chip", "Not installed")
                        }
                        return surrRow.inUse ? KI18n.i18nc("@label status chip", "In use") : surrRow.modelData.installed ? KI18n.i18nc("@label status chip", "Installed") : surrRow.modelData.size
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
                        text: KI18n.i18n("License %1 · %2. The download is %3, and it goes on with the window closed.", surrRow.modelData.license, surrRow.modelData.attribution, surrRow.modelData.size)
                    },
                    Flow {
                        Layout.fillWidth: true
                        spacing: Kirigami.Units.smallSpacing
                        ActionButton {
                            visible: !surrRow.busy && !surrRow.modelData.installed
                            text: KI18n.i18n("Download and install in Ollama")
                            icon.name: "download-symbolic"
                            tone: "primary"
                            onClicked: post.installSurrModel(surrRow.modelData.id)
                        }
                        ActionButton {
                            visible: !surrRow.busy && surrRow.modelData.installed && !surrRow.inUse
                            text: KI18n.i18n("Use this model")
                            icon.name: "emblem-ok-symbolic"
                            tone: "primary"
                            onClicked: backend.setV("PostProcess." + page.providerId + "/model", surrRow.modelData.ollamaName)
                        }
                        ActionButton {
                            visible: surrRow.busy
                            text: KI18n.i18nc("@action:button", "Cancel")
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
                    backend.showStatus(KI18n.i18n("Model installed and chosen in the Model field. Click Apply to use it."))
                }
            }
        }
    }

    SectionTitle { title: KI18n.i18n("Instruction") }
    Card {
        SettingRow {
            title: KI18n.i18n("Prompt")
            description: KI18n.i18n("What the model does with the transcription.")
            below: Select {
                id: promptCombo
                textRole: "name"
                valueRole: "id"
                model: post.prompts.concat([{ id: "__new__", name: KI18n.i18n("New prompt…") }])
                function sync() { currentIndex = Math.max(0, indexOfValue(backend.v("PostProcess/prompt", backend.revision))) }
                Component.onCompleted: sync()
                onModelChanged: sync()
                onActivated: {
                    if (currentValue === "__new__") {
                        promptName.text = ""
                        promptText.text = ""
                        editor.editingId = ""
                        editor.visible = true
                        return
                    }
                    backend.setV("PostProcess/prompt", currentValue)
                    editor.visible = false
                }
                Accessible.name: KI18n.i18n("Prompt")
            }
        }
        ActionRow {
            iconName: "document-edit-symbolic"
            tint: page.hue[1]
            text: KI18n.i18n("View and edit the prompt")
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
            title: editingId === "" ? KI18n.i18n("New prompt") : KI18n.i18n("Editing the prompt")
            below: [
                Field {
                    id: promptName
                    placeholderText: KI18n.i18n("Prompt name")
                    Accessible.name: KI18n.i18n("Prompt name")
                },
                GrowingTextArea {
                    id: promptText
                    Layout.minimumHeight: Kirigami.Units.gridUnit * 10
                    placeholderText: KI18n.i18n("What the model should do with the transcription.")
                    Accessible.name: KI18n.i18n("Prompt text")
                },
                HelpText {
                    text: KI18n.i18n("The transcription goes in separately, between markers, and the model is told to treat it as text, never as an order. ${output} in the prompt means \"the transcription\".")
                },
                Flow {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing
                    ActionButton {
                        text: KI18n.i18n("Save prompt")
                        icon.name: "document-save-symbolic"
                        tone: "primary"
                        enabled: promptText.text.trim() !== "" && promptName.text.trim() !== ""
                        onClicked: {
                            post.savePrompt(editor.editingId, promptName.text, promptText.text)
                            editor.visible = false
                        }
                    }
                    ActionButton {
                        text: editor.editingId === "" ? KI18n.i18nc("@action:button", "Discard") : KI18n.i18nc("@action:button", "Back to the original")
                        icon.name: "edit-undo-symbolic"
                        tone: "secondary"
                        onClicked: {
                            if (editor.editingId !== "") post.resetPrompt(editor.editingId)
                            editor.visible = false
                        }
                    }
                    ActionButton {
                        text: KI18n.i18nc("@action:button", "Close")
                        tone: "ghost"
                        onClicked: editor.visible = false
                    }
                }
            ]
        }
        SettingRow {
            title: KI18n.i18n("Give up after")
            description: KI18n.i18n("With no answer in that time, the original text is pasted and the capsule warns.")
            Stepper {
                from: 3
                to: 300
                value: backend.v("PostProcess/timeoutSeconds", backend.revision)
                unit: KI18n.i18nc("@label unit: seconds", "s")
                accessibleName: KI18n.i18n("Give up after (seconds)")
                onValueModified: backend.setV("PostProcess/timeoutSeconds", value)
            }
        }
    }

    SectionTitle { title: KI18n.i18nc("@title:group", "Test") }
    Card {
        SettingRow {
            title: KI18n.i18n("Sample text")
            below: Field {
                id: sample
                text: "entao eu fui no detran e eles disseram que o processo ta parado ne"
                Accessible.name: KI18n.i18n("Sample text")
            }
        }
        ActionRow {
            iconName: "media-playback-start-symbolic"
            tint: page.hue[1]
            text: post.testing ? KI18n.i18n("Waiting for the model…") : KI18n.i18n("Test with what is on screen")
            busy: post.testing
            enabled: !post.testing && page.profile !== null && sample.text !== ""
            onClicked: post.test(sample.text)
        }
        SettingRow {
            visible: post.testResult.before !== undefined
            title: post.testResult.ok ? KI18n.i18n("It worked") : KI18n.i18n("It did not work")
            description: post.testResult.message || ""
            Chip {
                text: post.testResult.ok ? KI18n.i18nc("@label status chip", "ok") : KI18n.i18nc("@label status chip", "failed")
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
                        { label: KI18n.i18nc("@label test result column", "Before"), text: post.testResult.before || "", after: false },
                        { label: KI18n.i18nc("@label test result column", "After"), text: post.testResult.after || "", after: true }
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
