import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Botão. Tons:
 *   primary    gradiente da marca com brilho; uma ação principal por área
 *   secondary  superfície com borda (o padrão)
 *   ghost      só texto, fundo aparece no hover
 *   danger     texto vermelho, fundo tingido no hover (apagar)
 *   dangerQuiet o apagar que se repete em cada item de uma lista: texto
 *               com o peso dos vizinhos e só a lixeira vermelha; no hover,
 *               no aperto e no foco, todo vermelho, como o danger. Um
 *               "Apagar" vermelho em cada cartão do Histórico competia com o
 *               texto ditado (build-design/f5/apagar/alternativas.png); quem
 *               protege é o diálogo de confirmação, que segue vermelho.
 *   dangerFill vermelho cheio, para a confirmação de algo irreversível
 * Afunda de leve ao apertar. Desligado: os tons cheios viram uma superfície
 * rebaixada com o texto apagado, sem acento nem brilho (a meia opacidade
 * pesava diferente em cada tema: lavanda que sumia no claro, violeta quase
 * ativo no escuro; build-design/f5/botao/alternativas.png); os outros ficam a
 * meia opacidade. O texto continua em negrito: ligar não muda a largura.
 */
T.Button {
    id: control

    property string tone: "secondary"
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)
    readonly property bool filled: tone === "primary" || tone === "dangerFill"
    /// Cheio e desligado: superfície rebaixada, sem acento.
    readonly property bool inert: filled && !enabled
    /// O dangerQuiet acende (todo vermelho) quando a ação está por vir.
    readonly property bool armed: tone === "dangerQuiet" && (hovered || down || visualFocus)
    readonly property color foreground: {
        if (inert) return Brand.text3(dark)
        if (filled) return Brand.onAccent
        if (tone === "danger" || armed) return Brand.danger(dark)
        return Brand.text(dark)
    }
    readonly property color iconColor: tone === "dangerQuiet" ? Brand.danger(dark) : foreground

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)

    hoverEnabled: true
    padding: Math.round(Kirigami.Units.gridUnit * 0.45)
    leftPadding: Math.round(Kirigami.Units.gridUnit * (text === "" ? 0.5 : 0.85))
    rightPadding: leftPadding
    spacing: Math.round(Kirigami.Units.smallSpacing * 1.5)
    font.bold: control.filled
    icon.width: Kirigami.Units.iconSizes.small
    icon.height: Kirigami.Units.iconSizes.small
    opacity: enabled || filled ? 1 : 0.45
    scale: down ? 0.97 : 1

    Behavior on scale {
        NumberAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic }
    }
    Behavior on opacity {
        NumberAnimation { duration: Kirigami.Units.shortDuration }
    }

    contentItem: RowLayout {
        spacing: control.spacing
        Item { Layout.fillWidth: true }
        Kirigami.Icon {
            visible: control.icon.name !== ""
            Layout.alignment: Qt.AlignVCenter
            implicitWidth: control.icon.width
            implicitHeight: control.icon.height
            source: control.icon.name
            color: control.iconColor
            isMask: true
        }
        QQC2.Label {
            visible: control.text !== ""
            Layout.alignment: Qt.AlignVCenter
            text: control.text
            font: control.font
            color: control.foreground
            elide: Text.ElideRight
            textFormat: Text.PlainText
            // Acompanha a camada de estado, que entra em shortDuration.
            Behavior on color {
                ColorAnimation { duration: Kirigami.Units.shortDuration }
            }
        }
        Item { Layout.fillWidth: true }
    }

    background: Item {
        implicitWidth: Kirigami.Units.gridUnit * 2
        implicitHeight: Math.round(Kirigami.Units.gridUnit * 1.95)

        // Brilho colorido embaixo do botão principal, mais forte no hover.
        Kirigami.ShadowedRectangle {
            anchors.fill: parent
            visible: control.filled && !control.inert
            radius: Brand.radiusControl
            color: control.tone === "primary" ? Brand.accentFill(control.dark) : Brand.dangerFill(control.dark)
            shadow.size: control.hovered && control.enabled ? 18 : 10
            shadow.yOffset: 3
            shadow.color: control.tone === "primary" ? Brand.accentGlow(control.dark)
                                                     : Qt.alpha(Brand.dangerFill(control.dark), 0.35)
            Behavior on shadow.size {
                NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
            }
        }
        Rectangle {
            anchors.fill: parent
            radius: Brand.radiusControl
            visible: control.tone === "primary" && !control.inert
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: Brand.accentFill(control.dark) }
                GradientStop { position: 1; color: control.dark ? Brand.orchid : Brand.violet }
            }
        }
        // Superfície dos tons sem preenchimento, e a do cheio desligado (um
        // degrau abaixo do cartão, como o campo).
        Rectangle {
            anchors.fill: parent
            radius: Brand.radiusControl
            visible: !control.filled || control.inert
            color: control.inert ? Brand.inset(control.dark)
                 : control.tone === "secondary" ? Brand.raised(control.dark) : "transparent"
            border.width: control.tone === "secondary" ? 1 : 0
            border.color: Brand.borderStrong(control.dark)
        }
        // Camada de estado: clareia no hover e escurece ao apertar.
        Rectangle {
            anchors.fill: parent
            radius: Brand.radiusControl
            color: {
                if (control.filled) return control.down ? Qt.rgba(0, 0, 0, 0.14) : Qt.rgba(1, 1, 1, 0.12)
                if (control.tone === "danger" || control.tone === "dangerQuiet") return Brand.dangerSoft(control.dark)
                return control.down ? Brand.pressed(control.dark) : Brand.hover(control.dark)
            }
            opacity: (control.hovered || control.down) && control.enabled ? 1 : 0
            Behavior on opacity {
                NumberAnimation { duration: Kirigami.Units.shortDuration }
            }
        }
        // Fio de luz no topo do botão cheio: dá volume sem sombra pesada.
        Rectangle {
            visible: control.filled && !control.inert
            x: Brand.radiusControl
            width: parent.width - Brand.radiusControl * 2
            height: 1
            color: Qt.rgba(1, 1, 1, 0.28)
        }
        FocusRing {
            visible: control.visualFocus
            dark: control.dark
        }
    }

    Accessible.name: text
}
