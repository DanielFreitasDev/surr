import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import "../components"
import "../components/Brand.js" as Brand

SurrPage {
    id: page
    title: "Ditado"
    subtitle: "Como a tecla conduz a gravação, e o que conta como fala."

    SectionTitle { title: "Atalho" }
    Card {
        SettingRow {
            visible: backend.shortcutText !== ""
            iconName: "input-keyboard-symbolic"
            tint: page.hue[1]
            title: "Tecla do ditado"
            description: "Como o sistema registrou. Para trocar, use \"Alterar atalho…\"."
            KeyCombo {
                shortcut: backend.shortcutText
            }
        }
        ActionRow {
            iconName: "configure-symbolic"
            tint: page.hue[1]
            text: "Alterar atalho…"
            description: "O atalho é gerenciado pelo sistema. Sugestão inicial: Pause/Break."
            onClicked: backend.configureShortcut()
        }
        SettingRow {
            title: "Modo da tecla"
            description: {
                const m = backend.v("Shortcut/mode", backend.revision)
                if (m === "toggle") return "Apertar para começar, apertar para parar. Soltar não faz nada; o segundo aperto encerra. Sem tempo mínimo."
                if (m === "hybrid") return "Híbrido: um toque curto deixa gravando até o próximo aperto; segurar grava enquanto segura."
                return "Segurar para ditar (padrão): grava enquanto a tecla está apertada."
            }
            below: Segmented {
                options: [
                    { value: "hold", label: "Segurar" },
                    { value: "toggle", label: "Alternar" },
                    { value: "hybrid", label: "Híbrido" }
                ]
                value: backend.v("Shortcut/mode", backend.revision)
                onActivated: (value) => backend.setV("Shortcut/mode", value)
            }
        }
        SettingRow {
            title: "Duração mínima"
            description: "Toques mais curtos que isso são descartados sem chamar nenhum serviço (modo segurar e híbrido)."
            Stepper {
                from: 0
                to: 2000
                stepSize: 50
                value: backend.minimumHoldMs
                unit: "ms"
                accessibleName: "Duração mínima (ms)"
                onValueModified: backend.minimumHoldMs = value
            }
        }
    }

    SectionTitle { title: "Filtro de silêncio" }
    Card {
        SwitchRow {
            text: "Filtrar silêncio antes de transcrever"
            description: "Sem fala, nada é enviado: economiza cota e evita o texto que o Whisper inventa no silêncio. Se o filtro falhar, o áudio segue inteiro."
            checked: backend.v("Vad/enabled", backend.revision)
            onToggled: backend.setV("Vad/enabled", checked)
        }
        SettingRow {
            enabled: backend.v("Vad/enabled", backend.revision)
            title: "Fala mínima"
            description: "Trechos de fala mais curtos que isso contam como ruído."
            Stepper {
                from: 0
                to: 3000
                stepSize: 50
                value: backend.v("Vad/minSpeechMs", backend.revision)
                unit: "ms"
                accessibleName: "Fala mínima (ms)"
                onValueModified: backend.setV("Vad/minSpeechMs", value)
            }
        }
        SettingRow {
            enabled: backend.v("Vad/enabled", backend.revision)
            title: "Folga antes e depois da fala"
            description: "O áudio é recortado nas pontas, com esta margem antes da primeira e depois da última fala."
            Stepper {
                from: 0
                to: 2000
                stepSize: 50
                value: backend.v("Vad/paddingMs", backend.revision)
                unit: "ms"
                accessibleName: "Folga antes e depois da fala (ms)"
                onValueModified: backend.setV("Vad/paddingMs", value)
            }
        }
    }

    SectionTitle { title: "Atalhos opcionais" }
    Banner {
        Layout.bottomMargin: Kirigami.Units.largeSpacing
        tone: "accent"
        text: "Ao ligar um destes, o KDE pede confirmação: cada atalho novo precisa ser aprovado no diálogo do sistema e ganhar uma tecla nas Configurações do Plasma."
    }
    Card {
        SwitchRow {
            iconName: "tools-wizard-symbolic"
            tint: Brand.hue(4)[1]
            text: "Ditar com pós-processamento"
            description: "Um segundo atalho que dita e passa o texto pelo LLM escolhido."
            checked: backend.v("Shortcut/postProcessShortcutEnabled", backend.revision)
            onToggled: backend.setV("Shortcut/postProcessShortcutEnabled", checked)
        }
        SwitchRow {
            iconName: "dialog-cancel-symbolic"
            tint: Brand.hue(2)[1]
            text: "Cancelar o ditado"
            description: "Descarta o ditado em curso, em qualquer etapa."
            checked: backend.v("Shortcut/cancelShortcutEnabled", backend.revision)
            onToggled: backend.setV("Shortcut/cancelShortcutEnabled", checked)
        }
    }
}
