import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Dialogs
import QtQuick.Layouts
import QtQuick.Templates as T
import QtMultimedia
import org.kde.kirigami as Kirigami
import "../components"
import "../components/Brand.js" as Brand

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

    ConfirmDialog {
        id: confirmDelete
        property var entryId: -1
        title: "Apagar este registro?"
        message: "O texto e a gravação saem do disco. Não dá para desfazer."
        onAccepted: history.remove(entryId)
    }

    ConfirmDialog {
        id: confirmDeleteAll
        title: "Apagar todo o histórico?"
        message: "Todos os registros e todas as gravações saem do disco, inclusive os favoritos. Não dá para desfazer."
        confirmText: "Apagar tudo"
        onAccepted: history.removeAll()
    }

    ConfirmDialog {
        id: retranscribeDialog
        property var entryId: -1
        title: "Retranscrever com…"
        message: "O texto novo substitui o do registro; a gravação fica como está."
        iconName: "view-refresh-symbolic"
        confirmText: "Retranscrever"
        confirmTone: "primary"
        Select {
            id: retranscribeProvider
            textRole: "label"
            valueRole: "id"
            model: [
                { id: "local", label: "Local (modelo escolhido em Modelos locais)" },
                { id: "groq", label: "Groq" },
                { id: "cepify", label: "Servidor Whisper próprio" }
            ]
            Accessible.name: "Serviço para retranscrever"
        }
        onAccepted: history.retranscribe(entryId, retranscribeProvider.currentValue, "")
    }

    // ---- Busca e filtros ----------------------------------------------------
    ColumnLayout {
        Layout.fillWidth: true
        Layout.topMargin: Kirigami.Units.largeSpacing
        Layout.bottomMargin: Kirigami.Units.largeSpacing
        spacing: Kirigami.Units.largeSpacing

        SearchBox {
            id: search
            placeholderText: "Buscar no que foi ditado (sem ligar para acentos)"
            onTextChanged: searchDelay.restart()
            Accessible.name: "Buscar no histórico"
            Timer {
                id: searchDelay
                interval: 250
                onTriggered: history.query = search.text
            }
        }
        Segmented {
            options: [
                { value: "", label: "Todos" },
                { value: "ok", label: "Deram certo" },
                { value: "failed", label: "Falharam" },
                { value: "no_speech", label: "Sem fala" }
            ]
            value: history.statusFilter
            onActivated: (value) => history.statusFilter = value
            Accessible.name: "Filtrar por situação"
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.largeSpacing

            // "Só favoritos" como pílula que liga e desliga.
            T.Button {
                id: favoritesToggle
                checkable: true
                checked: history.favoritesOnly
                onToggled: history.favoritesOnly = checked
                hoverEnabled: true
                text: "Só favoritos"
                padding: Kirigami.Units.smallSpacing
                leftPadding: Kirigami.Units.largeSpacing
                rightPadding: Kirigami.Units.largeSpacing
                implicitWidth: implicitContentWidth + leftPadding + rightPadding
                implicitHeight: Math.round(Kirigami.Units.gridUnit * 1.7)
                contentItem: RowLayout {
                    spacing: Kirigami.Units.smallSpacing
                    Kirigami.Icon {
                        implicitWidth: Kirigami.Units.iconSizes.small
                        implicitHeight: Kirigami.Units.iconSizes.small
                        source: favoritesToggle.checked ? "starred-symbolic" : "non-starred-symbolic"
                        color: favoritesToggle.checked ? Brand.warning(page.dark) : Brand.text2(page.dark)
                        isMask: true
                    }
                    ToggleLabel {
                        text: favoritesToggle.text
                        color: favoritesToggle.checked ? Brand.text(page.dark) : Brand.text2(page.dark)
                        strong: favoritesToggle.checked
                    }
                }
                background: Rectangle {
                    radius: height / 2
                    color: favoritesToggle.checked ? Brand.warningSoft(page.dark)
                         : favoritesToggle.hovered ? Brand.hover(page.dark) : "transparent"
                    border.width: 1
                    border.color: favoritesToggle.checked ? Qt.alpha(Brand.warning(page.dark), 0.4) : Brand.borderStrong(page.dark)
                    FocusRing {
                        visible: favoritesToggle.visualFocus
                        baseRadius: parent.radius
                        dark: page.dark
                    }
                }
                Accessible.role: Accessible.CheckBox
                Accessible.name: text
            }
            Item { Layout.fillWidth: true }
            QQC2.Label {
                text: history.total === 1 ? "1 registro" : history.total + " registros"
                color: Brand.text2(page.dark)
            }
        }
        Banner {
            visible: history.busyText !== ""
            text: history.busyText
        }
    }

    // ---- Carregando, vazio e erro ------------------------------------------
    Spinner {
        Layout.alignment: Qt.AlignHCenter
        Layout.margins: Kirigami.Units.gridUnit
        implicitWidth: Kirigami.Units.iconSizes.medium
        visible: history.state === "loading"
        running: visible
        Accessible.name: "Carregando o histórico"
    }
    EmptyState {
        visible: history.state === "empty" || history.state === "error"
        iconName: history.state === "error" ? "data-error" : "view-history-symbolic"
        hue: history.state === "error" ? Brand.hue(2) : page.hue
        title: history.state === "error" ? history.errorText
             : (history.query !== "" || history.statusFilter !== "" || history.favoritesOnly) ? "Nada encontrado"
             : "Nenhum ditado ainda"
        explanation: history.state === "empty" && history.query === "" && history.statusFilter === "" && !history.favoritesOnly
            ? "Segure o atalho e fale: cada ditado aparece aqui." : ""
    }

    // ---- Registros ----------------------------------------------------------
    Repeater {
        model: history
        delegate: Card {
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
            property bool showRaw: false

            Layout.bottomMargin: Kirigami.Units.largeSpacing
            padding: Math.round(Kirigami.Units.gridUnit * 0.9)

            ColumnLayout {
                Layout.fillWidth: true
                spacing: Kirigami.Units.smallSpacing

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing

                    Rectangle {
                        implicitWidth: Math.round(Kirigami.Units.gridUnit * 1.5)
                        implicitHeight: implicitWidth
                        radius: width / 2
                        color: card.status === "failed" ? Brand.dangerSoft(page.dark)
                             : card.status === "no_speech" ? Brand.warningSoft(page.dark)
                             : Qt.alpha(page.hue[1], page.dark ? 0.22 : 0.12)
                        Kirigami.Icon {
                            anchors.centerIn: parent
                            implicitWidth: Math.round(Kirigami.Units.iconSizes.small * 0.85)
                            implicitHeight: implicitWidth
                            source: card.source === "file" ? "document-open-symbolic" : "audio-input-microphone-symbolic"
                            color: card.status === "failed" ? Brand.danger(page.dark)
                                 : card.status === "no_speech" ? Brand.warning(page.dark)
                                 : (page.dark ? page.hue[0] : page.hue[1])
                            isMask: true
                        }
                    }
                    QQC2.Label {
                        Layout.fillWidth: true
                        text: card.when
                              + (card.source === "file" ? " · arquivo " + card.sourceName : "")
                              + " · " + card.duration
                              + " · " + card.provider + (card.modelName ? "/" + card.modelName : "")
                              + (card.llm ? " · refinado por " + card.llm : "")
                        color: Brand.text2(page.dark)
                        font.pointSize: Kirigami.Theme.smallFont.pointSize
                        elide: Text.ElideRight
                    }
                    Chip {
                        visible: card.status !== "ok"
                        text: card.status === "no_speech" ? "sem fala" : "falhou"
                        tone: card.status === "failed" ? "danger" : "warning"
                    }
                    IconButton {
                        icon.name: card.favorite ? "starred-symbolic" : "non-starred-symbolic"
                        active: card.favorite
                        activeTint: Brand.warning(page.dark)
                        tip: card.favorite ? "Tirar dos favoritos" : "Favoritar (não sai na limpeza automática)"
                        onClicked: history.toggleFavorite(card.entryId)
                    }
                }
                QQC2.Label {
                    Layout.fillWidth: true
                    Layout.topMargin: Kirigami.Units.smallSpacing
                    text: card.showRaw ? card.rawText : (card.finalText !== "" ? card.finalText : (card.failure || (card.status === "no_speech" ? "Nenhuma fala detectada." : "")))
                    color: card.finalText !== "" || card.showRaw ? Brand.text(page.dark) : Brand.text2(page.dark)
                    wrapMode: Text.Wrap
                    textFormat: Text.PlainText
                    lineHeight: 1.2
                }
                HelpText {
                    visible: card.showRaw
                    text: "Mostrando o texto como o serviço devolveu, antes das correções."
                }
                Flow {
                    Layout.fillWidth: true
                    Layout.topMargin: Kirigami.Units.smallSpacing
                    spacing: Kirigami.Units.smallSpacing
                    ActionButton {
                        visible: card.audioUrl !== ""
                        icon.name: player.playingId === card.entryId ? "media-playback-stop-symbolic" : "media-playback-start-symbolic"
                        text: player.playingId === card.entryId ? "Parar" : "Ouvir"
                        tone: player.playingId === card.entryId ? "primary" : "secondary"
                        onClicked: {
                            if (player.playingId === card.entryId) { player.stop(); return }
                            player.stop()
                            player.source = card.audioUrl
                            player.playingId = card.entryId
                            player.play()
                        }
                    }
                    ActionButton {
                        visible: card.finalText !== ""
                        icon.name: "edit-copy-symbolic"
                        text: "Copiar"
                        onClicked: history.copy(card.entryId, card.showRaw)
                    }
                    ActionButton {
                        visible: card.rawText !== "" && card.rawText !== card.finalText
                        icon.name: "edit-select-text-symbolic"
                        text: card.showRaw ? "Ver o final" : "Ver o bruto"
                        tone: "ghost"
                        onClicked: card.showRaw = !card.showRaw
                    }
                    ActionButton {
                        visible: card.audioUrl !== ""
                        icon.name: "view-refresh-symbolic"
                        text: "Retranscrever"
                        tone: "ghost"
                        enabled: history.busyText === ""
                        onClicked: { retranscribeDialog.entryId = card.entryId; retranscribeDialog.open() }
                    }
                    ActionButton {
                        visible: card.finalText !== "" || card.rawText !== ""
                        icon.name: "tools-wizard-symbolic"
                        text: "Refinar"
                        tone: "ghost"
                        enabled: history.busyText === ""
                        onClicked: history.reprocess(card.entryId)
                    }
                    ActionButton {
                        visible: card.finalText !== ""
                        icon.name: "document-export-symbolic"
                        text: "Exportar"
                        tone: "ghost"
                        onClicked: { exportDialog.entryId = card.entryId; exportDialog.open() }
                    }
                    ActionButton {
                        icon.name: "edit-delete-symbolic"
                        text: "Apagar"
                        tone: "dangerQuiet"
                        onClicked: { confirmDelete.entryId = card.entryId; confirmDelete.open() }
                    }
                }
            }
        }
    }

    ActionButton {
        Layout.alignment: Qt.AlignHCenter
        Layout.topMargin: Kirigami.Units.smallSpacing
        visible: history.canLoadMore
        text: "Mostrar mais"
        icon.name: "go-down-symbolic"
        onClicked: history.loadMore()
    }

    // ---- Opções -------------------------------------------------------------
    SectionTitle { title: "Guarda" }
    Card {
        SwitchRow {
            text: "Guardar o histórico"
            checked: backend.v("History/enabled", backend.revision)
            onToggled: backend.setV("History/enabled", checked)
        }
        SwitchRow {
            text: "Guardar a gravação de cada ditado"
            description: "Para ouvir e retranscrever depois. Fica em ~/.local/share/surr/recordings, só para você."
            enabled: backend.v("History/enabled", backend.revision)
            checked: backend.v("History/keepAudio", backend.revision)
            onToggled: backend.setV("History/keepAudio", checked)
        }
        SwitchRow {
            text: "Pausar o histórico"
            description: "Enquanto pausado, nada é guardado (para um ditado sensível). Também pelo menu da bandeja."
            enabled: backend.v("History/enabled", backend.revision)
            checked: backend.v("History/paused", backend.revision)
            onToggled: backend.setV("History/paused", checked)
        }
        SettingRow {
            title: "Apagar textos com mais de"
            description: "0 = nunca."
            Stepper {
                from: 0
                to: 3650
                value: backend.v("History/textRetentionDays", backend.revision)
                unit: "dias"
                accessibleName: "Apagar textos com mais de (dias; 0 = nunca)"
                onValueModified: backend.setV("History/textRetentionDays", value)
            }
        }
        SettingRow {
            title: "Apagar gravações com mais de"
            description: "0 = nunca."
            Stepper {
                from: 0
                to: 3650
                value: backend.v("History/audioRetentionDays", backend.revision)
                unit: "dias"
                accessibleName: "Apagar gravações com mais de (dias; 0 = nunca)"
                onValueModified: backend.setV("History/audioRetentionDays", value)
            }
        }
        SettingRow {
            title: "Espaço máximo das gravações"
            Stepper {
                from: 50
                to: 100000
                stepSize: 50
                value: backend.v("History/audioMaxMb", backend.revision)
                unit: "MB"
                accessibleName: "Espaço máximo das gravações (MB)"
                onValueModified: backend.setV("History/audioMaxMb", value)
            }
        }
        SettingRow {
            iconName: "starred-symbolic"
            tint: Brand.warning(page.dark)
            description: "Favoritos nunca saem na limpeza automática."
        }
        ActionRow {
            iconName: "edit-delete-symbolic"
            tint: Brand.danger(page.dark)
            text: "Apagar todo o histórico…"
            enabled: history.total > 0 || history.state === "ready"
            onClicked: confirmDeleteAll.open()
        }
    }
}
