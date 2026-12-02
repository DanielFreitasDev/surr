import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import "../components"
import "../components/Brand.js" as Brand

/*
 * Base de toda página: o cabeçalho (ícone no gradiente da página, título e uma
 * frase dizendo para que ela serve) e o conteúdo rolando por baixo, numa
 * coluna centralizada de largura máxima confortável de ler. O ícone e as cores
 * chegam da lista de páginas do Settings.qml, pelo Loader.
 *
 * O filho de um ScrollView se amarra a availableWidth, nunca à largura da
 * janela (ver gotcha-scrollview-availablewidth.md): a barra de rolagem desconta
 * dali.
 */
QQC2.ScrollView {
    id: page

    property string title: ""
    property string subtitle: ""
    property string iconName: ""
    property var hue: Brand.hue(0)
    readonly property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)
    readonly property Flickable flickable: contentItem as Flickable
    /// Quanto a página já rolou; o Settings.qml apaga a aurora conforme ela sobe.
    readonly property real scrollY: flickable ? flickable.contentY : 0
    /// O brilho atrás do ícone do cabeçalho: o centro, nas coordenadas da
    /// página e já com a rolagem, e o diâmetro (zero sem ícone). Quem o
    /// desenha é o Settings.qml, atrás da página e fora do recorte dela (o
    /// porquê está lá).
    readonly property point glowCenter: Qt.point(
        (flickable ? flickable.x - flickable.contentX : 0) + column.x + body.x + header.x
            + iconHolder.x + iconHolder.width / 2,
        (flickable ? flickable.y : 0) - scrollY + column.y + body.y + header.y
            + iconHolder.y + iconHolder.height / 2)
    readonly property real glowSize: iconName !== "" ? iconHolder.width * 2.4 : 0
    /// O item com o foco na janela (o anexo Window o acompanha).
    readonly property Item focusedItem: Window.activeFocusItem
    /// Animação contínua permitida: janela ativa, Plasma animando e alguém
    /// mexendo nela há pouco (o `ambient` do Settings.qml, que liga isto).
    property bool ambient: true
    default property alias content: body.data

    /*
     * Rola até o controle que recebeu o foco (Tab, setas, clique). A barra de
     * ações flutua por cima do fim da página: sem isto, o Tab levava o foco
     * para um controle escondido atrás dela. Item mais alto que a área visível
     * (a caixa que cresce) fica por conta dele mesmo — o GrowingTextArea segue
     * o cursor, e brigar com ele faria a página pular.
     */
    function revealFocus() {
        const item = focusedItem
        if (!item || !flickable) {
            return
        }
        let inside = false
        for (let p = item.parent; p; p = p.parent) {
            if (p === flickable.contentItem) {
                inside = true
                break
            }
        }
        if (!inside) {
            return
        }
        const top = Kirigami.Units.gridUnit
        const bottom = Kirigami.Units.gridUnit * 6
        const r = item.mapToItem(flickable.contentItem, 0, 0, item.width, item.height)
        if (r.height > flickable.height - top - bottom) {
            return
        }
        const maxY = Math.max(0, flickable.contentHeight - flickable.height)
        if (r.y - top < flickable.contentY) {
            flickable.contentY = Math.max(0, r.y - top)
        } else if (r.y + r.height + bottom > flickable.contentY + flickable.height) {
            flickable.contentY = Math.min(maxY, r.y + r.height + bottom - flickable.height)
        }
    }
    onFocusedItemChanged: Qt.callLater(revealFocus)

    contentWidth: availableWidth
    // A barra de rolagem é só sobreposição: ela passa sobre a margem direita
    // da coluna e nunca tira largura do conteúdo. O ScrollView do
    // org.kde.desktop desconta a barra do rightPadding quando ela aparece. Com
    // a barra que aparece e some, isso fechava um laço: o conteúdo transborda,
    // a barra aparece, o texto quebra mais estreito, a altura muda, a barra
    // some, e de novo. A janela travava em polish infinito. Medido no
    // contêiner do CI (fonte DejaVu Sans), na página Aplicativo; o
    // tst_componentes.qml prova a largura constante.
    leftPadding: 0
    rightPadding: 0
    bottomPadding: 0
    clip: true
    // Tamanho natural fixo: quem dá a largura é o Loader. Deixar o implícito
    // seguir o conteúdo, que segue availableWidth, fecha um laço de ligação no
    // ScrollView do org.kde.desktop (medido nos instantâneos).
    implicitWidth: Kirigami.Units.gridUnit * 24
    implicitHeight: Kirigami.Units.gridUnit * 20
    // A sombra dos cartões (ShadowedRectangle) não respeita o recorte da área
    // rolável e, rolada para fora, pintava por cima do rodapé (medido nos
    // instantâneos de 760×520, nos renderizadores RHI e software). Uma camada
    // própria corta tudo na borda da página.
    layer.enabled: true

    T.ScrollBar.vertical: ScrollBarThin {
        parent: page
        x: page.width - width - 2
        y: page.topPadding
        height: page.availableHeight
        dark: page.dark
    }

    ColumnLayout {
        id: column
        width: page.availableWidth
        spacing: 0

        ColumnLayout {
            id: body
            Layout.fillWidth: true
            Layout.maximumWidth: Kirigami.Units.gridUnit * Brand.contentMaxUnits
            Layout.alignment: Qt.AlignHCenter
            Layout.leftMargin: Math.round(Kirigami.Units.gridUnit * 1.6)
            Layout.rightMargin: Math.round(Kirigami.Units.gridUnit * 1.6)
            // A faixa de título da janela, logo acima, já dá o respiro.
            Layout.topMargin: Math.round(Kirigami.Units.gridUnit * 0.5)
            // Folga para a barra de ações flutuante, que passa por cima do fim
            // da página.
            Layout.bottomMargin: Kirigami.Units.gridUnit * 6
            spacing: Kirigami.Units.smallSpacing

            RowLayout {
                id: header
                Layout.fillWidth: true
                Layout.bottomMargin: Kirigami.Units.smallSpacing
                spacing: Math.round(Kirigami.Units.gridUnit * 0.9)

                Item {
                    id: iconHolder
                    Layout.alignment: Qt.AlignTop
                    visible: page.iconName !== ""
                    implicitWidth: Math.round(Kirigami.Units.gridUnit * 3)
                    implicitHeight: implicitWidth

                    Rectangle {
                        id: iconSquare
                        anchors.fill: parent
                        radius: Math.round(width * 0.3)
                        gradient: Gradient {
                            GradientStop { position: 0; color: page.hue[0] }
                            GradientStop { position: 1; color: page.hue[1] }
                        }
                        // Borda de luz de cima, por dentro (a de fora, branca
                        // translúcida, virava um anel acinzentado no escuro).
                        Sheen {
                            visible: true
                            radius: iconSquare.radius
                            fade: iconSquare.height / 2
                            light: Brand.markSheen
                        }
                        PageGlyph {
                            anchors.centerIn: parent
                            implicitWidth: Kirigami.Units.iconSizes.smallMedium
                            implicitHeight: Kirigami.Units.iconSizes.smallMedium
                            name: page.iconName
                            color: Brand.onAccent
                        }
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignVCenter
                    spacing: Kirigami.Units.smallSpacing

                    QQC2.Label {
                        Layout.fillWidth: true
                        text: page.title
                        color: Brand.text(page.dark)
                        font.pointSize: Kirigami.Theme.defaultFont.pointSize * Brand.typeTitle
                        font.bold: true
                        font.letterSpacing: -0.5
                        wrapMode: Text.Wrap
                        textFormat: Text.PlainText
                        Accessible.role: Accessible.Heading
                    }
                    QQC2.Label {
                        Layout.fillWidth: true
                        visible: text !== ""
                        text: Brand.typeset(page.subtitle)
                        color: Brand.text2(page.dark)
                        wrapMode: Text.Wrap
                        textFormat: Text.PlainText
                    }
                }
            }
        }
    }
}
