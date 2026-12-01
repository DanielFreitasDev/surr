import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import "../components"
import "../components/Brand.js" as Brand

/*
 * Tudo o que mexe na grafia do texto, na ordem em que acontece: o vocabulário
 * vai junto com o áudio (dica para o serviço), as palavras personalizadas e as
 * substituições corrigem depois. O "testar uma frase" roda essas etapas com o
 * rascunho de agora, sem serviço nenhum.
 */
SurrPage {
    id: page
    title: "Vocabulário"
    subtitle: "Siglas, nomes e termos do seu dia a dia, escritos do jeito certo."

    // Os argumentos além do texto só existem para a ligação recalcular quando
    // o rascunho muda (revision, substituições, vocabulário).
    function phraseResult(text, revision, replacements, hotwords) {
        return backend.testPhrase(text)
    }

    SectionTitle { title: "Dica para o serviço" }
    Card {
        SettingRow {
            title: "Vocabulário"
            description: "Vai junto com o áudio, como sugestão. O serviço imita o estilo, mas não garante a grafia: para garantir, use as palavras personalizadas ou as substituições abaixo."
            below: Field {
                text: backend.hotwords
                placeholderText: "termos do seu domínio, separados por vírgula"
                onTextChanged: backend.hotwords = text
                Accessible.name: "Vocabulário"
            }
        }
    }

    SectionTitle { title: "Palavras personalizadas" }
    Card {
        SettingRow {
            description: "Uma por linha. O que soar parecido (G-Tran, Gê Tran, getrãn) vira a forma escrita aqui. Palavras comuns da língua nunca são trocadas."
            below: GrowingTextArea {
                Layout.minimumHeight: Kirigami.Units.gridUnit * 5
                placeholderText: "GETRAN\nDetran-CE\nRenach"
                text: backend.v("Text/customWords", 0)
                // onTextChanged: quem digita e clica direto em OK não perde nada.
                onTextChanged: backend.setV("Text/customWords", text)
                Accessible.name: "Palavras personalizadas, uma por linha"
            }
        }
        SettingRow {
            title: "Tolerância"
            description: "Quanto uma palavra pode soar diferente e ainda ser trocada."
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
                    Accessible.name: "Tolerância das palavras personalizadas"
                }
                Chip {
                    Layout.minimumWidth: Kirigami.Units.gridUnit * 6.5
                    text: threshold.value <= 0.12 ? "Só o quase igual" : threshold.value <= 0.22 ? "Equilibrado" : "Generoso"
                    tone: "accent"
                }
            }
        }
    }

    SectionTitle { title: "Substituições" }
    Card {
        SettingRow {
            description: "Uma regra por linha. Corrige o texto depois da transcrição, palavra inteira, sem diferenciar maiúsculas. Vale também depois do pós-processamento."
            below: GrowingTextArea {
                Layout.minimumHeight: Kirigami.Units.gridUnit * 4
                text: backend.replacements
                placeholderText: "G-Tran, GTRAN, Getran = GETRAN"
                onTextChanged: backend.replacements = text
                Accessible.name: "Substituições, uma regra por linha"
            }
        }
    }

    SectionTitle { title: "Limpeza" }
    Card {
        SwitchRow {
            text: "Remover hesitações"
            description: "Tira \"hum\", \"ahn\", \"éé\" e repetições como \"que que que\". Palavras de verdade (\"né\", \"então\", \"ah\") ficam."
            checked: backend.v("Text/fillerRemoval", backend.revision)
            onToggled: backend.setV("Text/fillerRemoval", checked)
        }
    }

    SectionTitle { title: "Gancho (avançado)" }
    Card {
        SwitchRow {
            text: "Passar o texto por um programa meu"
            description: "O programa recebe o texto na entrada padrão e devolve o texto final na saída. Se falhar ou passar de 30 s, vale o texto original."
            checked: backend.v("Text/hookEnabled", backend.revision)
            onToggled: backend.setV("Text/hookEnabled", checked)
        }
        SettingRow {
            enabled: backend.v("Text/hookEnabled", backend.revision)
            title: "Programa"
            below: Field {
                text: backend.v("Text/hookPath", 0)
                placeholderText: "~/.config/surr/hooks/transcription"
                onTextChanged: backend.setV("Text/hookPath", text)
                Accessible.name: "Programa do gancho"
            }
        }
    }

    SectionTitle { title: "Testar uma frase" }
    Card {
        SettingRow {
            title: "Frase como o serviço devolveria"
            below: Field {
                id: phrase
                placeholderText: "abri o G-Tran e, hum, conferi o Renac"
                Accessible.name: "Frase como o serviço devolveria"
            }
        }
        SettingRow {
            title: "Resultado"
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
                    // Recalcula a cada mudança do rascunho (revision) ou da frase.
                    text: phrase.text === "" ? "Digite uma frase acima."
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
