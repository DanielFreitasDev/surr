import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n
import "../components"
import "../components/Brand.js" as Brand

/*
 * Local models: what is downloaded, what can be downloaded and which one to
 * use. The daemon does the downloading, so closing the window does not
 * interrupt a download; the chosen model, the accelerator and the unloading
 * follow the draft (Apply/OK) like the rest of the window.
 */
SurrPage {
    id: page
    title: KI18n.i18n("Local models")
    subtitle: KI18n.i18n("Transcription on this computer, without internet: the audio never leaves the machine.")

    SectionTitle { title: KI18n.i18n("Model in use") }
    Card {
        SettingRow {
            title: KI18n.i18n("Model")
            description: KI18n.i18n("Only models that are downloaded and verified appear. To use one, choose \"Local\" on the Transcription page.")
            below: Select {
                id: modelCombo
                textRole: "name"
                valueRole: "id"
                model: models.entries.filter(function (e) { return e.state === "ready" })
                displayText: currentIndex < 0 ? KI18n.i18n("No model downloaded") : currentText
                function sync() { currentIndex = indexOfValue(backend.v("Local/model", backend.revision)) }
                Component.onCompleted: sync()
                onModelChanged: sync()
                onActivated: backend.setV("Local/model", currentValue)
                Accessible.name: KI18n.i18n("Model")
            }
        }
        SettingRow {
            title: KI18n.i18n("Accelerator")
            description: {
                const a = backend.v("Local/accelerator", backend.revision)
                const base = a === "gpu" ? KI18n.i18n("Always the graphics card.")
                           : a === "cpu" ? KI18n.i18n("Always the processor.")
                           : KI18n.i18n("Automatic: the dedicated graphics card, otherwise the processor.")
                return KI18n.i18n("%1 If the graphics card fails, surr retries on the processor and tells you.", base)
            }
            below: Segmented {
                options: [
                    { value: "auto", label: KI18n.i18nc("@option accelerator", "Automatic") },
                    { value: "gpu", label: KI18n.i18nc("@option accelerator", "Graphics card") },
                    { value: "cpu", label: KI18n.i18nc("@option accelerator", "Processor") }
                ]
                value: backend.v("Local/accelerator", backend.revision)
                onActivated: (value) => backend.setV("Local/accelerator", value)
            }
        }
        SettingRow {
            visible: models.devices.length > 1
            title: KI18n.i18n("Graphics card")
            below: Select {
                textRole: "name"
                valueRole: "uuid"
                model: [{ uuid: "", name: KI18n.i18n("The one with the most memory (default)") }].concat(models.devices)
                Component.onCompleted: currentIndex = Math.max(0, indexOfValue(backend.v("Local/gpuDevice", 0)))
                onActivated: backend.setV("Local/gpuDevice", currentValue)
                Accessible.name: KI18n.i18n("Graphics card")
            }
        }
        SettingRow {
            title: KI18n.i18n("Unload from memory")
            description: KI18n.i18n("Minutes idle until the memory is freed; 0 = right after each dictation.")
            Stepper {
                from: 0
                to: 240
                value: backend.v("Local/unloadMinutes", backend.revision)
                unit: KI18n.i18nc("@item:valuesuffix minutes", "min")
                accessibleName: KI18n.i18n("Unload from memory after (minutes)")
                onValueModified: backend.setV("Local/unloadMinutes", value)
            }
        }
        ActionRow {
            iconName: "media-playback-start-symbolic"
            text: models.testing ? KI18n.i18n("Testing…") : KI18n.i18n("Test with the sample clip")
            busy: models.testing
            enabled: !models.testing && modelCombo.currentIndex >= 0
            description: models.testResult !== "" ? models.testResult
                       : KI18n.i18n("Loads the chosen model, with the chosen accelerator, and transcribes 7 s of Portuguese.")
            onClicked: models.test()
        }
    }

    SectionTitle { title: KI18n.i18n("Catalog") }
    Repeater {
        model: models.entries
        delegate: Card {
            id: entry
            required property var modelData
            required property int index
            readonly property string modelState: modelData.state
            Layout.bottomMargin: Kirigami.Units.largeSpacing
            highlighted: modelState === "downloading"
            padding: Kirigami.Units.gridUnit

            ColumnLayout {
                Layout.fillWidth: true
                spacing: Kirigami.Units.smallSpacing

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.largeSpacing
                    Rectangle {
                        Layout.alignment: Qt.AlignTop
                        implicitWidth: Math.round(Kirigami.Units.gridUnit * 2.1)
                        implicitHeight: implicitWidth
                        radius: Brand.radiusControl
                        gradient: Gradient {
                            GradientStop { position: 0; color: entry.modelState === "ready" ? Brand.hue(1)[0] : Brand.mutedHue(page.dark)[0] }
                            GradientStop { position: 1; color: entry.modelState === "ready" ? Brand.hue(1)[1] : Brand.mutedHue(page.dark)[1] }
                        }
                        Kirigami.Icon {
                            anchors.centerIn: parent
                            implicitWidth: Kirigami.Units.iconSizes.small
                            implicitHeight: Kirigami.Units.iconSizes.small
                            source: "drive-harddisk-symbolic"
                            color: entry.modelState === "ready" ? Brand.onAccent : Brand.text2(page.dark)
                            isMask: true
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Kirigami.Units.smallSpacing
                        Flow {
                            Layout.fillWidth: true
                            spacing: Kirigami.Units.smallSpacing
                            QQC2.Label {
                                text: entry.modelData.name
                                color: Brand.text(page.dark)
                                font.bold: true
                                textFormat: Text.PlainText
                            }
                            Chip {
                                visible: entry.modelData.isDefault === true
                                text: KI18n.i18n("recommended")
                                tone: "accent"
                                iconName: "starred-symbolic"
                            }
                        }
                        QQC2.Label {
                            Layout.fillWidth: true
                            text: entry.modelData.description
                            color: Brand.text2(page.dark)
                            wrapMode: Text.Wrap
                            textFormat: Text.PlainText
                        }
                    }
                    Chip {
                        Layout.alignment: Qt.AlignTop
                        text: {
                            switch (entry.modelState) {
                            case "ready": return KI18n.i18n("Downloaded")
                            case "downloading": return KI18n.i18n("Downloading %1%", Math.round(entry.modelData.progress * 100))
                            case "verifying": return KI18n.i18n("Verifying…")
                            case "corrupt": return KI18n.i18n("Corrupted file")
                            default: return entry.modelData.size
                            }
                        }
                        tone: entry.modelState === "corrupt" ? "danger"
                            : entry.modelState === "ready" ? "success"
                            : entry.modelState === "downloading" || entry.modelState === "verifying" ? "accent"
                            : "neutral"
                        dot: entry.modelState === "downloading" || entry.modelState === "verifying"
                        pulse: dot
                    }
                }

                Flow {
                    Layout.fillWidth: true
                    Layout.topMargin: Kirigami.Units.smallSpacing
                    visible: !entry.modelData.custom
                    spacing: Kirigami.Units.smallSpacing
                    Chip { text: entry.modelData.size || ""; visible: text !== "" }
                    Chip { text: entry.modelData.languages || ""; visible: text !== ""; iconName: "globe-symbolic" }
                    Chip { visible: entry.modelData.recommendedCpu === true; text: KI18n.i18n("good on the processor too"); tone: "success" }
                }
                HelpText {
                    visible: !entry.modelData.custom && !!entry.modelData.wer
                    text: KI18n.i18n("Error rate: %1", entry.modelData.wer || "")
                }
                HelpText {
                    visible: !entry.modelData.custom && entry.modelData.license !== undefined
                    // The binding is evaluated even while hidden: a custom model has
                    // no license, and KI18n warns about a missing argument.
                    text: entry.modelData.attribution ? KI18n.i18n("License %1 · %2", entry.modelData.license || "", entry.modelData.attribution)
                                                   : KI18n.i18n("License %1", entry.modelData.license || "")
                    opacity: 0.85
                }
                ProgressLine {
                    Layout.topMargin: Kirigami.Units.smallSpacing
                    visible: entry.modelState === "downloading"
                    value: entry.modelData.progress
                }
                RowLayout {
                    Layout.topMargin: Kirigami.Units.smallSpacing
                    spacing: Kirigami.Units.smallSpacing
                    visible: downloadButton.visible || cancelButton.visible || deleteButton.visible
                    ActionButton {
                        id: downloadButton
                        visible: !entry.modelData.custom && (entry.modelState === "absent" || entry.modelState === "corrupt")
                        text: KI18n.i18nc("@action:button", "Download")
                        icon.name: "download-symbolic"
                        tone: "primary"
                        onClicked: models.download(entry.modelData.id)
                    }
                    ActionButton {
                        id: cancelButton
                        visible: entry.modelState === "downloading"
                        text: KI18n.i18nc("@action:button", "Cancel")
                        icon.name: "dialog-cancel-symbolic"
                        tone: "secondary"
                        onClicked: models.cancelDownload(entry.modelData.id)
                    }
                    ActionButton {
                        id: deleteButton
                        visible: entry.modelState === "ready" || entry.modelState === "corrupt"
                        text: KI18n.i18nc("@action:button", "Delete")
                        icon.name: "edit-delete-symbolic"
                        tone: "dangerQuiet"
                        onClicked: {
                            confirmDelete.modelId = entry.modelData.id
                            confirmDelete.modelName = entry.modelData.name
                            confirmDelete.open()
                        }
                    }
                }
            }
        }
    }

    HelpText {
        Layout.topMargin: Kirigami.Units.smallSpacing
        Layout.leftMargin: Kirigami.Units.smallSpacing
        text: models.benchNote
        visible: text !== ""
    }

    ConfirmDialog {
        id: confirmDelete
        property string modelId
        property string modelName
        title: KI18n.i18n("Delete the model?")
        message: KI18n.i18n("\"%1\" is removed from the disk. To use it again, you will have to download it again.", modelName)
        confirmText: KI18n.i18nc("@action:button", "Delete")
        onAccepted: models.remove(modelId)
    }
}
