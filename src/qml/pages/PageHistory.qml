import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Dialogs
import QtQuick.Layouts
import QtMultimedia
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.formcard as FormCard

/*
 * Histórico: cada ditado com o texto final, o bruto e a gravação. As ações
 * daqui agem na hora (como apagar um arquivo); as opções de guarda e
 * retenção, no fim da página, seguem o rascunho (Aplicar/OK).
 *
 * O áudio toca pelo QtMultimedia, um registro por vez.
 */
SurrPage {
    id: page
    title: "Histórico"
    subtitle: "Tudo o que você ditou, com a gravação, guardado só neste computador."

    Component.onCompleted: history.reload()

    MediaPlayer {
        id: player
        audioOutput: AudioOutput {}
        property var playingId: -1
        onPlaybackStateChanged: if (playbackState === MediaPlayer.StoppedState) playingId = -1
    }

    FileDialog {
        id: exportDialog
        property var entryId: -1
        fileMode: FileDialog.SaveFile
        nameFilters: ["Texto (*.txt)", "Markdown (*.md)"]
        defaultSuffix: "txt"
        onAccepted: history.exportEntry(entryId, selectedFile)
    }

    Kirigami.PromptDialog {
        id: confirmDelete
        property var entryId: -1
        title: "Apagar este registro?"
        subtitle: "O texto e a gravação saem do disco. Não dá para desfazer."
        standardButtons: Kirigami.Dialog.Yes | Kirigami.Dialog.Cancel
        onAccepted: history.remove(entryId)
    }

    Kirigami.PromptDialog {
        id: confirmDeleteAll
        title: "Apagar todo o histórico?"
        subtitle: "Todos os registros e todas as gravações saem do disco, inclusive os favoritos. Não dá para desfazer."
        standardButtons: Kirigami.Dialog.Yes | Kirigami.Dialog.Cancel
        onAccepted: history.removeAll()
    }

    Kirigami.Dialog {
        id: retranscribeDialog
        property var entryId: -1
        title: "Retranscrever com…"
        standardButtons: Kirigami.Dialog.Ok | Kirigami.Dialog.Cancel
        padding: Kirigami.Units.largeSpacing
        ColumnLayout {
            QQC2.ComboBox {
                id: retranscribeProvider
                Layout.fillWidth: true
                textRole: "label"
                valueRole: "id"
                model: [
                    { id: "local", label: "Local (modelo escolhido em Modelos locais)" },
                    { id: "groq", label: "Groq" },
                    { id: "cepify", label: "Servidor Whisper próprio" }
                ]
            }
            QQC2.Label {
                Layout.fillWidth: true
                Layout.maximumWidth: Kirigami.Units.gridUnit * 22
                wrapMode: Text.Wrap
                opacity: 0.75
                text: "O texto novo substitui o do registro; a gravação fica como está."
            }
        }
        onAccepted: history.retranscribe(entryId, retranscribeProvider.currentValue, "")
    }

    // ---- Busca e filtros ----------------------------------------------------
    ColumnLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: Kirigami.Units.gridUnit * 30
        Layout.alignment: Qt.AlignHCenter
        Layout.margins: Kirigami.Units.largeSpacing
        spacing: Kirigami.Units.smallSpacing

        Kirigami.SearchField {
            Layout.fillWidth: true
            placeholderText: "Buscar no que foi ditado (sem ligar para acentos)"
            onTextChanged: searchDelay.restart()
            Timer {
                id: searchDelay
                interval: 250
                onTriggered: history.query = parent.text
            }
        }
        RowLayout {
            Layout.fillWidth: true
            QQC2.ComboBox {
                textRole: "label"
                valueRole: "id"
                model: [
                    { id: "", label: "Todos" },
                    { id: "ok", label: "Deram certo" },
                    { id: "failed", label: "Falharam" },
                    { id: "no_speech", label: "Sem fala" }
                ]
                onActivated: history.statusFilter = currentValue
                Accessible.name: "Filtrar por situação"
            }
            QQC2.CheckBox {
                text: "Só favoritos"
                checked: history.favoritesOnly
                onToggled: history.favoritesOnly = checked
            }
            Item { Layout.fillWidth: true }
            QQC2.Label {
                text: history.total === 1 ? "1 registro" : history.total + " registros"
                opacity: 0.7
            }
        }
        Kirigami.InlineMessage {
            Layout.fillWidth: true
            visible: history.busyText !== ""
            text: history.busyText
        }
    }

    // ---- Carregando, vazio e erro ------------------------------------------
    QQC2.BusyIndicator {
        Layout.alignment: Qt.AlignHCenter
        Layout.margins: Kirigami.Units.gridUnit
        visible: history.state === "loading"
        running: visible
        Accessible.name: "Carregando o histórico"
    }
    Kirigami.PlaceholderMessage {
        Layout.fillWidth: true
        Layout.margins: Kirigami.Units.gridUnit
        visible: history.state === "empty" || history.state === "error"
        icon.name: history.state === "error" ? "dialog-error" : "view-history"
        text: history.state === "error" ? history.errorText
            : (history.query !== "" || history.statusFilter !== "" || history.favoritesOnly) ? "Nada encontrado"
            : "Nenhum ditado ainda"
        explanation: history.state === "empty" && history.query === "" && history.statusFilter === "" && !history.favoritesOnly
            ? "Segure o atalho e fale: cada ditado aparece aqui." : ""
    }

    // ---- Registros ----------------------------------------------------------
    Repeater {
        model: history
        delegate: FormCard.FormCard {
            id: card
            // Um a um: um papel chamado "model" colidia com o `model` do delegate
            // e todos os papéis chegavam indefinidos (medido no instantâneo).
            required property var entryId
            required property var when
            required property var source
            required property var sourceName
            required property var rawText
            required property var finalText
            required property var postProcessed
            required property var provider
            required property var modelName
            required property var duration
            required property var latency
            required property var audioUrl
            required property var favorite
            required property var status
            required property var failure
            required property var llm
            required property int index
            Layout.topMargin: index === 0 ? 0 : Kirigami.Units.smallSpacing
            property bool showRaw: false

            FormCard.AbstractFormDelegate {
                Layout.fillWidth: true
                background: null
                contentItem: ColumnLayout {
                    spacing: Kirigami.Units.smallSpacing
                    RowLayout {
                        Layout.fillWidth: true
                        QQC2.Label {
                            Layout.fillWidth: true
                            text: card.when
                                  + (card.source === "file" ? " · arquivo " + card.sourceName : "")
                                  + " · " + card.duration
                                  + " · " + card.provider + (card.modelName ? "/" + card.modelName : "")
                                  + (card.llm ? " · refinado por " + card.llm : "")
                            font: Kirigami.Theme.smallFont
                            opacity: 0.7
                            elide: Text.ElideRight
                        }
                        QQC2.Label {
                            visible: card.status !== "ok"
                            text: card.status === "no_speech" ? "sem fala" : "falhou"
                            color: card.status === "failed" ? Kirigami.Theme.negativeTextColor : Kirigami.Theme.neutralTextColor
                            font: Kirigami.Theme.smallFont
                        }
                        QQC2.ToolButton {
                            icon.name: card.favorite ? "starred-symbolic" : "non-starred-symbolic"
                            onClicked: history.toggleFavorite(card.entryId)
                            QQC2.ToolTip.text: card.favorite ? "Tirar dos favoritos" : "Favoritar (não sai na limpeza automática)"
                            QQC2.ToolTip.visible: hovered
                            Accessible.name: QQC2.ToolTip.text
                        }
                    }
                    QQC2.Label {
                        Layout.fillWidth: true
                        text: card.showRaw ? card.rawText : (card.finalText !== "" ? card.finalText : (card.failure || (card.status === "no_speech" ? "Nenhuma fala detectada." : "")))
                        wrapMode: Text.Wrap
                        textFormat: Text.PlainText
                        opacity: card.finalText !== "" || card.showRaw ? 1 : 0.7
                    }
                    QQC2.Label {
                        Layout.fillWidth: true
                        visible: card.showRaw
                        text: "Mostrando o texto como o serviço devolveu, antes das correções."
                        font: Kirigami.Theme.smallFont
                        opacity: 0.7
                        wrapMode: Text.Wrap
                    }
                    Flow {
                        Layout.fillWidth: true
                        spacing: Kirigami.Units.smallSpacing
                        QQC2.Button {
                            visible: card.audioUrl !== ""
                            icon.name: player.playingId === card.entryId ? "media-playback-stop" : "media-playback-start"
                            text: player.playingId === card.entryId ? "Parar" : "Ouvir"
                            onClicked: {
                                if (player.playingId === card.entryId) { player.stop(); return }
                                player.stop()
                                player.source = card.audioUrl
                                player.playingId = card.entryId
                                player.play()
                            }
                        }
                        QQC2.Button {
                            visible: card.finalText !== ""
                            icon.name: "edit-copy"
                            text: "Copiar"
                            onClicked: history.copy(card.entryId, card.showRaw)
                        }
                        QQC2.Button {
                            visible: card.rawText !== "" && card.rawText !== card.finalText
                            icon.name: "document-compare"
                            text: card.showRaw ? "Ver o final" : "Ver o bruto"
                            onClicked: card.showRaw = !card.showRaw
                        }
                        QQC2.Button {
                            visible: card.audioUrl !== ""
                            icon.name: "view-refresh"
                            text: "Retranscrever"
                            enabled: history.busyText === ""
                            onClicked: { retranscribeDialog.entryId = card.entryId; retranscribeDialog.open() }
                        }
                        QQC2.Button {
                            visible: card.finalText !== "" || card.rawText !== ""
                            icon.name: "tools-wizard"
                            text: "Refinar"
                            enabled: history.busyText === ""
                            onClicked: history.reprocess(card.entryId)
                        }
                        QQC2.Button {
                            visible: card.finalText !== ""
                            icon.name: "document-export"
                            text: "Exportar"
                            onClicked: { exportDialog.entryId = card.entryId; exportDialog.open() }
                        }
                        QQC2.Button {
                            icon.name: "edit-delete"
                            text: "Apagar"
                            onClicked: { confirmDelete.entryId = card.entryId; confirmDelete.open() }
                        }
                    }
                }
            }
        }
    }

    QQC2.Button {
        Layout.alignment: Qt.AlignHCenter
        Layout.topMargin: Kirigami.Units.largeSpacing
        visible: history.canLoadMore
        text: "Mostrar mais"
        onClicked: history.loadMore()
    }

    // ---- Opções -------------------------------------------------------------
    FormCard.FormHeader { title: "Guarda" }
    FormCard.FormCard {
        FormCard.FormSwitchDelegate {
            text: "Guardar o histórico"
            checked: backend.v("History/enabled", backend.revision)
            onToggled: backend.setV("History/enabled", checked)
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormSwitchDelegate {
            text: "Guardar a gravação de cada ditado"
            description: "Para ouvir e retranscrever depois. Fica em ~/.local/share/surr/recordings, só para você."
            enabled: backend.v("History/enabled", backend.revision)
            checked: backend.v("History/keepAudio", backend.revision)
            onToggled: backend.setV("History/keepAudio", checked)
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormSwitchDelegate {
            text: "Pausar o histórico"
            description: "Enquanto pausado, nada é guardado (para um ditado sensível). Também pelo menu da bandeja."
            enabled: backend.v("History/enabled", backend.revision)
            checked: backend.v("History/paused", backend.revision)
            onToggled: backend.setV("History/paused", checked)
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormSpinBoxDelegate {
            label: "Apagar textos com mais de (dias; 0 = nunca)"
            from: 0; to: 3650
            value: backend.v("History/textRetentionDays", backend.revision)
            onValueChanged: backend.setV("History/textRetentionDays", value)
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormSpinBoxDelegate {
            label: "Apagar gravações com mais de (dias; 0 = nunca)"
            from: 0; to: 3650
            value: backend.v("History/audioRetentionDays", backend.revision)
            onValueChanged: backend.setV("History/audioRetentionDays", value)
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormSpinBoxDelegate {
            label: "Espaço máximo das gravações (MB)"
            from: 50; to: 100000; stepSize: 50
            value: backend.v("History/audioMaxMb", backend.revision)
            onValueChanged: backend.setV("History/audioMaxMb", value)
        }
        FormCard.FormTextDelegate {
            text: ""
            description: "Favoritos nunca saem na limpeza automática."
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormButtonDelegate {
            icon.name: "edit-delete"
            text: "Apagar todo o histórico…"
            enabled: history.total > 0 || history.state === "ready"
            onClicked: confirmDeleteAll.open()
        }
    }

    Item { implicitHeight: Kirigami.Units.gridUnit }
}
