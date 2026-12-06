import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Dialogs
import QtQuick.Layouts
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import org.kde.ki18n
import "../components"
import "../components/Brand.js" as Brand

/*
 * Transcribe an audio or video file. Runs in this process, with its own
 * engine: dictation by shortcut keeps working while the file is being
 * transcribed. The result goes to the history (without a copy of the audio).
 */
SurrPage {
    id: page
    title: KI18n.i18n("File")
    // Non-breaking hyphens (U+2011): the line does not break in the middle of the command.
    subtitle: KI18n.i18n("Transcribe a recording, a meeting or a video. Also from the command line: surr \u2011\u2011transcribe <file>.")

    property string chosenUrl: ""

    FileDialog {
        id: openDialog
        nameFilters: [KI18n.i18n("Audio and video (*.wav *.mp3 *.m4a *.ogg *.opus *.flac *.mp4 *.mkv *.webm *.aac *.wma *.mov)"), KI18n.i18n("All files (*)")]
        onAccepted: page.chosenUrl = selectedFile
    }
    FileDialog {
        id: saveDialog
        fileMode: FileDialog.SaveFile
        nameFilters: [KI18n.i18n("Text (*.txt)"), KI18n.i18n("Markdown (*.md)"), KI18n.i18n("SubRip subtitles (*.srt)"), KI18n.i18n("WebVTT subtitles (*.vtt)")]
        defaultSuffix: "txt"
        onAccepted: if (fileJob.save(selectedFile)) backend.showStatus(KI18n.i18n("Transcription saved."))
    }

    SectionTitle { title: KI18n.i18n("File") }

    // The drop area: a dashed border that lights up in the page gradient
    // when a file is dragged over it.
    Item {
        id: dropZone
        Layout.fillWidth: true
        implicitHeight: dropColumn.implicitHeight + Kirigami.Units.gridUnit * 2.4
        readonly property bool hot: drop.containsDrag
        scale: hot ? 1.01 : 1
        Behavior on scale {
            NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
        }

        Rectangle {
            anchors.fill: parent
            radius: Brand.radiusCard
            color: dropZone.hot ? Qt.alpha(page.hue[1], page.dark ? 0.16 : 0.08) : Brand.card(page.dark)
            Behavior on color {
                ColorAnimation { duration: Kirigami.Units.longDuration }
            }
        }
        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: dropZone.hot ? page.hue[1] : Brand.borderStrong(page.dark)
                strokeWidth: dropZone.hot ? 2 : 1.5
                strokeStyle: ShapePath.DashLine
                dashPattern: [5, 4]
                fillColor: "transparent"
                PathRectangle {
                    x: 1
                    y: 1
                    width: dropZone.width - 2
                    height: dropZone.height - 2
                    radius: Brand.radiusCard
                }
            }
        }

        ColumnLayout {
            id: dropColumn
            anchors.centerIn: parent
            width: parent.width - Kirigami.Units.gridUnit * 2
            spacing: Kirigami.Units.largeSpacing

            Rectangle {
                Layout.alignment: Qt.AlignHCenter
                implicitWidth: Math.round(Kirigami.Units.gridUnit * 2.8)
                implicitHeight: implicitWidth
                radius: Math.round(width * 0.3)
                gradient: Gradient {
                    GradientStop { position: 0; color: page.hue[0] }
                    GradientStop { position: 1; color: page.hue[1] }
                }
                Kirigami.Icon {
                    anchors.centerIn: parent
                    implicitWidth: Kirigami.Units.iconSizes.smallMedium
                    implicitHeight: Kirigami.Units.iconSizes.smallMedium
                    source: page.chosenUrl !== "" ? "document-open-symbolic" : "cloud-upload-symbolic"
                    color: Brand.onAccent
                    isMask: true
                }
                transform: Translate {
                    y: dropZone.hot ? -4 : 0
                    Behavior on y {
                        NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutBack }
                    }
                }
            }
            QQC2.Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: page.chosenUrl !== "" ? decodeURIComponent(page.chosenUrl.toString().split("/").pop())
                                            : KI18n.i18n("Drag a file here")
                color: Brand.text(page.dark)
                font.bold: true
                textFormat: Text.PlainText
            }
            HelpText {
                horizontalAlignment: Text.AlignHCenter
                text: KI18n.i18n("wav, mp3, m4a, ogg, opus, flac, mp4, mkv, webm, aac, wma or mov")
            }
            ActionButton {
                Layout.alignment: Qt.AlignHCenter
                text: KI18n.i18nc("@action:button", "Choose file…")
                icon.name: "document-open-symbolic"
                tone: "secondary"
                enabled: !fileJob.running
                onClicked: openDialog.open()
            }
        }
        DropArea {
            id: drop
            anchors.fill: parent
            enabled: !fileJob.running
            onDropped: function (ev) { if (ev.hasUrls) page.chosenUrl = ev.urls[0] }
        }
    }

    Card {
        Layout.topMargin: Kirigami.Units.largeSpacing
        SettingRow {
            title: KI18n.i18n("Service")
            description: provider.currentValue === "local" || (provider.currentValue === "" && backend.provider === "local")
                ? KI18n.i18n("The file goes whole to the model, without leaving the computer.")
                : KI18n.i18n("The file goes in ~30 s chunks, cut at the pauses; long silence is not sent.")
            below: Select {
                id: provider
                textRole: "label"
                valueRole: "id"
                // The local engine and the cloud providers already configured (0.8).
                model: [{ id: "", label: KI18n.i18n("The same as dictation") }].concat(stt.serviceOptions(stt.keysRevision))
                Component.onCompleted: currentIndex = 0
                Accessible.name: KI18n.i18n("Service")
            }
        }
        SettingRow {
            below: [
                ActionButton {
                    Layout.fillWidth: true
                    icon.name: fileJob.running ? "dialog-cancel-symbolic" : "media-playback-start-symbolic"
                    text: fileJob.running ? KI18n.i18nc("@action:button", "Cancel") : KI18n.i18nc("@action:button", "Transcribe")
                    tone: fileJob.running ? "secondary" : "primary"
                    enabled: fileJob.running || page.chosenUrl !== ""
                    onClicked: fileJob.running ? fileJob.cancel() : fileJob.start(page.chosenUrl, provider.currentValue, "")
                },
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: Kirigami.Units.smallSpacing
                    visible: fileJob.running || fileJob.stage !== ""
                    spacing: Kirigami.Units.smallSpacing
                    RowLayout {
                        Layout.fillWidth: true
                        Spinner {
                            visible: fileJob.running
                            running: visible
                            implicitWidth: Kirigami.Units.iconSizes.small
                        }
                        QQC2.Label {
                            Layout.fillWidth: true
                            text: fileJob.stage
                            color: Brand.text(page.dark)
                            wrapMode: Text.Wrap
                        }
                        QQC2.Label {
                            visible: fileJob.running
                            text: Math.round(fileJob.fraction * 100) + "%"
                            color: Brand.text2(page.dark)
                            font.bold: true
                            font.features: Brand.tabular
                        }
                    }
                    ProgressLine {
                        visible: fileJob.running
                        value: fileJob.fraction
                    }
                }
            ]
        }
    }

    Banner {
        Layout.topMargin: Kirigami.Units.largeSpacing
        visible: fileJob.error !== ""
        tone: "danger"
        text: fileJob.error
    }

    SectionTitle {
        title: KI18n.i18n("Result")
        visible: fileJob.resultText !== ""
    }
    Card {
        visible: fileJob.resultText !== ""
        SettingRow {
            below: [
                QQC2.TextArea {
                    Layout.fillWidth: true
                    readOnly: true
                    wrapMode: TextEdit.Wrap
                    textFormat: TextEdit.PlainText
                    text: fileJob.resultText
                    color: Brand.text(page.dark)
                    selectionColor: Brand.accentFill(page.dark)
                    selectedTextColor: Brand.onAccent
                    padding: Kirigami.Units.largeSpacing
                    background: Rectangle {
                        radius: Brand.radiusControl
                        color: Brand.inset(page.dark)
                        border.width: 1
                        border.color: Brand.border(page.dark)
                    }
                    Accessible.name: KI18n.i18n("Transcribed text")
                },
                Flow {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing
                    ActionButton {
                        icon.name: "edit-copy-symbolic"
                        text: KI18n.i18nc("@action:button", "Copy")
                        tone: "primary"
                        onClicked: { fileJob.copy(); backend.showStatus(KI18n.i18n("Copied to the clipboard.")) }
                    }
                    ActionButton {
                        icon.name: "document-save-as"
                        text: KI18n.i18nc("@action:button", "Save as… (txt, md, srt or vtt)")
                        onClicked: saveDialog.open()
                    }
                }
            ]
        }
    }
}
