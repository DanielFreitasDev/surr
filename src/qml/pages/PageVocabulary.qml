import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.formcard as FormCard

/*
 * Tudo o que mexe na grafia do texto, na ordem em que acontece: o vocabulário
 * vai junto com o áudio (dica para o serviço), as palavras personalizadas e as
 * substituições corrigem depois. O "testar uma frase" roda essas etapas com o
 * rascunho de agora, sem serviço nenhum.
 */
SurrPage {
    title: "Vocabulário"
    subtitle: "Siglas, nomes e termos do seu dia a dia, escritos do jeito certo."

    FormCard.FormHeader { title: "Dica para o serviço" }
    FormCard.FormCard {
        FormCard.FormTextFieldDelegate {
            label: "Vocabulário"
            text: backend.hotwords
            placeholderText: "termos do seu domínio, separados por vírgula"
            onTextChanged: backend.hotwords = text
        }
        FormCard.FormTextDelegate {
            text: ""
            description: "Vai junto com o áudio, como sugestão. O serviço imita o estilo, mas não garante a grafia: para garantir, use as palavras personalizadas ou as substituições abaixo."
        }
    }

    FormCard.FormHeader { title: "Palavras personalizadas" }
    FormCard.FormCard {
        FormCard.AbstractFormDelegate {
            Layout.fillWidth: true
            background: null
            contentItem: ColumnLayout {
                QQC2.TextArea {
                    Layout.fillWidth: true
                    Layout.preferredHeight: Kirigami.Units.gridUnit * 5
                    wrapMode: TextEdit.Wrap
                    placeholderText: "GETRAN\nDetran-CE\nRenach"
                    text: backend.v("Text/customWords", 0)
                    // onTextChanged: quem digita e clica direto em OK não perde nada.
                    onTextChanged: backend.setV("Text/customWords", text)
                    Accessible.name: "Palavras personalizadas, uma por linha"
                }
                QQC2.Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    opacity: 0.75
                    font: Kirigami.Theme.smallFont
                    text: "Uma por linha. O que soar parecido (G-Tran, Gê Tran, getrãn) vira a forma escrita aqui. Palavras comuns da língua nunca são trocadas."
                }
            }
        }
        FormCard.FormDelegateSeparator {}
        FormCard.AbstractFormDelegate {
            Layout.fillWidth: true
            background: null
            contentItem: RowLayout {
                QQC2.Label { text: "Tolerância" }
                QQC2.Slider {
                    id: threshold
                    Layout.fillWidth: true
                    from: 0.05; to: 0.35; stepSize: 0.01
                    value: backend.v("Text/customWordsThreshold", 0)
                    onMoved: backend.setV("Text/customWordsThreshold", value)
                    Accessible.name: "Tolerância das palavras personalizadas"
                }
                QQC2.Label {
                    text: threshold.value <= 0.12 ? "Só o quase igual" : threshold.value <= 0.22 ? "Equilibrado" : "Generoso"
                }
            }
        }
    }

    FormCard.FormHeader { title: "Substituições" }
    FormCard.FormCard {
        FormCard.AbstractFormDelegate {
            Layout.fillWidth: true
            background: null
            contentItem: ColumnLayout {
                QQC2.TextArea {
                    Layout.fillWidth: true
                    Layout.preferredHeight: Kirigami.Units.gridUnit * 4
                    wrapMode: TextEdit.Wrap
                    text: backend.replacements
                    placeholderText: "G-Tran, GTRAN, Getran = GETRAN"
                    onTextChanged: backend.replacements = text
                    Accessible.name: "Substituições, uma regra por linha"
                }
                QQC2.Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    opacity: 0.75
                    font: Kirigami.Theme.smallFont
                    text: "Uma regra por linha. Corrige o texto depois da transcrição, palavra inteira, sem diferenciar maiúsculas. Vale também depois do pós-processamento."
                }
            }
        }
    }

    FormCard.FormHeader { title: "Limpeza" }
    FormCard.FormCard {
        FormCard.FormSwitchDelegate {
            text: "Remover hesitações"
            description: "Tira \"hum\", \"ahn\", \"éé\" e repetições como \"que que que\". Palavras de verdade (\"né\", \"então\", \"ah\") ficam."
            checked: backend.v("Text/fillerRemoval", backend.revision)
            onToggled: backend.setV("Text/fillerRemoval", checked)
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormSwitchDelegate {
            text: "Espaço depois do texto colado"
            description: "Para emendar o próximo ditado sem digitar o espaço."
            checked: backend.v("Text/trailingSpace", backend.revision)
            onToggled: backend.setV("Text/trailingSpace", checked)
        }
    }

    FormCard.FormHeader { title: "Gancho (avançado)" }
    FormCard.FormCard {
        FormCard.FormSwitchDelegate {
            text: "Passar o texto por um programa meu"
            description: "O programa recebe o texto na entrada padrão e devolve o texto final na saída. Se falhar ou passar de 30 s, vale o texto original."
            checked: backend.v("Text/hookEnabled", backend.revision)
            onToggled: backend.setV("Text/hookEnabled", checked)
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormTextFieldDelegate {
            label: "Programa"
            enabled: backend.v("Text/hookEnabled", backend.revision)
            text: backend.v("Text/hookPath", 0)
            placeholderText: "~/.config/surr/hooks/transcription"
            onTextChanged: backend.setV("Text/hookPath", text)
        }
    }

    FormCard.FormHeader { title: "Testar uma frase" }
    FormCard.FormCard {
        FormCard.FormTextFieldDelegate {
            id: phrase
            label: "Frase como o serviço devolveria"
            placeholderText: "abri o G-Tran e, hum, conferi o Renac"
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormTextDelegate {
            text: "Resultado"
            // Recalcula a cada mudança do rascunho (revision) ou da frase.
            description: phrase.text === "" ? "Digite uma frase acima."
                       : (backend.revision, backend.replacements, backend.hotwords, backend.testPhrase(phrase.text))
            descriptionItem.textFormat: Text.PlainText
        }
    }

    Item { implicitHeight: Kirigami.Units.gridUnit }
}
