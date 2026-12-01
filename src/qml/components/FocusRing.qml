import QtQuick
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Anel de foco de teclado: 2 px no acento, contorno visível também sobre o
 * gradiente (WCAG 2.4.7). Aparece só com foco vindo do teclado (`visualFocus`
 * de quem o usa), nunca depois de um clique.
 */
Rectangle {
    id: ring

    /// Positivo desenha para dentro do item; negativo, para fora.
    property real inset: -3
    property real baseRadius: Brand.radiusControl
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)

    anchors.fill: parent
    anchors.margins: inset
    radius: Math.max(0, baseRadius - inset)
    color: "transparent"
    border.width: 2
    border.color: Brand.accent(dark)
}
