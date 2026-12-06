import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Dialogs
import QtQuick.Layouts
import QtQuick.Templates as T
import QtMultimedia
import org.kde.kirigami as Kirigami
import org.kde.ki18n
import "../components"
import "../components/Brand.js" as Brand

/*
 * History: each dictation with the final text, the raw text and the
 * recording. The actions here take effect right away (like deleting a file);
 * the keeping and retention options, at the end of the page, follow the draft
 * (Apply/OK).
 *
 * The audio plays through QtMultimedia, one entry at a time.
 */
SurrPage {
    id: page
    title: KI18n.i18n("History")
    subtitle: KI18n.i18n("Everything you dictated, with the recording, kept only on this computer.")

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
        nameFilters: [KI18n.i18nc("@item:inlistbox file filter", "Text (*.txt)"), "Markdown (*.md)"]
        defaultSuffix: "txt"
        onAccepted: history.exportEntry(entryId, selectedFile)
    }

    ConfirmDialog {
        id: confirmDelete
        property var entryId: -1
        title: KI18n.i18n("Delete this entry?")
        message: KI18n.i18n("The text and the recording are removed from the disk. This cannot be undone.")
        onAccepted: history.remove(entryId)
    }

    ConfirmDialog {
        id: confirmDeleteAll
        title: KI18n.i18n("Delete the entire history?")
        message: KI18n.i18n("All entries and all recordings are removed from the disk, favorites included. This cannot be undone.")
        confirmText: KI18n.i18n("Delete everything")
        onAccepted: history.removeAll()
    }

    ConfirmDialog {
        id: retranscribeDialog
        property var entryId: -1
        title: KI18n.i18n("Retranscribe with…")
        message: KI18n.i18n("The new text replaces the entry's; the recording stays as it is.")
        iconName: "view-refresh-symbolic"
        confirmText: KI18n.i18n("Retranscribe")
        confirmTone: "primary"
        Select {
            id: retranscribeProvider
            textRole: "label"
            valueRole: "id"
            // Local and the cloud providers already configured (0.8).
            model: stt.serviceOptions(stt.keysRevision)
            Accessible.name: KI18n.i18n("Service to retranscribe with")
        }
        onAccepted: history.retranscribe(entryId, retranscribeProvider.currentValue, "")
    }

    // ---- Search and filters -------------------------------------------------
    ColumnLayout {
        Layout.fillWidth: true
        Layout.topMargin: Kirigami.Units.largeSpacing
        Layout.bottomMargin: Kirigami.Units.largeSpacing
        spacing: Kirigami.Units.largeSpacing

        SearchBox {
            id: search
            placeholderText: KI18n.i18n("Search what was dictated (accents ignored)")
            onTextChanged: searchDelay.restart()
            Accessible.name: KI18n.i18n("Search the history")
            Timer {
                id: searchDelay
                interval: 250
                onTriggered: history.query = search.text
            }
        }
        Segmented {
            options: [
                { value: "", label: KI18n.i18nc("@option history filter", "All") },
                { value: "ok", label: KI18n.i18nc("@option history filter", "Succeeded") },
                { value: "failed", label: KI18n.i18nc("@option history filter", "Failed") },
                { value: "no_speech", label: KI18n.i18nc("@option history filter", "No speech") }
            ]
            value: history.statusFilter
            onActivated: (value) => history.statusFilter = value
            Accessible.name: KI18n.i18n("Filter by status")
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.largeSpacing

            // "Favorites only" as a pill that toggles on and off.
            T.Button {
                id: favoritesToggle
                checkable: true
                checked: history.favoritesOnly
                onToggled: history.favoritesOnly = checked
                hoverEnabled: true
                text: KI18n.i18n("Favorites only")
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
                text: KI18n.i18np("%1 entry", "%1 entries", history.total)
                color: Brand.text2(page.dark)
            }
        }
        Banner {
            visible: history.busyText !== ""
            text: history.busyText
        }
    }

    // ---- Loading, empty and error ------------------------------------------
    Spinner {
        Layout.alignment: Qt.AlignHCenter
        Layout.margins: Kirigami.Units.gridUnit
        implicitWidth: Kirigami.Units.iconSizes.medium
        visible: history.state === "loading"
        running: visible
        Accessible.name: KI18n.i18n("Loading the history")
    }
    EmptyState {
        visible: history.state === "empty" || history.state === "error"
        iconName: history.state === "error" ? "data-error" : "view-history-symbolic"
        hue: history.state === "error" ? Brand.hue(2) : page.hue
        title: history.state === "error" ? history.errorText
             : (history.query !== "" || history.statusFilter !== "" || history.favoritesOnly) ? KI18n.i18n("Nothing found")
             : KI18n.i18n("No dictations yet")
        explanation: history.state === "empty" && history.query === "" && history.statusFilter === "" && !history.favoritesOnly
            ? KI18n.i18n("Hold the shortcut and speak: each dictation shows up here.") : ""
    }

    // ---- Entries ------------------------------------------------------------
    Repeater {
        model: history
        delegate: Card {
            id: card
            // One by one: a role named "model" collided with the delegate's
            // `model` and every role arrived undefined (measured in the
            // snapshot).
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
                        text: {
                            const parts = [card.when]
                            if (card.source === "file") {
                                parts.push(KI18n.i18n("file %1", card.sourceName))
                            }
                            parts.push(card.duration)
                            parts.push(card.provider + (card.modelName ? "/" + card.modelName : ""))
                            if (card.llm) {
                                parts.push(KI18n.i18n("refined by %1", card.llm))
                            }
                            return parts.join(" · ")
                        }
                        color: Brand.text2(page.dark)
                        font.pointSize: Kirigami.Theme.smallFont.pointSize
                        elide: Text.ElideRight
                    }
                    Chip {
                        visible: card.status !== "ok"
                        text: card.status === "no_speech" ? KI18n.i18nc("@label status chip", "no speech") : KI18n.i18nc("@label status chip", "failed")
                        tone: card.status === "failed" ? "danger" : "warning"
                    }
                    IconButton {
                        icon.name: card.favorite ? "starred-symbolic" : "non-starred-symbolic"
                        active: card.favorite
                        activeTint: Brand.warning(page.dark)
                        tip: card.favorite ? KI18n.i18nc("@info:tooltip", "Remove from favorites") : KI18n.i18nc("@info:tooltip", "Add to favorites (survives the automatic cleanup)")
                        onClicked: history.toggleFavorite(card.entryId)
                    }
                }
                QQC2.Label {
                    Layout.fillWidth: true
                    Layout.topMargin: Kirigami.Units.smallSpacing
                    text: card.showRaw ? card.rawText : (card.finalText !== "" ? card.finalText : (card.failure || (card.status === "no_speech" ? KI18n.i18n("No speech detected.") : "")))
                    color: card.finalText !== "" || card.showRaw ? Brand.text(page.dark) : Brand.text2(page.dark)
                    wrapMode: Text.Wrap
                    textFormat: Text.PlainText
                    lineHeight: 1.2
                }
                HelpText {
                    visible: card.showRaw
                    text: KI18n.i18n("Showing the text as the service returned it, before the corrections.")
                }
                Flow {
                    Layout.fillWidth: true
                    Layout.topMargin: Kirigami.Units.smallSpacing
                    spacing: Kirigami.Units.smallSpacing
                    ActionButton {
                        visible: card.audioUrl !== ""
                        icon.name: player.playingId === card.entryId ? "media-playback-stop-symbolic" : "media-playback-start-symbolic"
                        text: player.playingId === card.entryId ? KI18n.i18nc("@action:button", "Stop") : KI18n.i18nc("@action:button", "Listen")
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
                        text: KI18n.i18nc("@action:button", "Copy")
                        onClicked: history.copy(card.entryId, card.showRaw)
                    }
                    ActionButton {
                        visible: card.rawText !== "" && card.rawText !== card.finalText
                        icon.name: "edit-select-text-symbolic"
                        text: card.showRaw ? KI18n.i18nc("@action:button", "Show final") : KI18n.i18nc("@action:button", "Show raw")
                        tone: "ghost"
                        onClicked: card.showRaw = !card.showRaw
                    }
                    ActionButton {
                        visible: card.audioUrl !== ""
                        icon.name: "view-refresh-symbolic"
                        text: KI18n.i18nc("@action:button", "Retranscribe")
                        tone: "ghost"
                        enabled: history.busyText === ""
                        onClicked: { retranscribeDialog.entryId = card.entryId; retranscribeDialog.open() }
                    }
                    ActionButton {
                        visible: card.finalText !== "" || card.rawText !== ""
                        icon.name: "tools-wizard-symbolic"
                        text: KI18n.i18nc("@action:button", "Refine")
                        tone: "ghost"
                        enabled: history.busyText === ""
                        onClicked: history.reprocess(card.entryId)
                    }
                    ActionButton {
                        visible: card.finalText !== ""
                        icon.name: "document-export-symbolic"
                        text: KI18n.i18nc("@action:button", "Export")
                        tone: "ghost"
                        onClicked: { exportDialog.entryId = card.entryId; exportDialog.open() }
                    }
                    ActionButton {
                        icon.name: "edit-delete-symbolic"
                        text: KI18n.i18nc("@action:button", "Delete")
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
        text: KI18n.i18n("Show more")
        icon.name: "go-down-symbolic"
        onClicked: history.loadMore()
    }

    // ---- Options ------------------------------------------------------------
    SectionTitle { title: KI18n.i18n("Keeping") }
    Card {
        SwitchRow {
            text: KI18n.i18n("Keep the history")
            checked: backend.v("History/enabled", backend.revision)
            onToggled: backend.setV("History/enabled", checked)
        }
        SwitchRow {
            text: KI18n.i18n("Keep the recording of each dictation")
            description: KI18n.i18n("To listen and retranscribe later. Stored in ~/.local/share/surr/recordings, for you only.")
            enabled: backend.v("History/enabled", backend.revision)
            checked: backend.v("History/keepAudio", backend.revision)
            onToggled: backend.setV("History/keepAudio", checked)
        }
        SwitchRow {
            text: KI18n.i18n("Pause the history")
            description: KI18n.i18n("While paused, nothing is kept (for a sensitive dictation). Also available from the tray menu.")
            enabled: backend.v("History/enabled", backend.revision)
            checked: backend.v("History/paused", backend.revision)
            onToggled: backend.setV("History/paused", checked)
        }
        SettingRow {
            title: KI18n.i18n("Delete texts older than")
            description: KI18n.i18n("0 = never.")
            Stepper {
                from: 0
                to: 3650
                value: backend.v("History/textRetentionDays", backend.revision)
                unit: KI18n.i18nc("@label unit", "days")
                accessibleName: KI18n.i18n("Delete texts older than (days; 0 = never)")
                onValueModified: backend.setV("History/textRetentionDays", value)
            }
        }
        SettingRow {
            title: KI18n.i18n("Delete recordings older than")
            description: KI18n.i18n("0 = never.")
            Stepper {
                from: 0
                to: 3650
                value: backend.v("History/audioRetentionDays", backend.revision)
                unit: KI18n.i18nc("@label unit", "days")
                accessibleName: KI18n.i18n("Delete recordings older than (days; 0 = never)")
                onValueModified: backend.setV("History/audioRetentionDays", value)
            }
        }
        SettingRow {
            title: KI18n.i18n("Maximum space for recordings")
            Stepper {
                from: 50
                to: 100000
                stepSize: 50
                value: backend.v("History/audioMaxMb", backend.revision)
                unit: "MB"
                accessibleName: KI18n.i18n("Maximum space for recordings (MB)")
                onValueModified: backend.setV("History/audioMaxMb", value)
            }
        }
        SettingRow {
            iconName: "starred-symbolic"
            tint: Brand.warning(page.dark)
            description: KI18n.i18n("Favorites are never removed by the automatic cleanup.")
        }
        ActionRow {
            iconName: "edit-delete-symbolic"
            tint: Brand.danger(page.dark)
            text: KI18n.i18n("Delete the entire history…")
            enabled: history.total > 0 || history.state === "ready"
            onClicked: confirmDeleteAll.open()
        }
    }
}
