import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Cartão de escolha (o serviço de transcrição): ícone num quadrado com o
 * gradiente da opção, nome e uma frase. O escolhido ganha borda no acento,
 * fundo tingido e o selo de "marcado"; os outros sobem um pouco no hover.
 * Semântica de botão de opção para o leitor de tela.
 */
T.AbstractButton {
    id: control

    property string description
    property string iconName
    property var hue: Brand.hue(0)
    property bool selected: false
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)

    Layout.fillWidth: true
    hoverEnabled: true
    padding: Kirigami.Units.gridUnit * 0.8
    implicitWidth: Kirigami.Units.gridUnit * 9
    implicitHeight: implicitContentHeight + topPadding + bottomPadding

    contentItem: ColumnLayout {
        spacing: Kirigami.Units.smallSpacing

        RowLayout {
            Layout.fillWidth: true
            Rectangle {
                implicitWidth: Math.round(Kirigami.Units.gridUnit * 2.1)
                implicitHeight: implicitWidth
                radius: Brand.radiusControl
                gradient: Gradient {
                    GradientStop { position: 0; color: control.hue[0] }
                    GradientStop { position: 1; color: control.hue[1] }
                }
                Kirigami.Icon {
                    anchors.centerIn: parent
                    implicitWidth: Kirigami.Units.iconSizes.small
                    implicitHeight: Kirigami.Units.iconSizes.small
                    source: control.iconName
                    color: "#ffffff"
                    isMask: true
                }
            }
            Item { Layout.fillWidth: true }
            // Selo: anel vazio ou bolinha cheia com o visto.
            Rectangle {
                Layout.alignment: Qt.AlignTop
                implicitWidth: Math.round(Kirigami.Units.gridUnit * 1.05)
                implicitHeight: implicitWidth
                radius: width / 2
                color: control.selected ? Brand.accentFill(control.dark) : "transparent"
                border.width: control.selected ? 0 : 1.5
                border.color: Brand.borderStrong(control.dark)
                Kirigami.Icon {
                    anchors.centerIn: parent
                    visible: control.selected
                    implicitWidth: Math.round(parent.width * 0.7)
                    implicitHeight: implicitWidth
                    source: "object-select-symbolic"
                    color: "#ffffff"
                    isMask: true
                }
                scale: control.selected ? 1 : 0.9
                Behavior on scale {
                    NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutBack }
                }
            }
        }
        QQC2.Label {
            Layout.fillWidth: true
            Layout.topMargin: Kirigami.Units.smallSpacing
            text: control.text
            color: Brand.text(control.dark)
            font.bold: true
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
        }
        QQC2.Label {
            Layout.fillWidth: true
            text: control.description
            color: Brand.text2(control.dark)
            font.pointSize: Kirigami.Theme.smallFont.pointSize
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
        }
        // Cartões da mesma fileira têm a mesma altura: o texto fica no topo.
        Item { Layout.fillHeight: true }
    }

    background: Item {
        Kirigami.ShadowedRectangle {
            anchors.fill: parent
            radius: Brand.radiusCard
            color: control.selected ? Qt.tint(Brand.card(control.dark), Brand.accentSoft(control.dark))
                 : control.hovered ? Brand.cardHover(control.dark) : Brand.card(control.dark)
            border.width: control.selected ? 2 : 1
            border.color: control.selected ? Brand.accent(control.dark) : Brand.border(control.dark)
            shadow.size: control.hovered || control.selected ? 22 : 12
            shadow.yOffset: control.hovered ? 6 : 3
            shadow.color: control.selected ? Brand.accentGlow(control.dark) : Brand.shadow(control.dark)
            Behavior on shadow.size {
                NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
            }
            Behavior on color {
                ColorAnimation { duration: Kirigami.Units.longDuration }
            }
        }
        // Luz que segue o mouse dentro do cartão. Margem de 6 px: o recorte
        // é reto, e longe das bordas o brilho nunca encosta nos cantos
        // arredondados.
        Item {
            anchors.fill: parent
            anchors.margins: 6
            clip: true
            Glow {
                readonly property real size: Kirigami.Units.gridUnit * 9
                width: size
                height: size
                x: spotlight.point.position.x - 6 - size / 2
                y: spotlight.point.position.y - 6 - size / 2
                tint: control.hue[0]
                strength: control.dark ? 0.26 : 0.18
                opacity: spotlight.hovered ? 1 : 0
                Behavior on opacity {
                    NumberAnimation { duration: Kirigami.Units.longDuration }
                }
            }
        }
        FocusRing {
            visible: control.visualFocus
            baseRadius: Brand.radiusCard
            dark: control.dark
        }
    }
    HoverHandler {
        id: spotlight
    }
    transform: Translate {
        y: control.hovered && !control.selected ? -2 : 0
        Behavior on y {
            NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
        }
    }

    Accessible.role: Accessible.RadioButton
    Accessible.name: text
    Accessible.description: description
    Accessible.checkable: true
    Accessible.checked: selected
}
