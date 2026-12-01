import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.formcard as FormCard

SurrPage {
    title: "Aplicativo"
    subtitle: "Partida, depuração e licenças."

    FormCard.FormHeader { title: "Geral" }
    FormCard.FormCard {
        FormCard.FormSwitchDelegate {
            text: "Iniciar com a sessão"
            checked: backend.autostart
            onToggled: backend.autostart = checked
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormSwitchDelegate {
            text: "Modo de depuração: manter os arquivos de áudio"
            description: "Sem o histórico, o áudio é apagado logo após a transcrição. Nem o áudio nem o texto vão para os logs."
            checked: backend.debugKeepAudio
            onToggled: backend.debugKeepAudio = checked
        }
    }

    FormCard.FormHeader { title: "Sobre" }
    FormCard.FormCard {
        FormCard.FormTextDelegate {
            text: "Surr " + backend.version
            description: "Ditado por voz push-to-talk para o KDE Plasma. Licença GPL-3.0."
        }
        FormCard.FormDelegateSeparator {}
        FormCard.FormTextDelegate {
            text: "Componentes de terceiros"
            description: "transcribe.cpp e ggml (MIT); Silero VAD (MIT); modelos Whisper (Apache 2.0), Parakeet (CC-BY 4.0, NVIDIA), Qwen3-ASR (Apache 2.0); clipes de teste do FLEURS (CC-BY 4.0). Detalhes em docs/TERCEIROS.md."
        }
    }

    Item { implicitHeight: Kirigami.Units.gridUnit }
}
