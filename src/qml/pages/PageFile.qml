import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Dialogs
import QtQuick.Layouts
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import "../components"
import "../components/Brand.js" as Brand

/*
 * Transcrever um arquivo de áudio ou vídeo. Roda neste processo, com motor
 * próprio: o ditado pelo atalho continua funcionando enquanto o arquivo
 * transcreve. O resultado vai para o histórico (sem cópia do áudio).
 */
SurrPage {
    id: page
    title: "Arquivo"
    // Hífens inquebráveis (U+2011): a linha não quebra no meio do comando.
    subtitle: "Transcreva uma gravação, uma reunião ou um vídeo. Também pela linha de comando: surr \u2011\u2011transcribe <arquivo>."

    property string chosenUrl: ""

    FileDialog {
        id: openDialog
        nameFilters: ["Áudio e vídeo (*.wav *.mp3 *.m4a *.ogg *.opus *.flac *.mp4 *.mkv *.webm *.aac *.wma *.mov)", "Todos os arquivos (*)"]
        onAccepted: page.chosenUrl = selectedFile
    }
    FileDialog {
        id: saveDialog
        fileMode: FileDialog.SaveFile
        nameFilters: ["Texto (*.txt)", "Markdown (*.md)", "Legenda SubRip (*.srt)", "Legenda WebVTT (*.vtt)"]
        defaultSuffix: "txt"
        onAccepted: if (fileJob.save(selectedFile)) backend.showStatus("Transcrição salva.")
    }

    SectionTitle { title: "Arquivo" }

    // A área de soltar: borda tracejada que acende no gradiente da página
    // quando um arquivo passa por cima.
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
                                            : "Arraste um arquivo para cá"
                color: Brand.text(page.dark)
                font.bold: true
                textFormat: Text.PlainText
            }
            HelpText {
                horizontalAlignment: Text.AlignHCenter
                text: "wav, mp3, m4a, ogg, opus, flac, mp4, mkv, webm, aac, wma ou mov"
            }
            ActionButton {
                Layout.alignment: Qt.AlignHCenter
                text: "Escolher arquivo…"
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
            title: "Serviço"
            description: provider.currentValue === "local" || (provider.currentValue === "" && backend.provider === "local")
                ? "O arquivo vai inteiro ao modelo, sem sair do computador."
                : "O arquivo vai em pedaços de ~30 s, cortados nas pausas; o silêncio longo não é enviado."
            below: Select {
                id: provider
                textRole: "label"
                valueRole: "id"
                model: [
                    { id: "", label: "O mesmo do ditado" },
                    { id: "local", label: "Local (modelo escolhido em Modelos locais)" },
                    { id: "groq", label: "Groq" },
                    { id: "cepify", label: "Servidor Whisper próprio" }
                ]
                Component.onCompleted: currentIndex = 0
                Accessible.name: "Serviço"
            }
        }
        SettingRow {
            below: [
                ActionButton {
                    Layout.fillWidth: true
                    icon.name: fileJob.running ? "dialog-cancel-symbolic" : "media-playback-start-symbolic"
                    text: fileJob.running ? "Cancelar" : "Transcrever"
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
        title: "Resultado"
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
                    Accessible.name: "Texto transcrito"
                },
                Flow {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing
                    ActionButton {
                        icon.name: "edit-copy-symbolic"
                        text: "Copiar"
                        tone: "primary"
                        onClicked: { fileJob.copy(); backend.showStatus("Copiado para a área de transferência.") }
                    }
                    ActionButton {
                        icon.name: "document-save-as"
                        text: "Salvar como… (txt, md, srt ou vtt)"
                        onClicked: saveDialog.open()
                    }
                }
            ]
        }
    }
}
