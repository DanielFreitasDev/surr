import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n
import "../components"
import "../components/Brand.js" as Brand

SurrPage {
    id: page
    title: KI18n.i18n("Dictation")
    subtitle: KI18n.i18n("How the key drives the recording, and what counts as speech.")

    SectionTitle { title: KI18n.i18n("Shortcut") }
    Card {
        SettingRow {
            visible: backend.shortcutText !== ""
            iconName: "input-keyboard-symbolic"
            tint: page.hue[1]
            title: KI18n.i18n("Dictation key")
            description: KI18n.i18n("As the system registered it. To change it, use \"Change shortcut…\".")
            KeyCombo {
                shortcut: backend.shortcutText
            }
        }
        ActionRow {
            iconName: "configure-symbolic"
            tint: page.hue[1]
            text: KI18n.i18nc("@action:button", "Change shortcut…")
            description: KI18n.i18n("The shortcut is managed by the system. Initial suggestion: Pause/Break.")
            onClicked: backend.configureShortcut()
        }
        SettingRow {
            title: KI18n.i18n("Key mode")
            description: {
                const m = backend.v("Shortcut/mode", backend.revision)
                if (m === "toggle") return KI18n.i18n("Press to start, press to stop. Releasing does nothing; the second press ends it. No minimum time.")
                if (m === "hybrid") return KI18n.i18n("Hybrid: a short tap keeps recording until the next press; holding records while held.")
                return KI18n.i18n("Hold to dictate (default): records while the key is pressed.")
            }
            below: Segmented {
                options: [
                    { value: "hold", label: KI18n.i18nc("@option key mode", "Hold") },
                    { value: "toggle", label: KI18n.i18nc("@option key mode", "Toggle") },
                    { value: "hybrid", label: KI18n.i18nc("@option key mode", "Hybrid") }
                ]
                value: backend.v("Shortcut/mode", backend.revision)
                onActivated: (value) => backend.setV("Shortcut/mode", value)
            }
        }
        SettingRow {
            title: KI18n.i18n("Minimum duration")
            description: KI18n.i18n("Taps shorter than this are discarded without calling any service (hold and hybrid modes).")
            Stepper {
                from: 0
                to: 2000
                stepSize: 50
                value: backend.minimumHoldMs
                unit: KI18n.i18nc("@item:valuesuffix milliseconds", "ms")
                accessibleName: KI18n.i18n("Minimum duration (ms)")
                onValueModified: backend.minimumHoldMs = value
            }
        }
    }

    SectionTitle { title: KI18n.i18n("Silence filter") }
    Card {
        SwitchRow {
            text: KI18n.i18n("Filter silence before transcribing")
            description: KI18n.i18n("Without speech, nothing is sent: it saves quota and avoids the text Whisper makes up in silence. If the filter fails, the whole audio goes through.")
            checked: backend.v("Vad/enabled", backend.revision)
            onToggled: backend.setV("Vad/enabled", checked)
        }
        SettingRow {
            enabled: backend.v("Vad/enabled", backend.revision)
            title: KI18n.i18n("Minimum speech")
            description: KI18n.i18n("Speech segments shorter than this count as noise.")
            Stepper {
                from: 0
                to: 3000
                stepSize: 50
                value: backend.v("Vad/minSpeechMs", backend.revision)
                unit: KI18n.i18nc("@item:valuesuffix milliseconds", "ms")
                accessibleName: KI18n.i18n("Minimum speech (ms)")
                onValueModified: backend.setV("Vad/minSpeechMs", value)
            }
        }
        SettingRow {
            enabled: backend.v("Vad/enabled", backend.revision)
            title: KI18n.i18n("Padding before and after speech")
            description: KI18n.i18n("The audio is trimmed at the ends, with this margin before the first and after the last speech.")
            Stepper {
                from: 0
                to: 2000
                stepSize: 50
                value: backend.v("Vad/paddingMs", backend.revision)
                unit: KI18n.i18nc("@item:valuesuffix milliseconds", "ms")
                accessibleName: KI18n.i18n("Padding before and after speech (ms)")
                onValueModified: backend.setV("Vad/paddingMs", value)
            }
        }
    }

    SectionTitle { title: KI18n.i18n("Optional shortcuts") }
    Banner {
        Layout.bottomMargin: Kirigami.Units.largeSpacing
        tone: "accent"
        text: KI18n.i18n("When you turn one of these on, KDE asks for confirmation: each new shortcut must be approved in the system dialog and given a key in the Plasma Settings.")
    }
    Card {
        SwitchRow {
            iconName: "tools-wizard-symbolic"
            tint: Brand.hue(4)[1]
            text: KI18n.i18n("Dictate with post-processing")
            description: KI18n.i18n("A second shortcut that dictates and runs the text through the chosen LLM.")
            checked: backend.v("Shortcut/postProcessShortcutEnabled", backend.revision)
            onToggled: backend.setV("Shortcut/postProcessShortcutEnabled", checked)
        }
        SwitchRow {
            iconName: "dialog-cancel-symbolic"
            tint: Brand.hue(2)[1]
            text: KI18n.i18n("Cancel dictation")
            description: KI18n.i18n("Discards the dictation in progress, at any stage.")
            checked: backend.v("Shortcut/cancelShortcutEnabled", backend.revision)
            onToggled: backend.setV("Shortcut/cancelShortcutEnabled", checked)
        }
    }
}
