// Folha de ícones nos tamanhos em que aparecem: o do aplicativo (menu,
// gerenciador de tarefas, Alt+Tab, notificação) e os da bandeja, um por
// estado, sobre a cor de fundo do tema, como o Plasma os carrega (pelo tema de
// plataforma do KDE, que pinta o currentColor e as classes ColorScheme-*).
//
// Uso: tools/design/icones.sh <pasta> [--fonte DIR] [--escala 2], que monta o
// XDG isolado com os ícones da árvore e roda esta folha nos dois temas. Salva
// icones-tema-<claro|escuro>.png na pasta atual.
import QtQuick
import QtTest
import org.kde.kirigami as Kirigami

Item {
    id: root
    width: sheet.implicitWidth
    height: sheet.implicitHeight

    // Os tamanhos reais: 16 (menu em lista, notificação), 22 e 24 (bandeja,
    // conforme a altura do painel), 32 e 48 (gerenciador de tarefas, menu em
    // grade, Alt+Tab).
    readonly property var sizes: [16, 22, 24, 32, 48]
    readonly property var icons: [
        { name: "br.com.cepify.Surr", label: "app" },
        { name: "audio-input-microphone", label: "pronto" },
        { name: "media-record", label: "gravando" },
        { name: "view-refresh", label: "transcrevendo" },
        { name: "dialog-warning", label: "erro" }
    ]

    Rectangle {
        id: sheet
        // A cor da janela do esquema (a do painel e do menu no Breeze).
        color: Kirigami.Theme.backgroundColor
        implicitWidth: grid.implicitWidth + 24
        implicitHeight: grid.implicitHeight + 24

        Grid {
            id: grid
            x: 12
            y: 12
            columns: root.sizes.length
            columnSpacing: 16
            rowSpacing: 12
            verticalItemAlignment: Grid.AlignVCenter
            horizontalItemAlignment: Grid.AlignHCenter

            Repeater {
                model: root.icons.length * root.sizes.length
                delegate: Kirigami.Icon {
                    required property int index
                    readonly property int size: root.sizes[index % root.sizes.length]
                    source: root.icons[Math.floor(index / root.sizes.length)].name
                    width: size
                    height: size
                    // Sem animação de troca: a foto é do ícone assentado.
                    animated: false
                }
            }
        }
    }

    TestCase {
        name: "Icones"
        when: windowShown

        function test_folha() {
            wait(300)
            const c = sheet.color
            const dark = 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b < 0.5
            const target = root.Window.contentItem ? root.Window.contentItem : root
            grabImage(target).save("icones-tema-" + (dark ? "escuro" : "claro") + ".png")
        }
    }
}
