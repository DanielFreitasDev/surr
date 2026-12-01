import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.formcard as FormCard

SurrPage {
    title: "Ditado"
    subtitle: "Como a tecla conduz a gravação, e o que conta como fala."

    FormCard.FormHeader { title: "Atalho" }
    FormCard.FormCard {
        FormCard.FormButtonDelegate {
            icon.name: "input-keyboard"
            text: "Alterar atalho…"
            description: "O atalho é gerenciado pelo sistema. Sugestão inicial: Pause/Break."
            onClicked: backend.configureShortcut()
        }
        FormCard.FormDelegateSeparator {}
        NoWheelComboBox {
            text: "Modo da tecla"
            textRole: "label"
            valueRole: "id"
            model: [
                { id: "hold", label: "Segurar para ditar (padrão)" },
                { id: "toggle", label: "Apertar para começar, apertar para parar" },
                { id: "hybrid", label: "Híbrido: toque trava, segurar grava" }
            ]
            Component.onCompleted: currentIndex = indexOfValue(backend.v("Shortcut/mode", 0))
            onActivated: backend.setV("Shortcut/mode", currentValue)
            description: {
                var m = backend.v("Shortcut/mode", backend.revision)
                if (m === "toggle") return "Soltar não faz nada; o segundo aperto encerra. Sem tempo mínimo."
                if (m === "hybrid") return "Um toque curto deixa gravando até o próximo aperto; segurar grava enquanto segura."
                return "Grava enquanto a tecla está apertada."
            }
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormSpinBoxDelegate {
            label: "Duração mínima (ms)"
            from: 0; to: 2000; stepSize: 50
            value: backend.minimumHoldMs
            onValueChanged: backend.minimumHoldMs = value
        }
        FormCard.FormTextDelegate {
            text: ""
            description: "Toques mais curtos que isso são descartados sem chamar nenhum serviço (modo segurar e híbrido)."
        }
    }

    FormCard.FormHeader { title: "Filtro de silêncio" }
    FormCard.FormCard {
        FormCard.FormSwitchDelegate {
            text: "Filtrar silêncio antes de transcrever"
            description: "Sem fala, nada é enviado: economiza cota e evita o texto que o Whisper inventa no silêncio. Se o filtro falhar, o áudio segue inteiro."
            checked: backend.v("Vad/enabled", backend.revision)
            onToggled: backend.setV("Vad/enabled", checked)
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormSpinBoxDelegate {
            label: "Fala mínima (ms)"
            enabled: backend.v("Vad/enabled", backend.revision)
            from: 0; to: 3000; stepSize: 50
            value: backend.v("Vad/minSpeechMs", backend.revision)
            onValueChanged: backend.setV("Vad/minSpeechMs", value)
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormSpinBoxDelegate {
            label: "Folga antes e depois da fala (ms)"
            enabled: backend.v("Vad/enabled", backend.revision)
            from: 0; to: 2000; stepSize: 50
            value: backend.v("Vad/paddingMs", backend.revision)
            onValueChanged: backend.setV("Vad/paddingMs", value)
        }
    }

    FormCard.FormHeader { title: "Atalhos opcionais" }
    FormCard.FormCard {
        FormCard.FormTextDelegate {
            icon.name: "dialog-information"
            text: "Ao ligar um destes, o KDE pede confirmação"
            description: "Cada atalho novo precisa ser aprovado no diálogo do sistema e ganhar uma tecla nas Configurações do Plasma."
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormSwitchDelegate {
            text: "Ditar com pós-processamento"
            description: "Um segundo atalho que dita e passa o texto pelo LLM escolhido."
            checked: backend.v("Shortcut/postProcessShortcutEnabled", backend.revision)
            onToggled: backend.setV("Shortcut/postProcessShortcutEnabled", checked)
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormSwitchDelegate {
            text: "Cancelar o ditado"
            description: "Descarta o ditado em curso, em qualquer etapa."
            checked: backend.v("Shortcut/cancelShortcutEnabled", backend.revision)
            onToggled: backend.setV("Shortcut/cancelShortcutEnabled", checked)
        }
    }

    Item { implicitHeight: Kirigami.Units.gridUnit }
}
