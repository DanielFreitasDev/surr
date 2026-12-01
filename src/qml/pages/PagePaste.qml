import QtQuick
import "../components"

SurrPage {
    id: page
    title: "Colagem"
    subtitle: "O texto sempre vai para a área de transferência; aqui se decide se ele também é colado onde o cursor estava."

    SectionTitle { title: "Colagem automática" }
    Card {
        SwitchRow {
            iconName: "edit-paste-symbolic"
            tint: page.hue[1]
            text: "Colar automaticamente onde o cursor estiver"
            checked: backend.autoPaste
            onToggled: backend.autoPaste = checked
        }
        SwitchRow {
            iconName: "utilities-terminal-symbolic"
            tint: page.hue[1]
            text: "Usar Ctrl+Shift+V (colagem em terminais)"
            enabled: backend.autoPaste
            checked: backend.terminalPaste
            onToggled: backend.terminalPaste = checked
        }
        SwitchRow {
            iconName: "insert-text-symbolic"
            tint: page.hue[1]
            text: "Acrescentar um espaço ao final do texto"
            description: "Útil para ditar frases seguidas sem juntar a última palavra com a próxima."
            checked: backend.v("Text/trailingSpace", backend.revision)
            onToggled: backend.setV("Text/trailingSpace", checked)
        }
    }

    SectionTitle { title: "Permissão" }
    Card {
        ActionRow {
            iconName: "lock-symbolic"
            tint: page.hue[1]
            text: "Autorizar…"
            description: "A colagem automática usa o portal do sistema. A autorização é pedida uma vez e fica guardada."
            onClicked: backend.authorizePaste()
        }
    }
}
