import QtQuick
import QtQuick.Shapes
import org.kde.kirigami as Kirigami
import "Brand.js" as Brand

/*
 * A marca: o microfone em branco, num quadrado arredondado com o gradiente
 * violeta do banner, borda de luz (de cima, por dentro: Sheen) e um brilho
 * atrás. Desde a 0.6 é também o ícone do aplicativo (data/icons/, gerado por
 * tools/design/icone.py, que redesenha o microfone na grade de cada tamanho).
 * Aqui ele vem da geometria original, na grade de 48, desenhado com Shapes
 * para não depender do ícone instalado no tema.
 */
Item {
    id: mark

    property real size: Math.round(Kirigami.Units.gridUnit * 2.2)
    property bool glow: true

    implicitWidth: size
    implicitHeight: size

    Glow {
        visible: mark.glow
        anchors.centerIn: parent
        width: mark.size * 2.4
        height: width
        tint: Brand.violet
        strength: 0.45
    }

    Rectangle {
        id: square
        anchors.fill: parent
        radius: Math.round(mark.size * 0.28)
        gradient: Gradient {
            GradientStop { position: 0; color: Brand.violetSoft }
            GradientStop { position: 1; color: Brand.violetDeep }
        }
        Sheen {
            visible: true
            radius: square.radius
            fade: square.height / 2
            light: Brand.markSheen
        }
    }

    // O microfone, nas coordenadas 48×48 do SVG do ícone, escalado.
    Shape {
        width: 48
        height: 48
        anchors.centerIn: parent
        scale: mark.size / 48 * 0.72
        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            fillColor: Brand.onAccent
            strokeColor: "transparent"
            PathSvg { path: "M18 12 A6 6 0 0 1 30 12 L30 22 A6 6 0 0 1 18 22 Z" }
        }
        ShapePath {
            fillColor: "transparent"
            strokeColor: Brand.onAccent
            strokeWidth: 3
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg { path: "M12 22 A12 12 0 0 0 36 22 M24 34 L24 41 M17 41 L31 41" }
        }
    }

    Accessible.ignored: true
}
