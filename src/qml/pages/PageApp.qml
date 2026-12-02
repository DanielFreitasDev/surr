import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import "../components"
import "../components/Brand.js" as Brand

SurrPage {
    id: page
    title: "Aplicativo"
    subtitle: "Partida, depuração e licenças."

    SectionTitle { title: "Geral" }
    Card {
        SwitchRow {
            iconName: "system-run-symbolic"
            tint: page.hue[1]
            text: "Iniciar com a sessão"
            checked: backend.autostart
            onToggled: backend.autostart = checked
        }
        SwitchRow {
            iconName: "tools-symbolic"
            tint: page.hue[1]
            text: "Modo de depuração: manter os arquivos de áudio"
            description: "Sem o histórico, o áudio é apagado logo após a transcrição. Nem o áudio nem o texto vão para os logs."
            checked: backend.debugKeepAudio
            onToggled: backend.debugKeepAudio = checked
        }
    }

    SectionTitle { title: "Sobre" }
    Card {
        // Cartão de apresentação: a marca, o nome e o lema do banner.
        Item {
            Layout.fillWidth: true
            implicitHeight: aboutRow.implicitHeight + Kirigami.Units.gridUnit * 2
            clip: true

            // Centros a mais de um raio dos cantos: o recorte do item é reto,
            // e um brilho encostado no canto apareceria quadrado sobre o
            // cartão arredondado.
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
                        text: "Segure. Fale. Solte."
                        color: Brand.accent(page.dark)
                        font.bold: true
                    }
                    QQC2.Label {
                        Layout.fillWidth: true
                        text: "Surr " + backend.version + " — ditado por voz push-to-talk para o KDE Plasma. Licença GPL-3.0."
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
            title: "Componentes de terceiros"
            description: "transcribe.cpp e ggml (MIT); Silero VAD (MIT); modelos Whisper (Apache 2.0), Parakeet (CC-BY 4.0, NVIDIA), Qwen3-ASR (Apache 2.0); clipes de teste do FLEURS (CC-BY 4.0). Detalhes em docs/TERCEIROS.md."
        }
    }
}
