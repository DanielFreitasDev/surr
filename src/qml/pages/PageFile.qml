import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Dialogs
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.formcard as FormCard

/*
 * Transcrever um arquivo de áudio ou vídeo. Roda neste processo, com motor
 * próprio: o ditado pelo atalho continua funcionando enquanto o arquivo
 * transcreve. O resultado vai para o histórico (sem cópia do áudio).
 */
SurrPage {
    id: page
    title: "Arquivo"
    subtitle: "Transcreva uma gravação, uma reunião ou um vídeo. Também pela linha de comando: surr --transcribe <arquivo>."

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

    FormCard.FormHeader { title: "Arquivo" }
    FormCard.FormCard {
        FormCard.AbstractFormDelegate {
            Layout.fillWidth: true
            background: null
            contentItem: Rectangle {
                implicitHeight: Kirigami.Units.gridUnit * 5
                radius: Kirigami.Units.cornerRadius
                color: drop.containsDrag ? Kirigami.Theme.highlightColor : "transparent"
                opacity: drop.containsDrag ? 0.4 : 1
                border.color: Kirigami.Theme.disabledTextColor
                border.width: 1
                ColumnLayout {
                    anchors.centerIn: parent
                    width: parent.width - Kirigami.Units.gridUnit * 2
                    QQC2.Label {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                        text: page.chosenUrl !== "" ? decodeURIComponent(page.chosenUrl.toString().split("/").pop())
                                                    : "Arraste um arquivo para cá"
                        font.bold: page.chosenUrl !== ""
                    }
                    QQC2.Button {
                        Layout.alignment: Qt.AlignHCenter
                        text: "Escolher arquivo…"
                        icon.name: "document-open"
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
        }
        FormCard.FormDelegateSeparator {}
        NoWheelComboBox {
            id: provider
            text: "Serviço"
            textRole: "label"
            valueRole: "id"
            model: [
                { id: "", label: "O mesmo do ditado" },
                { id: "local", label: "Local (modelo escolhido em Modelos locais)" },
                { id: "groq", label: "Groq" },
                { id: "cepify", label: "Servidor Whisper próprio" }
            ]
            Component.onCompleted: currentIndex = 0
            description: currentValue === "local" || (currentValue === "" && backend.provider === "local")
                ? "O arquivo vai inteiro ao modelo, sem sair do computador."
                : "O arquivo vai em pedaços de ~30 s, cortados nas pausas; o silêncio longo não é enviado."
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormButtonDelegate {
            icon.name: fileJob.running ? "dialog-cancel" : "media-playback-start"
            text: fileJob.running ? "Cancelar" : "Transcrever"
            enabled: fileJob.running || page.chosenUrl !== ""
            onClicked: fileJob.running ? fileJob.cancel() : fileJob.start(page.chosenUrl, provider.currentValue, "")
        }
        FormCard.AbstractFormDelegate {
            visible: fileJob.running || fileJob.stage !== ""
            Layout.fillWidth: true
            background: null
            contentItem: ColumnLayout {
                QQC2.Label { Layout.fillWidth: true; text: fileJob.stage; wrapMode: Text.Wrap }
                QQC2.ProgressBar {
                    Layout.fillWidth: true
                    visible: fileJob.running
                    value: fileJob.fraction
                }
            }
        }
    }

    Kirigami.InlineMessage {
        Layout.fillWidth: true
        Layout.maximumWidth: Kirigami.Units.gridUnit * 30
        Layout.alignment: Qt.AlignHCenter
        Layout.margins: Kirigami.Units.largeSpacing
        visible: fileJob.error !== ""
        type: Kirigami.MessageType.Error
        text: fileJob.error
    }

    FormCard.FormHeader { title: "Resultado"; visible: fileJob.resultText !== "" }
    FormCard.FormCard {
        visible: fileJob.resultText !== ""
        FormCard.AbstractFormDelegate {
            Layout.fillWidth: true
            background: null
            contentItem: QQC2.TextArea {
                readOnly: true
                wrapMode: TextEdit.Wrap
                textFormat: TextEdit.PlainText
                text: fileJob.resultText
                Accessible.name: "Texto transcrito"
            }
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormButtonDelegate {
            icon.name: "edit-copy"
            text: "Copiar"
            onClicked: { fileJob.copy(); backend.showStatus("Copiado para a área de transferência.") }
        }
        FormCard.FormButtonDelegate {
            icon.name: "document-save-as"
            text: "Salvar como… (txt, md, srt ou vtt)"
            onClicked: saveDialog.open()
        }
    }

    Item { implicitHeight: Kirigami.Units.gridUnit }
}
