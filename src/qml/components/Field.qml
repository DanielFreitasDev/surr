import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Campo de texto de uma linha. Fundo um degrau abaixo do cartão, borda com
 * contraste de 3:1 (WCAG 1.4.11) e, com o foco, borda no acento e um halo
 * suave em volta — o campo ativo se acha de relance.
 *
 * Herda o QQC2.TextField do estilo (org.kde.desktop), trocando só o desenho:
 * de lá vêm o menu do botão direito (Recortar, Copiar, Colar), o texto de
 * dica e o "desfazer" desligado em campo de senha (QTBUG-103934). Um
 * T.TextField puro perdia os três — "cole a chave aqui" sem Colar no menu.
 */
QQC2.TextField {
    id: control

    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)
    /// Espaço reservado para um ícone à esquerda (busca) ou botões à direita.
    property real leadingSpace: 0
    property real trailingSpace: 0

    Layout.fillWidth: true

    padding: Math.round(Kirigami.Units.gridUnit * 0.45)
    leftPadding: Math.round(Kirigami.Units.gridUnit * 0.7) + leadingSpace
    rightPadding: Math.round(Kirigami.Units.gridUnit * 0.7) + trailingSpace
    hoverEnabled: true
    selectByMouse: true
    color: Brand.text(dark)
    selectionColor: Brand.accentFill(dark)
    selectedTextColor: Brand.onAccent
    placeholderTextColor: Brand.text3(dark)
    verticalAlignment: TextInput.AlignVCenter
    opacity: enabled ? 1 : 0.5

    background: Item {
        implicitWidth: Kirigami.Units.gridUnit * 10
        implicitHeight: Math.round(Kirigami.Units.gridUnit * 2.05)

        Rectangle {
            anchors.fill: parent
            anchors.margins: -3
            radius: Brand.radiusControl + 3
            color: "transparent"
            border.width: 3
            border.color: Brand.accentSoft(control.dark)
            opacity: control.activeFocus ? 1 : 0
            Behavior on opacity {
                NumberAnimation { duration: Kirigami.Units.shortDuration }
            }
        }
        Rectangle {
            anchors.fill: parent
            radius: Brand.radiusControl
            color: Brand.inset(control.dark)
            border.width: 1
            border.color: control.activeFocus ? Brand.accent(control.dark)
                        : control.hovered ? Brand.fieldBorderHover(control.dark)
                        : Brand.fieldBorder(control.dark)
            Behavior on border.color {
                ColorAnimation { duration: Kirigami.Units.shortDuration }
            }
        }
    }
}
