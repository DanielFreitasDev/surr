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

    // 0.9: quem verifica, baixa e entrega ao supervisor é o daemon; a página
    // mostra o estado que ele informa e manda os pedidos para ele.
    SectionTitle { title: "Atualizações" }
    Card {
        id: updates
        readonly property var st: backend.updateStatus
        readonly property bool daemon: st.state !== undefined
        readonly property string phase: daemon ? st.state : ""
        readonly property bool busy: ["checking", "preparing", "installing"].indexOf(phase) >= 0
        readonly property string available: daemon && st.available ? st.available : ""
        readonly property bool skipped: available !== "" && st.skipped === available
        // O daemon já é outra versão: esta janela ainda é a anterior.
        readonly property bool restarted: daemon && st.installed !== backend.version
        readonly property real progress: daemon && st.total > 0 ? st.received / st.total : 0

        // Campo de texto do estado, vazio quando o daemon não mandou.
        function text(name) {
            return daemon && st[name] ? String(st[name]) : ""
        }

        function checkedAtText() {
            if (!daemon || !st.checkedAt) {
                return ""
            }
            return " Última consulta às " + new Date(st.checkedAt).toLocaleTimeString(Qt.locale(), Locale.ShortFormat) + "."
        }

        SwitchRow {
            iconName: "system-software-update-symbolic"
            tint: page.hue[1]
            text: "Procurar versões novas automaticamente"
            description: "A cada hora, nas releases do projeto no GitHub. O aviso da mesma versão aparece no máximo duas vezes por dia, e a atualização só começa se você pedir. Desligado, o Surr não faz essa consulta."
            checked: backend.v("Updates/checkAutomatically", backend.revision)
            onToggled: backend.setV("Updates/checkAutomatically", checked)
        }
        SettingRow {
            iconName: "help-about-symbolic"
            tint: page.hue[1]
            title: {
                if (!updates.daemon) {
                    return "Versão " + backend.version
                }
                switch (updates.phase) {
                case "checking": return "Procurando versões novas…"
                case "up-to-date": return "Você está na versão mais recente"
                case "available": return "Versão " + updates.available + " disponível" + (updates.skipped ? " (pulada)" : "")
                case "preparing": return "Baixando a versão " + updates.available + "… " + Math.round(updates.progress * 100) + "%"
                case "installing": return "Instalando a versão " + updates.available
                case "failed": return updates.available !== "" ? "Versão " + updates.available + " disponível" : "A consulta não deu certo"
                }
                return "Versão " + backend.version
            }
            description: {
                if (!updates.daemon) {
                    return "O Surr não está rodando: abra-o pelo menu para procurar versões novas."
                }
                const installed = "Instalada: " + updates.text("installed") + (updates.st.packaged ? " (pacote " + updates.text("package") + ")." : ".")
                switch (updates.phase) {
                case "up-to-date":
                    return installed + updates.checkedAtText()
                case "available":
                case "failed":
                    if (updates.available === "") {
                        return installed + updates.checkedAtText()
                    }
                    return updates.st.canInstall
                        ? installed + " A atualização baixa a versão nova e a atual (para voltar se algo falhar), pede a senha de administrador e reinicia o Surr."
                        : installed + " " + updates.text("reason")
                case "preparing":
                    return "Também vem a versão atual, para voltar a ela se algo falhar. O download continua com a janela fechada."
                case "installing":
                    return "Confirme com a senha de administrador. O Surr reinicia sozinho e avisa quando terminar; se algo falhar, ele volta para a versão " + updates.text("installed") + "."
                }
                return installed
            }
            Chip {
                visible: updates.daemon
                text: {
                    switch (updates.phase) {
                    case "checking": return "Procurando"
                    case "up-to-date": return "Em dia"
                    case "available": return updates.skipped ? "Pulada" : "Nova versão"
                    case "preparing": return "Baixando"
                    case "installing": return "Instalando"
                    case "failed": return "Falhou"
                    }
                    return "Não consultado"
                }
                tone: updates.busy ? "accent"
                    : updates.phase === "failed" ? "danger"
                    : updates.phase === "up-to-date" ? "success"
                    : updates.phase === "available" && !updates.skipped ? "accent" : "neutral"
                dot: updates.busy
                pulse: updates.busy
            }
            below: [
                ProgressLine {
                    Layout.fillWidth: true
                    visible: updates.phase === "preparing"
                    value: updates.progress
                },
                Banner {
                    visible: updates.restarted
                    tone: "success"
                    text: "O Surr foi atualizado para a versão " + updates.text("installed") + ". Feche e abra as Configurações para ver esta versão da janela."
                },
                Banner {
                    visible: updates.phase === "failed" && updates.text("message") !== ""
                    tone: "danger"
                    text: updates.text("message")
                },
                Flow {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing
                    visible: updates.daemon
                    ActionButton {
                        visible: updates.available !== "" && updates.st.canInstall && !updates.busy
                        text: "Atualizar para a " + updates.available
                        icon.name: "system-software-update-symbolic"
                        tone: "primary"
                        onClicked: backend.installUpdate()
                    }
                    ActionButton {
                        visible: !updates.busy
                        text: "Procurar agora"
                        icon.name: "view-refresh-symbolic"
                        tone: updates.available !== "" && updates.st.canInstall ? "secondary" : "primary"
                        onClicked: backend.checkForUpdates()
                    }
                    ActionButton {
                        visible: updates.available !== ""
                        text: "Ver novidades"
                        icon.name: "help-about-symbolic"
                        tone: "secondary"
                        onClicked: Qt.openUrlExternally(updates.text("notesUrl"))
                    }
                    ActionButton {
                        visible: updates.available !== "" && !updates.skipped && !updates.busy
                        text: "Pular esta versão"
                        icon.name: "dialog-cancel-symbolic"
                        tone: "secondary"
                        onClicked: backend.skipUpdate()
                    }
                }
            ]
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
