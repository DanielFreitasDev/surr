import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtQuick.Shapes
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import "../components"
import "../components/Brand.js" as Brand
import "../capsules"

/*
 * Um estilo da galeria: a cápsula de verdade (o mesmo CapsuleView do daemon),
 * parada num quadro de gravação sobre um papel de parede. Com o mouse em
 * cima ela ganha vida com a voz simulada da página — as outras ficam paradas,
 * para dez cápsulas não animarem ao mesmo tempo à toa.
 *
 * O escolhido ganha borda no acento e o selo de marcado. Semântica de botão
 * de opção para o leitor de tela, como o ChoiceCard.
 */
T.AbstractButton {
    id: control

    property string styleId: "classica"
    property string description
    property string colorChoice
    property string themeChoice: "auto"
    property bool systemDark: true
    property bool selected: false
    property bool lightWallpaper: false
    /// Voz simulada da página (vale com o mouse em cima).
    property real level: 0.7
    property real seconds: 3.2
    /// A janela está ativa e animando (o `ambient` do Settings.qml).
    property bool ambient: true
    property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)
    readonly property bool lively: hovered && ambient

    Layout.fillWidth: true
    hoverEnabled: true
    padding: 0
    implicitWidth: Kirigami.Units.gridUnit * 11
    implicitHeight: preview.Layout.preferredHeight + info.implicitHeight + Math.round(Kirigami.Units.gridUnit * 1.3)

    contentItem: ColumnLayout {
        spacing: 0

        // ---- Mini palco ---------------------------------------------------
        Item {
            id: preview
            Layout.fillWidth: true
            Layout.preferredHeight: Math.round(Kirigami.Units.gridUnit * 5.4)

            Shape {
                id: wall
                anchors.fill: parent
                anchors.margins: control.selected ? 2 : 1
                preferredRendererType: Shape.CurveRenderer
                readonly property real r: Brand.radiusCard - (control.selected ? 2 : 1)
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: LinearGradient {
                        x1: 0
                        y1: 0
                        x2: wall.width
                        y2: wall.height
                        GradientStop { position: 0; color: control.lightWallpaper ? "#dfe6f3" : "#241b3a" }
                        GradientStop { position: 1; color: control.lightWallpaper ? "#f6efe7" : "#0f1d33" }
                    }
                    PathRectangle { width: wall.width; height: wall.height; topLeftRadius: wall.r; topRightRadius: wall.r }
                }
                ShapePath {
                    strokeColor: "transparent"
                    fillGradient: RadialGradient {
                        centerX: wall.width * 0.2
                        centerY: wall.height * 0.25
                        focalX: centerX
                        focalY: centerY
                        centerRadius: wall.height * 1.1
                        GradientStop { position: 0; color: Qt.alpha("#7c5cff", control.lightWallpaper ? 0.3 : 0.38) }
                        GradientStop { position: 1; color: Qt.alpha("#7c5cff", 0) }
                    }
                    PathRectangle { width: wall.width; height: wall.height; topLeftRadius: wall.r; topRightRadius: wall.r }
                }
            }

            CapsuleView {
                id: mini
                styleId: control.styleId
                colorChoice: control.colorChoice
                systemAccent: Kirigami.Theme.highlightColor
                themeChoice: control.themeChoice
                systemDark: control.systemDark
                state: 2
                level: control.lively ? control.level : 0.7
                seconds: control.lively ? control.seconds : 3.2
                live: control.lively

                // O tamanho do estilo na escala 1 (constante: medir o desenho
                // já encolhido faria a conta depender dela mesma).
                // (Não chame isto de "info": é o id da coluna de nome e frase,
                // e o id venceria a propriedade na busca de nomes.)
                readonly property CapsuleStyle drawn: styleItem as CapsuleStyle
                readonly property real designW: drawn ? (drawn.designWidth > 0 ? drawn.designWidth : drawn.implicitWidth) : 344
                readonly property real designH: drawn ? (drawn.designHeight > 0 ? drawn.designHeight : drawn.implicitHeight) : 60
                // A miniatura é a cápsula desenhada pequena, em pixels
                // inteiros (antes era a grande encolhida por uma escala
                // fracionária: barras de 3, 2, 2, 2 px e texto borrado).
                unit: Math.min(0.9, (preview.width - 16) / (designW + 36), (preview.height - 10) / (designH + 28))
                // A cápsula fica no pé da janela dela; o centro do desenho
                // (não o da janela) vai para o centro do mini palco.
                readonly property real drawnH: designH * unit
                width: canvasWidth
                height: canvasHeight
                x: Math.round(preview.width / 2 - canvasWidth / 2)
                y: Math.round(preview.height / 2 - (canvasHeight - edgeInset - drawnH / 2))
            }
        }

        // ---- Nome e frase ---------------------------------------------------
        ColumnLayout {
            id: info
            Layout.fillWidth: true
            Layout.margins: Math.round(Kirigami.Units.gridUnit * 0.65)
            spacing: Math.round(Kirigami.Units.smallSpacing / 2)

            RowLayout {
                Layout.fillWidth: true
                QQC2.Label {
                    Layout.fillWidth: true
                    text: control.text
                    color: Brand.text(control.dark)
                    font.bold: true
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                }
                // Selo: anel vazio ou bolinha cheia com o visto.
                Rectangle {
                    implicitWidth: Math.round(Kirigami.Units.gridUnit * 1.05)
                    implicitHeight: implicitWidth
                    radius: width / 2
                    color: control.selected ? Brand.accentFill(control.dark) : "transparent"
                    border.width: control.selected ? 0 : 1.5
                    border.color: Brand.borderStrong(control.dark)
                    scale: control.selected ? 1 : 0.9
                    Behavior on scale {
                        NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutBack }
                    }
                    Kirigami.Icon {
                        anchors.centerIn: parent
                        visible: control.selected
                        implicitWidth: Math.round(parent.width * 0.7)
                        implicitHeight: implicitWidth
                        source: "object-select-symbolic"
                        color: "#ffffff"
                        isMask: true
                    }
                }
            }
            QQC2.Label {
                Layout.fillWidth: true
                text: control.description
                color: Brand.text2(control.dark)
                font.pointSize: Kirigami.Theme.smallFont.pointSize
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
                textFormat: Text.PlainText
            }
        }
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
        Spotlight {
            anchors.fill: parent
            radius: Brand.radiusCard
            edge: control.selected ? 2 : 1.5
            tint: control.dark ? "#a48bff" : "#6246ea"
            strength: control.dark ? 0.16 : 0.1
            edgeStrength: control.dark ? 0.75 : 0.6
            pointX: pointer.point.position.x
            pointY: pointer.point.position.y
            active: pointer.hovered
        }
        FocusRing {
            visible: control.visualFocus
            baseRadius: Brand.radiusCard
            dark: control.dark
        }
    }
    HoverHandler {
        id: pointer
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
