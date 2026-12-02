import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Shapes
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * Uma bolinha de cor para escolher, com anel quando escolhida. `kind` muda o
 * desenho:
 *   "color"  — a cor, pura;
 *   "auto"   — a cor do estilo, com um brilho (é a "automática");
 *   "system" — a cor de destaque do Plasma, com o ícone de tela;
 *   "custom" — o círculo cromático com "+"; escolhida, mostra a cor.
 * Semântica de botão de opção para o leitor de tela; o nome vira dica.
 */
T.AbstractButton {
    id: control

    property color swatch: Brand.violet
    property string kind: "color"
    property bool selected: false
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)
    readonly property real size: Math.round(Kirigami.Units.gridUnit * 1.55)
    /// Ícone claro sobre cor escura, escuro sobre cor clara.
    readonly property color ink: Brand.isDark(swatch) ? Brand.onAccent : Brand.text(false)
    readonly property bool rainbow: kind === "custom" && !selected

    implicitWidth: size + 8
    implicitHeight: size + 8
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus

    contentItem: Item {
        // Anel de escolhida (e de foco pelo teclado).
        Rectangle {
            anchors.centerIn: parent
            width: control.size + 7
            height: width
            radius: width / 2
            color: "transparent"
            border.width: 2
            border.color: control.selected || control.visualFocus ? Brand.accent(control.dark)
                        : control.hovered ? Brand.borderStrong(control.dark) : "transparent"
            Behavior on border.color { ColorAnimation { duration: Kirigami.Units.shortDuration } }
        }

        Item {
            id: disc
            anchors.centerIn: parent
            width: control.size
            height: control.size
            scale: control.pressed ? 0.9 : (control.hovered ? 1.08 : 1)
            Behavior on scale { NumberAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutBack } }

            // A cor (ou o círculo cromático, no "personalizada" vazio).
            Shape {
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer
                visible: !control.rainbow
                ShapePath {
                    strokeColor: Brand.swatchRing(control.dark)
                    strokeWidth: 1
                    fillColor: control.swatch
                    PathRectangle { width: disc.width; height: disc.height; radius: disc.width / 2 }
                }
            }
            Shape {
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer
                visible: control.rainbow
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: ConicalGradient {
                        centerX: disc.width / 2
                        centerY: disc.height / 2
                        angle: 90
                        GradientStop { position: 0.0; color: Brand.rainbow[0] }
                        GradientStop { position: 0.17; color: Brand.rainbow[1] }
                        GradientStop { position: 0.33; color: Brand.rainbow[2] }
                        GradientStop { position: 0.5; color: Brand.rainbow[3] }
                        GradientStop { position: 0.67; color: Brand.rainbow[4] }
                        GradientStop { position: 0.83; color: Brand.rainbow[5] }
                        GradientStop { position: 1.0; color: Brand.rainbow[6] }
                    }
                    PathRectangle { width: disc.width; height: disc.height; radius: disc.width / 2 }
                }
            }
            // "Automática": um reflexo, como um brilho de estrela.
            Shape {
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer
                visible: control.kind === "auto"
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: disc.width * 0.34
                        centerY: disc.height * 0.3
                        focalX: centerX
                        focalY: centerY
                        centerRadius: disc.width * 0.6
                        GradientStop { position: 0; color: Brand.swatchGleam }
                        GradientStop { position: 1; color: Qt.alpha(Brand.swatchGleam, 0) }
                    }
                    PathRectangle { width: disc.width; height: disc.height; radius: disc.width / 2 }
                }
            }
            Kirigami.Icon {
                anchors.centerIn: parent
                visible: source !== ""
                implicitWidth: Math.round(disc.width * 0.55)
                implicitHeight: implicitWidth
                source: control.kind === "system" ? "monitor-symbolic"
                      : control.kind === "auto" ? "starred-symbolic"
                      : control.kind === "custom" ? (control.selected ? "document-edit-symbolic" : "list-add-symbolic")
                      : ""
                color: control.rainbow ? Brand.onAccent : control.ink
                isMask: true
            }
        }
    }

    QQC2.ToolTip.visible: hovered && text !== ""
    QQC2.ToolTip.text: text
    QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay

    Accessible.role: Accessible.RadioButton
    Accessible.name: text
    Accessible.checkable: true
    Accessible.checked: selected
}
