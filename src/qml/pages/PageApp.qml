import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n
import "../components"
import "../components/Brand.js" as Brand

SurrPage {
    id: page
    title: KI18n.i18n("App")
    subtitle: KI18n.i18n("Language, startup, debugging and licenses.")

    SectionTitle { title: KI18n.i18n("General") }
    Card {
        SettingRow {
            iconName: "preferences-desktop-locale-symbolic"
            tint: page.hue[1]
            title: KI18n.i18n("Interface language")
            description: KI18n.i18n("The language of this window, the tray menu, the capsule and the notifications. System follows the language of Plasma. Dictation has its own setting, under Transcription.")
            // Language names stay in their own language, so anyone can find
            // theirs whatever the current interface language is.
            below: Segmented {
                options: [
                    { value: "system", label: KI18n.i18n("System") },
                    { value: "en_US", label: "English" },
                    { value: "pt_BR", label: "Português (Brasil)" },
                    { value: "es", label: "Español" }
                ]
                value: backend.interfaceLanguage
                onActivated: (value) => backend.interfaceLanguage = value
            }
        }
        SwitchRow {
            iconName: "system-run-symbolic"
            tint: page.hue[1]
            text: KI18n.i18n("Start with the session")
            checked: backend.autostart
            onToggled: backend.autostart = checked
        }
        SwitchRow {
            iconName: "tools-symbolic"
            tint: page.hue[1]
            text: KI18n.i18n("Debug mode: keep the audio files")
            description: KI18n.i18n("Without history, the audio is deleted right after the transcription. Neither the audio nor the text goes to the logs.")
            checked: backend.debugKeepAudio
            onToggled: backend.debugKeepAudio = checked
        }
    }

    // 0.9: the daemon checks, downloads and hands over to the supervisor; the
    // page shows the state the daemon reports and sends it the requests.
    SectionTitle { title: KI18n.i18n("Updates") }
    Card {
        id: updates
        readonly property var st: backend.updateStatus
        readonly property bool daemon: st.state !== undefined
        readonly property string phase: daemon ? st.state : ""
        readonly property bool busy: ["checking", "preparing", "installing"].indexOf(phase) >= 0
        readonly property string available: daemon && st.available ? st.available : ""
        readonly property bool skipped: available !== "" && st.skipped === available
        // The daemon is already another version: this window is still the old one.
        readonly property bool restarted: daemon && st.installed !== backend.version
        readonly property real progress: daemon && st.total > 0 ? st.received / st.total : 0

        // A text field of the state, empty when the daemon did not send it.
        function text(name) {
            return daemon && st[name] ? String(st[name]) : ""
        }

        function checkedAtText() {
            if (!daemon || !st.checkedAt) {
                return ""
            }
            return " " + KI18n.i18n("Last checked at %1.", new Date(st.checkedAt).toLocaleTimeString(Qt.locale(), Locale.ShortFormat))
        }

        SwitchRow {
            iconName: "system-software-update-symbolic"
            tint: page.hue[1]
            text: KI18n.i18n("Check for new versions automatically")
            description: KI18n.i18n("Every hour, in the project's releases on GitHub. The notice for the same version shows up at most twice a day, and the update only starts if you ask for it. When off, Surr never makes this check.")
            checked: backend.v("Updates/checkAutomatically", backend.revision)
            onToggled: backend.setV("Updates/checkAutomatically", checked)
        }
        SettingRow {
            iconName: "help-about-symbolic"
            tint: page.hue[1]
            title: {
                if (!updates.daemon) {
                    return KI18n.i18n("Version %1", backend.version)
                }
                switch (updates.phase) {
                case "checking": return KI18n.i18n("Checking for new versions…")
                case "up-to-date": return KI18n.i18n("You are on the latest version")
                case "available": return updates.skipped ? KI18n.i18n("Version %1 available (skipped)", updates.available) : KI18n.i18n("Version %1 available", updates.available)
                case "preparing": return KI18n.i18n("Downloading version %1… %2%", updates.available, Math.round(updates.progress * 100))
                case "installing": return KI18n.i18n("Installing version %1", updates.available)
                case "failed": return updates.available !== "" ? KI18n.i18n("Version %1 available", updates.available) : KI18n.i18n("The check did not work")
                }
                return KI18n.i18n("Version %1", backend.version)
            }
            description: {
                if (!updates.daemon) {
                    return KI18n.i18n("Surr is not running: open it from the menu to check for new versions.")
                }
                const installed = updates.st.packaged
                    ? KI18n.i18n("Installed: %1 (package %2).", updates.text("installed"), updates.text("package"))
                    : KI18n.i18n("Installed: %1.", updates.text("installed"))
                switch (updates.phase) {
                case "up-to-date":
                    return installed + updates.checkedAtText()
                case "available":
                case "failed":
                    if (updates.available === "") {
                        return installed + updates.checkedAtText()
                    }
                    return updates.st.canInstall
                        ? installed + " " + KI18n.i18n("The update downloads the new version and the current one (to go back if something fails), asks for the administrator password and restarts Surr.")
                        : installed + " " + updates.text("reason")
                case "preparing":
                    return KI18n.i18n("The current version comes too, to go back to it if something fails. The download goes on with the window closed.")
                case "installing":
                    return KI18n.i18n("Confirm with the administrator password. Surr restarts on its own and tells you when it is done; if something fails, it goes back to version %1.", updates.text("installed"))
                }
                return installed
            }
            Chip {
                visible: updates.daemon
                text: {
                    switch (updates.phase) {
                    case "checking": return KI18n.i18n("Checking")
                    case "up-to-date": return KI18n.i18n("Up to date")
                    case "available": return updates.skipped ? KI18n.i18n("Skipped") : KI18n.i18n("New version")
                    case "preparing": return KI18n.i18n("Downloading")
                    case "installing": return KI18n.i18n("Installing")
                    case "failed": return KI18n.i18n("Failed")
                    }
                    return KI18n.i18n("Not checked")
                }
                tone: updates.busy ? "accent"
                    : updates.phase === "failed" ? "danger"
                    : updates.phase === "up-to-date" ? "success"
                    : updates.phase === "available" && !updates.skipped ? "accent" : "neutral"
                dot: updates.busy
                pulse: updates.busy
            }
            below: [
                ProgressLine {
                    Layout.fillWidth: true
                    visible: updates.phase === "preparing"
                    value: updates.progress
                },
                Banner {
                    visible: updates.restarted
                    tone: "success"
                    text: KI18n.i18n("Surr was updated to version %1. Close and reopen the settings to see this version of the window.", updates.text("installed"))
                },
                Banner {
                    visible: updates.phase === "failed" && updates.text("message") !== ""
                    tone: "danger"
                    text: updates.text("message")
                },
                Flow {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing
                    visible: updates.daemon
                    ActionButton {
                        visible: updates.available !== "" && updates.st.canInstall && !updates.busy
                        text: KI18n.i18n("Update to %1", updates.available)
                        icon.name: "system-software-update-symbolic"
                        tone: "primary"
                        onClicked: backend.installUpdate()
                    }
                    ActionButton {
                        visible: !updates.busy
                        text: KI18n.i18n("Check now")
                        icon.name: "view-refresh-symbolic"
                        tone: updates.available !== "" && updates.st.canInstall ? "secondary" : "primary"
                        onClicked: backend.checkForUpdates()
                    }
                    ActionButton {
                        visible: updates.available !== ""
                        text: KI18n.i18n("What's new")
                        icon.name: "help-about-symbolic"
                        tone: "secondary"
                        onClicked: Qt.openUrlExternally(updates.text("notesUrl"))
                    }
                    ActionButton {
                        visible: updates.available !== "" && !updates.skipped && !updates.busy
                        text: KI18n.i18n("Skip this version")
                        icon.name: "dialog-cancel-symbolic"
                        tone: "secondary"
                        onClicked: backend.skipUpdate()
                    }
                }
            ]
        }
    }

    SectionTitle { title: KI18n.i18n("About") }
    Card {
        // The introduction card: the mark, the name and the motto of the banner.
        Item {
            Layout.fillWidth: true
            implicitHeight: aboutRow.implicitHeight + Kirigami.Units.gridUnit * 2
            clip: true

            // Centers more than one radius away from the corners: the item clips
            // with straight edges, and a glow touching a corner would look
            // square on the rounded card.
            Glow {
                width: Kirigami.Units.gridUnit * 14
                height: width
                x: parent.width * 0.80 - width / 2
                y: -height * 0.35
                tint: Brand.teal
                strength: page.dark ? 0.28 : 0.16
            }
            Glow {
                width: Kirigami.Units.gridUnit * 14
                height: width
                x: parent.width * 0.16 - width / 2
                y: -height * 0.25
                tint: Brand.violet
                strength: page.dark ? 0.32 : 0.18
            }

            RowLayout {
                id: aboutRow
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.margins: Kirigami.Units.gridUnit
                spacing: Kirigami.Units.gridUnit

                BrandMark {
                    size: Math.round(Kirigami.Units.gridUnit * 3.4)
                    glow: false
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing
                    RowLayout {
                        spacing: Kirigami.Units.smallSpacing
                        QQC2.Label {
                            text: "Surr"
                            color: Brand.text(page.dark)
                            font.pointSize: Kirigami.Theme.defaultFont.pointSize * Brand.typeDisplay
                            font.bold: true
                            font.letterSpacing: Brand.displayLetterSpacing
                        }
                        Chip {
                            text: backend.version
                            tone: "accent"
                        }
                    }
                    QQC2.Label {
                        Layout.fillWidth: true
                        text: KI18n.i18n("Hold. Speak. Release.")
                        color: Brand.accent(page.dark)
                        font.bold: true
                    }
                    QQC2.Label {
                        Layout.fillWidth: true
                        text: KI18n.i18n("Surr %1 — push-to-talk voice dictation for KDE Plasma. GPL-3.0 license.", backend.version)
                        color: Brand.text2(page.dark)
                        wrapMode: Text.Wrap
                        textFormat: Text.PlainText
                    }
                }
            }
        }
        SettingRow {
            iconName: "help-about-symbolic"
            tint: page.hue[1]
            title: KI18n.i18n("Third-party components")
            description: KI18n.i18n("transcribe.cpp and ggml (MIT); Silero VAD (MIT); Whisper models (Apache 2.0), Parakeet (CC-BY 4.0, NVIDIA), Qwen3-ASR (Apache 2.0); FLEURS test clips (CC-BY 4.0). Details in docs/THIRD-PARTY.md.")
        }
    }
}
