import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.formcard as FormCard

SurrPage {
    title: "Colagem"
    subtitle: "O texto sempre vai para a área de transferência; aqui se decide se ele também é colado onde o cursor estava."

    FormCard.FormHeader { title: "Colagem automática" }
    FormCard.FormCard {
        FormCard.FormSwitchDelegate {
            text: "Colar automaticamente onde o cursor estiver"
            checked: backend.autoPaste
            onToggled: backend.autoPaste = checked
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormSwitchDelegate {
            text: "Usar Ctrl+Shift+V (colagem em terminais)"
            enabled: backend.autoPaste
            checked: backend.terminalPaste
            onToggled: backend.terminalPaste = checked
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormSwitchDelegate {
            text: "Acrescentar um espaço ao final do texto"
            description: "Útil para ditar frases seguidas sem juntar a última palavra com a próxima."
            checked: backend.v("Text/trailingSpace", backend.revision)
            onToggled: backend.setV("Text/trailingSpace", checked)
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormButtonDelegate {
            icon.name: "dialog-password"
            text: "Autorizar…"
            description: "A colagem automática usa o portal do sistema. A autorização é pedida uma vez e fica guardada."
            onClicked: backend.authorizePaste()
        }
    }

    Item { implicitHeight: Kirigami.Units.gridUnit }
}
