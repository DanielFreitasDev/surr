import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.ki18n
import "../components"
import "../components/Brand.js" as Brand

/*
 * Everything that touches the spelling of the text, in the order it happens:
 * the vocabulary goes along with the audio (a hint for the service), the
 * custom words and the replacements fix it afterwards. "Test a phrase" runs
 * these steps with the current draft, without any service.
 */
SurrPage {
    id: page
    title: KI18n.i18n("Vocabulary")
    subtitle: KI18n.i18n("Acronyms, names and terms from your daily work, spelled the right way.")

    // The arguments besides the text exist only so the binding recalculates
    // when the draft changes (revision, replacements, vocabulary).
    function phraseResult(text, revision, replacements, hotwords) {
        return backend.testPhrase(text)
    }

    SectionTitle { title: KI18n.i18n("Hint for the service") }
    Card {
        SettingRow {
            title: KI18n.i18n("Vocabulary")
            description: KI18n.i18n("It goes along with the audio, as a suggestion. The service imitates the style but does not guarantee the spelling: to guarantee it, use the custom words or the replacements below.")
            below: Field {
                text: backend.hotwords
                placeholderText: KI18n.i18n("terms from your field, separated by commas")
                onTextChanged: backend.hotwords = text
                Accessible.name: KI18n.i18n("Vocabulary")
            }
        }
    }

    SectionTitle { title: KI18n.i18n("Custom words") }
    Card {
        SettingRow {
            description: KI18n.i18n("One per line. Anything that sounds similar (G-Tran, Gê Tran, getrãn) becomes the form written here. Common words of the language are never replaced.")
            below: GrowingTextArea {
                Layout.minimumHeight: Kirigami.Units.gridUnit * 5
                placeholderText: "GETRAN\nDetran-CE\nRenach"
                text: backend.v("Text/customWords", 0)
                // onTextChanged: anyone who types and clicks OK right away loses nothing.
                onTextChanged: backend.setV("Text/customWords", text)
                Accessible.name: KI18n.i18n("Custom words, one per line")
            }
        }
        SettingRow {
            title: KI18n.i18n("Tolerance")
            description: KI18n.i18n("How different a word can sound and still be replaced.")
            below: RowLayout {
                Layout.fillWidth: true
                spacing: Kirigami.Units.largeSpacing
                SliderControl {
                    id: threshold
                    from: 0.05
                    to: 0.35
                    stepSize: 0.01
                    value: backend.v("Text/customWordsThreshold", 0)
                    onMoved: backend.setV("Text/customWordsThreshold", value)
                    Accessible.name: KI18n.i18n("Tolerance of the custom words")
                }
                Chip {
                    Layout.minimumWidth: Kirigami.Units.gridUnit * 6.5
                    text: threshold.value <= 0.12 ? KI18n.i18n("Near-identical only") : threshold.value <= 0.22 ? KI18n.i18n("Balanced") : KI18n.i18n("Generous")
                    tone: "accent"
                }
            }
        }
    }

    SectionTitle { title: KI18n.i18n("Replacements") }
    Card {
        SettingRow {
            description: KI18n.i18n("One rule per line. Fixes the text after the transcription, whole word, case-insensitive. It also applies after post-processing.")
            below: GrowingTextArea {
                Layout.minimumHeight: Kirigami.Units.gridUnit * 4
                text: backend.replacements
                placeholderText: "G-Tran, GTRAN, Getran = GETRAN"
                onTextChanged: backend.replacements = text
                Accessible.name: KI18n.i18n("Replacements, one rule per line")
            }
        }
    }

    SectionTitle { title: KI18n.i18n("Cleanup") }
    Card {
        SwitchRow {
            text: KI18n.i18n("Remove hesitations")
            description: KI18n.i18n("Removes \"hum\", \"ahn\", \"éé\" and repetitions like \"que que que\". Real words (\"né\", \"então\", \"ah\") stay.")
            checked: backend.v("Text/fillerRemoval", backend.revision)
            onToggled: backend.setV("Text/fillerRemoval", checked)
        }
    }

    SectionTitle { title: KI18n.i18n("Hook (advanced)") }
    Card {
        SwitchRow {
            text: KI18n.i18n("Pass the text through a program of my own")
            description: KI18n.i18n("The program receives the text on standard input and returns the final text on standard output. If it fails or takes longer than 30 s, the original text is used.")
            checked: backend.v("Text/hookEnabled", backend.revision)
            onToggled: backend.setV("Text/hookEnabled", checked)
        }
        SettingRow {
            enabled: backend.v("Text/hookEnabled", backend.revision)
            title: KI18n.i18n("Program")
            below: Field {
                text: backend.v("Text/hookPath", 0)
                placeholderText: "~/.config/surr/hooks/transcription"
                onTextChanged: backend.setV("Text/hookPath", text)
                Accessible.name: KI18n.i18n("Hook program")
            }
        }
    }

    SectionTitle { title: KI18n.i18n("Test a phrase") }
    Card {
        SettingRow {
            title: KI18n.i18n("Phrase as the service would return it")
            below: Field {
                id: phrase
                placeholderText: "abri o G-Tran e, hum, conferi o Renac"
                Accessible.name: KI18n.i18n("Phrase as the service would return it")
            }
        }
        SettingRow {
            title: KI18n.i18n("Result")
            below: Rectangle {
                Layout.fillWidth: true
                implicitHeight: resultLabel.implicitHeight + Kirigami.Units.largeSpacing * 2
                radius: Brand.radiusControl
                color: phrase.text === "" ? Brand.inset(page.dark) : Brand.accentSoft(page.dark)
                border.width: 1
                border.color: phrase.text === "" ? Brand.border(page.dark) : Qt.alpha(Brand.accent(page.dark), 0.35)
                Behavior on color {
                    ColorAnimation { duration: Kirigami.Units.longDuration }
                }
                QQC2.Label {
                    id: resultLabel
                    anchors.fill: parent
                    anchors.margins: Kirigami.Units.largeSpacing
                    // Recalculates on every change of the draft (revision) or of the phrase.
                    text: phrase.text === "" ? KI18n.i18n("Type a phrase above.")
                        : page.phraseResult(phrase.text, backend.revision, backend.replacements, backend.hotwords)
                    color: phrase.text === "" ? Brand.text2(page.dark) : Brand.text(page.dark)
                    font.bold: phrase.text !== ""
                    wrapMode: Text.Wrap
                    textFormat: Text.PlainText
                }
            }
        }
    }
}
