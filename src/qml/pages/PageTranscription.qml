import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n
import "../components"
import "../components/Brand.js" as Brand

/*
 * Transcription: two modes. Local is surr's own engine, on this computer.
 * Cloud is a provider from the catalog (src/core/catalog/transcription.json)
 * or a server of yours: you pick the provider, the key and the model. Provider
 * and model follow the draft (Apply/OK); the key goes to KWallet right away, as
 * always. Without a key of its own, the Post-processing key for the same
 * provider applies (borrowed key), and saving another one here separates the
 * two.
 */
SurrPage {
    id: page
    title: KI18n.i18n("Transcription")
    subtitle: KI18n.i18n("Where the audio goes: a cloud provider, a server of yours or a model running on this computer.")

    readonly property bool isLocal: backend.provider === "local"
    // The cloud provider on screen: the active one, or the last one used while
    // Local is selected (going back to Cloud brings it back).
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
    // The list a provider returned is valid only for it: switching provider
    // goes back to the catalog's suggestions.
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

    // The two modes side by side: what each one means stays in sight.
    SectionTitle { title: KI18n.i18n("Mode") }
    GridLayout {
        Layout.fillWidth: true
        columns: width > Kirigami.Units.gridUnit * 20 ? 2 : 1
        columnSpacing: Kirigami.Units.largeSpacing
        rowSpacing: Kirigami.Units.largeSpacing

        Repeater {
            model: [
                { id: "cloud", label: KI18n.i18nc("@option transcription mode", "Cloud"), detail: KI18n.i18n("A provider on the internet or a server of yours. You choose the provider, the key and the model."), icon: "weather-overcast-symbolic", hue: 0 },
                { id: "local", label: KI18n.i18nc("@option transcription mode", "Local"), detail: KI18n.i18n("On this computer, no internet. The audio never leaves here."), icon: "computer-laptop-symbolic", hue: 1 }
            ]
            delegate: ChoiceCard {
                required property var modelData
                Layout.fillHeight: true
                text: modelData.label
                description: modelData.detail
                iconName: modelData.icon
                hue: Brand.hue(modelData.hue)
                selected: modelData.id === "local" ? page.isLocal : !page.isLocal
                // providerId, not cloudId: an id outside the catalog shows up as
                // Groq on screen, and Groq is what has to be saved.
                onClicked: backend.provider = modelData.id === "local" ? "local" : page.providerId
            }
        }
    }

    SectionTitle {
        title: KI18n.i18n("Provider")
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
                    Accessible.name: KI18n.i18n("Provider")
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
            title: KI18n.i18n("Server address")
            description: page.providerId === "custom"
                         ? KI18n.i18n("The server base, with or without /v1: speaches at http://localhost:8000, Ollama at http://localhost:11434, for example.")
                         : ""
            below: Field {
                text: page.baseUrl
                placeholderText: page.providerId === "cepify" ? "https://whisper.exemplo.com.br" : "http://localhost:8000"
                inputMethodHints: Qt.ImhUrlCharactersOnly
                onTextEdited: backend.setV("Transcription." + page.providerId + "/baseUrl", text)
                Accessible.name: KI18n.i18n("Server address")
            }
        }
        SettingRow {
            visible: page.profile !== null
            title: KI18n.i18n("Model")
            description: {
                var note = page.profile ? stt.modelNote(page.providerId, modelField.text) : ""
                if (note !== "") return note
                if (page.providerId === "custom") return KI18n.i18n("The name of the model the server expects.")
                return KI18n.i18n("Type the name or pick from the list.")
            }
            // A text field and a list kept apart on purpose: Qt's editable combo
            // replaces the text with the list's current item when the list
            // changes (on opening and when the provider's list arrives), and the
            // chosen model would vanish. Here the list only fills in the field.
            below: [
                Field {
                    id: modelField
                    text: page.modelValue
                    placeholderText: page.providerId === "custom" ? KI18n.i18n("the name the server expects") : ""
                    onTextEdited: backend.setV("Transcription." + page.providerId + "/model", text)
                    Accessible.name: KI18n.i18n("Model")
                },
                Flow {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing
                    Select {
                        id: modelPicker
                        visible: page.modelChoices.length > 0
                        width: Math.max(implicitWidth, Kirigami.Units.gridUnit * 12)
                        model: page.modelChoices
                        displayText: KI18n.i18n("Pick from the list")
                        onActivated: backend.setV("Transcription." + page.providerId + "/model", currentText)
                        Accessible.name: KI18n.i18n("Pick the model from the list")
                    }
                    ActionButton {
                        visible: page.profile !== null && page.profile.listsModels
                        text: KI18n.i18n("Fetch the model list")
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
        title: KI18n.i18n("API key")
        visible: !page.isLocal
    }
    Card {
        visible: !page.isLocal
        SettingRow {
            iconName: backend.walletAvailable ? "security-high-symbolic" : "data-warning"
            tint: backend.walletAvailable ? Brand.success(page.dark) : Brand.warning(page.dark)
            title: backend.walletAvailable ? KI18n.i18n("Keys are kept in KWallet") : KI18n.i18n("KWallet unavailable")
            description: backend.walletAvailable
                         ? (page.providerId === "groq"
                             ? KI18n.i18n("Never in a configuration file. The GROQ_API_KEY environment variable, if set, takes priority over the wallet.")
                             : KI18n.i18n("Never in a configuration file."))
                         : KI18n.i18n("Keys are kept in a local file with restricted permissions (0600).")
        }
        SettingRow {
            title: page.profile && !page.profile.needsKey ? KI18n.i18n("Key (optional)") : KI18n.i18n("API key")
            description: {
                switch (page.keySource) {
                case "own": return KI18n.i18n("Saved in KWallet for Transcription.")
                case "env": return KI18n.i18n("Comes from the GROQ_API_KEY environment variable.")
                case "borrowed": return KI18n.i18n("Comes from Post-processing, for the same provider. To use a different one only here, save it in this field.")
                }
                if (page.profile && !page.profile.needsKey) return KI18n.i18n("Only if the server asks for it.")
                return KI18n.i18n("Paste the key from your account with the provider.")
            }
            below: [
                PasswordField {
                    id: keyField
                    enabled: page.keySource !== "env"
                    placeholderText: {
                        switch (page.keySource) {
                        case "own": return KI18n.i18n("•••••••• (saved in KWallet)")
                        case "env": return KI18n.i18n("set by the environment variable")
                        case "borrowed": return KI18n.i18n("•••••••• (the one from Post-processing)")
                        }
                        return page.profile && page.profile.keyHint ? page.profile.keyHint : KI18n.i18n("paste the key here")
                    }
                    Connections {
                        target: page
                        function onProviderIdChanged() { keyField.text = "" }
                    }
                    Accessible.name: KI18n.i18n("API key")
                },
                Flow {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing
                    ActionButton {
                        visible: keyField.text !== ""
                        text: KI18n.i18n("Save key")
                        icon.name: "document-save-symbolic"
                        tone: "primary"
                        onClicked: { stt.saveKey(page.providerId, keyField.text); keyField.text = "" }
                    }
                    ActionButton {
                        visible: keyField.text === "" && page.keySource === "own"
                        text: KI18n.i18n("Remove key")
                        icon.name: "edit-delete-symbolic"
                        tone: "danger"
                        onClicked: stt.clearKey(page.providerId)
                    }
                    ActionButton {
                        visible: page.providerId === "groq" && page.keySource === "" && backend.legacyKeyAvailable()
                        text: KI18n.i18n("Import the key from Sussurro")
                        icon.name: "document-import-symbolic"
                        tone: "ghost"
                        onClicked: backend.importLegacyKey()
                    }
                    ActionButton {
                        visible: page.profile !== null && page.profile.keyUrl !== ""
                        text: KI18n.i18n("Where to create the key")
                        icon.name: "internet-services-symbolic"
                        tone: "ghost"
                        onClicked: Qt.openUrlExternally(page.profile.keyUrl)
                    }
                    ActionButton {
                        text: KI18n.i18n("Test connection")
                        icon.name: "network-connect-symbolic"
                        tone: "secondary"
                        onClicked: backend.testProvider()
                    }
                }
            ]
        }
    }

    SectionTitle { title: KI18n.i18n("Language") }
    Card {
        SettingRow {
            title: KI18n.i18n("Speech language")
            // Empty = automatic detection: the parameter is omitted. The API
            // expects ISO-639-1, so "pt", never "pt-BR".
            description: KI18n.i18n("Automatic detects it by itself; fixing the language avoids mix-ups in short phrases.")
            below: Segmented {
                options: [
                    { value: "", label: KI18n.i18nc("@option speech language", "Automatic") },
                    { value: "pt", label: KI18n.i18nc("@option speech language", "Portuguese") },
                    { value: "en", label: KI18n.i18nc("@option speech language", "English") },
                    { value: "es", label: KI18n.i18nc("@option speech language", "Spanish") }
                ]
                value: backend.language
                onActivated: (value) => backend.language = value
            }
        }
        ActionRow {
            visible: page.isLocal
            iconName: "drive-harddisk-symbolic"
            text: KI18n.i18n("Choose and download models…")
            description: KI18n.i18n("The local model is chosen on the Local models page.")
            onClicked: root.currentPage = 1
        }
    }
}
