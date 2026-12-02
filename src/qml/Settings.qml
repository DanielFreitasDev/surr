import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Effects
import QtQuick.Layouts
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import "components"
import "pages"
import "components/Brand.js" as Brand

/*
 * Configurações. Roda no processo `--settings`, que não liga o layer-shell:
 * é uma janela normal, com barra de tarefas — mas sem a moldura do sistema
 * (Qt::FramelessWindowHint, no SettingsWindow). A barra de título do Breeze
 * destoava do visual (pedido do Daniel em 2026-12-01: "uma barra meio feia");
 * no lugar dela, a faixa de cima arrasta a janela, o clique duplo maximiza,
 * os botões de janela ficam no canto e as bordas redimensionam. Cantos
 * arredondados e sombra (do KWin, pelo KWindowShadow) completam a moldura.
 *
 * Visual próprio (desde o redesenho "aurora"): a identidade do banner do
 * README — violeta → turquesa, brilhos difusos, a grade fina —, com paleta
 * clara e escura que segue o tema do sistema (components/Brand.js). Barra
 * lateral com grupos e um indicador que desliza; cada página com o seu par de
 * cores; ações num cartão flutuante no rodapé.
 *
 * O modelo de rascunho é o de sempre: nada vai para o disco antes do Aplicar
 * ou do OK. Histórico e Arquivo agem na hora; chaves de API têm botão próprio.
 */
Item {
    id: root

    Kirigami.Theme.colorSet: Kirigami.Theme.Window
    Kirigami.Theme.inherit: false

    /// Índice da página aberta; a ferramenta de instantâneos o muda por fora.
    property int currentPage: 0
    readonly property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)
    // Fundo animado só com a janela em foco, as animações do Plasma ligadas
    // (no "instantâneo", o Kirigami dá 1 ms à duração longa) e alguém usando a
    // janela: animação contínua redesenha a janela a 60 fps, e isso não se paga
    // com ela parada. Mexer o mouse, trocar de página ou voltar à janela
    // acorda; 40 s sem nada, tudo assenta.
    property bool lively: true
    readonly property bool ambient: Window.active && Kirigami.Units.longDuration > 1 && lively
    function wake() {
        lively = true
        restTimer.restart()
    }
    Timer {
        id: restTimer
        interval: 40000
        running: true
        onTriggered: root.lively = false
    }
    HoverHandler {
        onPointChanged: root.wake()
    }

    // Modalidade de entrada, como o :focus-visible da web: o anel de foco da
    // barra lateral só acende se a última coisa foi o teclado (Tab sobe até
    // aqui porque ninguém o aceita; as setas, a lista registra). O foco que a
    // lista recebe ao abrir a janela, ou depois de um clique, fica sem anel.
    property bool keyboardInput: false
    Keys.onPressed: (event) => {
        keyboardInput = true
        event.accepted = false
    }
    PointHandler {
        onActiveChanged: if (active) root.keyboardInput = false
    }
    readonly property var currentHue: Brand.hue(currentPage)
    /// Ligada pelo C++ (SettingsWindow) quando o KWin oferece o desfoque atrás
    /// da janela: a barra lateral fica translúcida, com o papel de parede
    /// desfocado por trás. Sem o efeito (desligado, X11, instantâneos), opaca.
    property bool translucentSidebar: false
    /// A largura da região que o C++ pede para o compositor desfocar.
    readonly property int sidebarWidth: sidebarPane.width
    // Sem GPU (renderizador por software dos instantâneos) não há desfoque de
    // conteúdo: a barra de ações fica quase opaca para o texto seguir legível.
    readonly property bool softwareRendering: GraphicsInfo.api === GraphicsInfo.Software
    readonly property bool maximized: Window.visibility === Window.Maximized
                                      || Window.visibility === Window.FullScreen
    /// Raio dos cantos da janela; o C++ desenha a sombra e o desfoque com o
    /// mesmo valor. Maximizada, a janela encosta nas bordas: canto reto.
    readonly property int windowRadius: maximized ? 0 : 12

    readonly property var pages: [
        { key: "transcricao", title: "Transcrição", icon: "audio-input-microphone-symbolic", source: "pages/PageTranscription.qml", group: "Captura" },
        { key: "modelos", title: "Modelos locais", icon: "drive-harddisk-symbolic", source: "pages/PageModels.qml", group: "Captura" },
        { key: "ditado", title: "Ditado", icon: "input-keyboard-symbolic", source: "pages/PageDictation.qml", group: "Captura" },
        { key: "capsula", title: "Cápsula", icon: "media-record-symbolic", source: "pages/PageCapsule.qml", group: "Captura" },
        { key: "vocabulario", title: "Vocabulário", icon: "accessories-dictionary-symbolic", source: "pages/PageVocabulary.qml", group: "Texto" },
        { key: "pos", title: "Pós-processamento", icon: "tools-wizard-symbolic", source: "pages/PagePostProcess.qml", group: "Texto" },
        { key: "historico", title: "Histórico", icon: "view-history-symbolic", source: "pages/PageHistory.qml", group: "Biblioteca" },
        { key: "arquivo", title: "Arquivo", icon: "document-open-symbolic", source: "pages/PageFile.qml", group: "Biblioteca" },
        { key: "audio", title: "Áudio", icon: "audio-volume-high-symbolic", source: "pages/PageAudio.qml", group: "Sistema" },
        { key: "colagem", title: "Colagem", icon: "edit-paste-symbolic", source: "pages/PagePaste.qml", group: "Sistema" },
        { key: "aplicativo", title: "Aplicativo", icon: "configure-symbolic", source: "pages/PageApp.qml", group: "Sistema" }
    ]

    function startsGroup(index: int): bool {
        return index === 0 || pages[index - 1].group !== pages[index].group
    }

    // Carrega só a página aberta: a do Histórico, por exemplo, abre o banco;
    // não há por que fazer isso ao abrir a janela em outra. O ícone e as cores
    // entram como propriedades iniciais, antes de a página se desenhar.
    function loadPage() {
        const entry = pages[currentPage]
        pageLoader.setSource(entry.source, { iconName: entry.icon, hue: Brand.hue(currentPage) })
        pageEnter.restart()
    }

    onCurrentPageChanged: {
        loadPage()
        wake()
    }

    Component.onCompleted: {
        let start = 0
        if (typeof initialPage === "string" && initialPage !== "") {
            for (let i = 0; i < pages.length; ++i) {
                if (pages[i].key === initialPage) start = i
            }
        }
        if (start !== currentPage) {
            currentPage = start // onCurrentPageChanged carrega
        } else {
            loadPage()
        }
        sidebar.focusQuietly()
        backend.refreshShortcut()
    }

    // O atalho pode ter mudado nas Configurações do Plasma enquanto a janela
    // estava atrás: relê ao voltar o foco.
    Window.onActiveChanged: {
        if (Window.active) {
            backend.refreshShortcut()
            wake()
        }
    }

    // Tudo o que se vê mora aqui. Com GPU, o conjunto é recortado com os cantos
    // arredondados da janela (a máscara abaixo); no software dos instantâneos,
    // fica reto — melhor que sumir, que é o que um efeito sem GPU faria.
    Item {
        id: frame
        anchors.fill: parent
        layer.enabled: !root.softwareRendering && root.windowRadius > 0
        layer.effect: MultiEffect {
            maskEnabled: true
            maskSource: windowMask
            maskThresholdMin: 0.5
            maskSpreadAtMin: 1.0
        }

        // A janela tem fundo transparente (para o desfoque da barra lateral): cada
        // área pinta o próprio fundo, e nenhuma fica sem pintar.
        Rectangle {
            anchors.left: sidebarPane.right
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            color: Brand.windowBg(root.dark)
        }

        // ---- Barra lateral ---------------------------------------------------
        Rectangle {
            id: sidebarPane
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            width: Kirigami.Units.gridUnit * 14
            // Translúcida o bastante para o papel de parede desfocado aparecer, e
            // opaca o bastante para o texto manter o contraste sobre qualquer um.
            color: root.translucentSidebar ? Qt.alpha(Brand.sidebarBg(root.dark), root.dark ? 0.74 : 0.70)
                                           : Brand.sidebarBg(root.dark)

            Rectangle {
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: 1
                color: Brand.border(root.dark)
            }

            // O topo da barra lateral, com a marca, também move a janela.
            WindowDragArea {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                height: brandHeader.y + brandHeader.height + Kirigami.Units.largeSpacing
                z: 1
            }

            ColumnLayout {
                id: sidebarColumn
                anchors.fill: parent
                anchors.rightMargin: 1
                spacing: 0

                // Marca
                RowLayout {
                    id: brandHeader
                    Layout.fillWidth: true
                    Layout.margins: Kirigami.Units.gridUnit
                    Layout.bottomMargin: Kirigami.Units.largeSpacing
                    spacing: Math.round(Kirigami.Units.gridUnit * 0.65)

                    BrandMark {}
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        QQC2.Label {
                            text: "surr"
                            color: Brand.text(root.dark)
                            font.pointSize: Kirigami.Theme.defaultFont.pointSize * Brand.typeDisplay
                            font.bold: true
                            font.letterSpacing: Brand.displayLetterSpacing
                            Accessible.name: "Surr"
                        }
                        QQC2.Label {
                            Layout.fillWidth: true
                            text: "Configurações · " + backend.version
                            color: Brand.text2(root.dark)
                            font.pointSize: Kirigami.Theme.smallFont.pointSize
                            elide: Text.ElideRight
                        }
                    }
                }

                ListView {
                    id: sidebar
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.leftMargin: Kirigami.Units.largeSpacing
                    Layout.rightMargin: Kirigami.Units.largeSpacing
                    clip: true
                    model: root.pages
                    currentIndex: root.currentPage
                    keyNavigationEnabled: true
                    activeFocusOnTab: true
                    highlightFollowsCurrentItem: false
                    boundsBehavior: Flickable.StopAtBounds
                    onCurrentIndexChanged: {
                        root.currentPage = currentIndex
                        // Sem o highlight seguindo o item, a lista não rola sozinha
                        // até ele (janela baixa, navegação pelas setas).
                        positionViewAtIndex(currentIndex, ListView.Contain)
                    }
                    Accessible.role: Accessible.List
                    Accessible.name: "Seções das configurações"

                    T.ScrollBar.vertical: ScrollBarThin {
                        dark: root.dark
                    }

                    // As setas a lista consome (não chegam à raiz): registra aqui.
                    property bool keyboardActive: false
                    function focusQuietly() {
                        forceActiveFocus()
                        keyboardActive = false
                    }
                    Keys.onPressed: (event) => {
                        keyboardActive = true
                        event.accepted = false
                    }

                    // Medidas para as 11 páginas e o cartão do atalho caberem
                    // juntos na janela padrão (980 × 700); com 2.05 e 1.9, a
                    // página Cápsula da 0.4 escondia o cartão.
                    readonly property real groupHeaderHeight: Math.round(Kirigami.Units.gridUnit * 1.65)
                    readonly property real itemHeight: Math.round(Kirigami.Units.gridUnit * 1.95)

                    // O indicador da página aberta: uma pílula tingida que desliza
                    // de um item para o outro, com um traço no gradiente da página.
                    highlight: Item {
                        readonly property Item target: sidebar.currentItem
                        width: sidebar.width
                        height: sidebar.itemHeight
                        y: target ? target.y + (root.startsGroup(sidebar.currentIndex) ? sidebar.groupHeaderHeight : 0) : 0
                        Behavior on y {
                            NumberAnimation { duration: Kirigami.Units.longDuration; easing.type: Easing.OutCubic }
                        }

                        Rectangle {
                            anchors.fill: parent
                            radius: Brand.radiusControl
                            color: Brand.accentSoft(root.dark)
                            border.width: root.dark ? 1 : 0
                            border.color: Qt.alpha(Brand.accent(root.dark), 0.18)
                        }
                        Rectangle {
                            x: 0
                            anchors.verticalCenter: parent.verticalCenter
                            width: 3
                            height: parent.height * 0.5
                            radius: 1.5
                            gradient: Gradient {
                                GradientStop { position: 0; color: root.currentHue[0] }
                                GradientStop { position: 1; color: root.currentHue[1] }
                            }
                        }
                    }

                    delegate: Item {
                        id: entry
                        required property var modelData
                        required property int index
                        readonly property bool current: ListView.isCurrentItem
                        readonly property bool groupStart: root.startsGroup(index)

                        width: ListView.view.width
                        height: (groupStart ? sidebar.groupHeaderHeight : 0) + sidebar.itemHeight + 2

                        QQC2.Label {
                            visible: entry.groupStart
                            x: Kirigami.Units.largeSpacing
                            y: sidebar.groupHeaderHeight - height - Kirigami.Units.smallSpacing
                            text: entry.modelData.group.toUpperCase()
                            color: Brand.text3(root.dark)
                            font.pointSize: Kirigami.Theme.smallFont.pointSize * Brand.typeOverline
                            font.bold: true
                            font.letterSpacing: 1.1
                        }

                        T.AbstractButton {
                            id: navButton
                            y: entry.groupStart ? sidebar.groupHeaderHeight : 0
                            width: parent.width
                            height: sidebar.itemHeight
                            hoverEnabled: true
                            focusPolicy: Qt.NoFocus
                            text: entry.modelData.title
                            onClicked: {
                                // Foco primeiro: o número digitado sem Enter só é
                                // confirmado quando o campo perde o foco, e a
                                // página dele some ao trocar o índice.
                                sidebar.focusQuietly()
                                sidebar.currentIndex = entry.index
                            }

                            background: Rectangle {
                                radius: Brand.radiusControl
                                color: navButton.down ? Brand.pressed(root.dark) : Brand.hover(root.dark)
                                opacity: (navButton.hovered || navButton.down) && !entry.current ? 1 : 0
                                Behavior on opacity {
                                    NumberAnimation { duration: Kirigami.Units.shortDuration }
                                }
                            }
                            contentItem: RowLayout {
                                spacing: Math.round(Kirigami.Units.gridUnit * 0.6)
                                PageGlyph {
                                    Layout.leftMargin: Math.round(Kirigami.Units.gridUnit * 0.65)
                                    implicitWidth: Kirigami.Units.iconSizes.small
                                    implicitHeight: Kirigami.Units.iconSizes.small
                                    name: entry.modelData.icon
                                    color: entry.current ? Brand.accent(root.dark) : Brand.text2(root.dark)
                                    Behavior on color {
                                        ColorAnimation { duration: Kirigami.Units.longDuration }
                                    }
                                }
                                QQC2.Label {
                                    Layout.fillWidth: true
                                    text: entry.modelData.title
                                    color: entry.current || navButton.hovered ? Brand.text(root.dark) : Brand.text2(root.dark)
                                    font.bold: entry.current
                                    elide: Text.ElideRight
                                }
                            }
                            Accessible.name: entry.modelData.title
                        }

                        FocusRing {
                            x: navButton.x
                            y: navButton.y
                            width: navButton.width
                            height: navButton.height
                            anchors.fill: undefined
                            inset: 0
                            visible: entry.current && sidebar.activeFocus && (sidebar.keyboardActive || root.keyboardInput)
                            dark: root.dark
                        }
                    }
                }

                // O atalho de verdade, como o sistema registrou, no espírito da
                // tecla "Pause" do banner. Só aparece quando o daemon responde.
                Kirigami.ShadowedRectangle {
                    id: shortcutCard
                    Layout.fillWidth: true
                    Layout.margins: Kirigami.Units.largeSpacing
                    // Em janela baixa, a lista de páginas tem prioridade: o
                    // cartão só aparece se a lista inteira couber acima dele.
                    // Conta feita com a altura de verdade da lista, não com um
                    // número fixo: com a página Cápsula (0.4), o limite de 34
                    // gridUnits deixava "Aplicativo" cortado na janela de
                    // 700 px (capturas do README).
                    readonly property real roomForList: sidebarColumn.height - brandHeader.height
                        - Kirigami.Units.gridUnit - Kirigami.Units.largeSpacing
                        - implicitHeight - Kirigami.Units.largeSpacing * 2
                    visible: backend.shortcutText !== "" && root.height >= Kirigami.Units.gridUnit * 34
                             && roomForList >= sidebar.contentHeight
                    implicitHeight: shortcutColumn.implicitHeight + Kirigami.Units.largeSpacing * 2
                    radius: Brand.radiusCard
                    color: Brand.card(root.dark)
                    border.width: 1
                    border.color: Brand.border(root.dark)
                    // Degrau "card" da escala de elevação, como os cartões das páginas.
                    shadow.size: Brand.shadowShape("card", "contact")[1]
                    shadow.yOffset: Brand.shadowShape("card", "contact")[0]
                    shadow.color: Brand.shadowTint("card", "contact", root.dark)

                    ShadowLayer {
                        level: "card"
                        dark: root.dark
                        surfaceRadius: shortcutCard.radius
                    }
                    Sheen {
                        dark: root.dark
                        radius: shortcutCard.radius
                    }

                    ColumnLayout {
                        id: shortcutColumn
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.margins: Kirigami.Units.largeSpacing
                        spacing: Kirigami.Units.smallSpacing

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: Kirigami.Units.smallSpacing
                            KeyCombo {
                                shortcut: backend.shortcutText
                                dark: root.dark
                            }
                            Item { Layout.fillWidth: true }
                            Waveform {
                                running: root.ambient
                            }
                        }
                        QQC2.Label {
                            Layout.fillWidth: true
                            text: {
                                const mode = backend.v("Shortcut/mode", backend.revision)
                                if (mode === "toggle") return "aperte para começar e parar"
                                if (mode === "hybrid") return "toque trava · segure grava"
                                return "segure para falar"
                            }
                            color: Brand.text2(root.dark)
                            font.pointSize: Kirigami.Theme.smallFont.pointSize
                            wrapMode: Text.Wrap
                        }
                    }
                }
            }
        }

        // ---- Página ----------------------------------------------------------
        Item {
            id: contentArea
            anchors.left: sidebarPane.right
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.bottom: parent.bottom

            Aurora {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                height: Kirigami.Units.gridUnit * 22
                hue: root.currentHue
                dark: root.dark
                animated: root.ambient
                // Apaga conforme a página sobe: o brilho é do cabeçalho, não do
                // formulário.
                readonly property real scrolled: {
                    const page = pageLoader.item as SurrPage
                    return page ? page.scrollY : 0
                }
                opacity: 1 - Math.min(1, scrolled / (Kirigami.Units.gridUnit * 14)) * 0.8
            }

            // O brilho atrás do ícone do cabeçalho da página. Dentro dela, o
            // círculo era cortado pela borda de cima (logo abaixo da faixa de
            // título) e pela da esquerda: uma reta no meio do fundo, que
            // continua por trás das duas (revisão "olho fresco" da 0.6; degrau
            // de 13 níveis no escuro). Aqui, atrás da página e fora do recorte
            // dela, ele se apaga inteiro. Acompanha a entrada da página e a
            // rolagem, e some logo que o cabeçalho começa a subir, para não
            // sobrar sobre a faixa de título; à esquerda, para na barra lateral.
            Item {
                anchors.fill: parent
                clip: true
                Glow {
                    readonly property SurrPage page: pageLoader.item as SurrPage
                    visible: page !== null && page.glowSize > 0
                    width: page ? page.glowSize : 0
                    height: width
                    x: pageLoader.x + (page ? page.glowCenter.x : 0) - width / 2
                    y: pageLoader.y + pageShift.y + (page ? page.glowCenter.y : 0) - height / 2
                    opacity: pageLoader.opacity
                             * (1 - Math.min(1, (page ? page.scrollY : 0) / (Kirigami.Units.gridUnit * 2)))
                    tint: root.currentHue[1]
                    strength: root.dark ? 0.5 : 0.32
                }
            }

            // Faixa de título: arrasta a janela, clique duplo maximiza, e os
            // botões de janela ficam no canto. A página começa embaixo dela,
            // então nada rola por trás dos botões.
            Item {
                id: titleStrip
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                height: Math.round(Kirigami.Units.gridUnit * 2.4)
                z: 2

                WindowDragArea {
                    anchors.fill: parent
                }
                Row {
                    anchors.right: parent.right
                    anchors.rightMargin: Kirigami.Units.largeSpacing
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Kirigami.Units.smallSpacing
                    WindowButton {
                        kind: "minimize"
                        tip: "Minimizar"
                        dark: root.dark
                        onClicked: root.Window.window.showMinimized()
                    }
                    WindowButton {
                        kind: root.maximized ? "restore" : "maximize"
                        tip: root.maximized ? "Restaurar" : "Maximizar"
                        dark: root.dark
                        onClicked: root.maximized ? root.Window.window.showNormal() : root.Window.window.showMaximized()
                    }
                    WindowButton {
                        kind: "close"
                        tip: "Fechar (como Cancelar: nada é aplicado)"
                        dark: root.dark
                        onClicked: root.Window.window.close()
                    }
                }
            }

            Loader {
                id: pageLoader
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: titleStrip.bottom
                anchors.bottom: parent.bottom
                // O conteúdo da página nunca desenha fora da área dela.
                clip: true
                transform: Translate { id: pageShift }
            }
            // A página anima (a prévia viva da Cápsula) só quando a janela
            // anima: ativa, com o Plasma animando e com alguém mexendo.
            Binding {
                target: pageLoader.item
                property: "ambient"
                value: root.ambient
                when: pageLoader.item !== null
            }

            // Entrada da página: aparece e sobe alguns pixels.
            ParallelAnimation {
                id: pageEnter
                NumberAnimation {
                    target: pageLoader
                    property: "opacity"
                    from: 0
                    to: 1
                    duration: Kirigami.Units.longDuration * 1.5
                    easing.type: Easing.OutCubic
                }
                NumberAnimation {
                    target: pageShift
                    property: "y"
                    from: Kirigami.Units.gridUnit * 0.7
                    to: 0
                    duration: Kirigami.Units.longDuration * 2
                    easing.type: Easing.OutQuint
                }
            }

            // O fim da página se dissolve no fundo antes de passar por baixo da
            // barra de ações.
            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: actionBar.height + Kirigami.Units.gridUnit * 2.5
                gradient: Gradient {
                    GradientStop { position: 0; color: Qt.alpha(Brand.windowBg(root.dark), 0) }
                    GradientStop { position: 0.55; color: Qt.alpha(Brand.windowBg(root.dark), 0.85) }
                    GradientStop { position: 1; color: Brand.windowBg(root.dark) }
                }
            }

            // Vidro: o pedaço da página que passa por baixo da barra de ações,
            // desfocado (só com GPU; no software o MultiEffect não desenha nada e
            // a barra fica quase opaca).
            ShaderEffectSource {
                id: barBackdrop
                visible: false
                sourceItem: pageLoader
                // Nas coordenadas da página, que começa abaixo da faixa de título.
                sourceRect: Qt.rect(actionBar.x - pageLoader.x, actionBar.y - pageLoader.y, actionBar.width, actionBar.height)
                live: !root.softwareRendering
            }
            Rectangle {
                id: barMask
                visible: false
                width: actionBar.width
                height: actionBar.height
                radius: actionBar.radius
                layer.enabled: true
            }
            MultiEffect {
                visible: !root.softwareRendering
                x: actionBar.x
                y: actionBar.y
                width: actionBar.width
                height: actionBar.height
                source: barBackdrop
                autoPaddingEnabled: false
                blurEnabled: true
                blur: 1.0
                blurMax: 40
                maskEnabled: true
                maskSource: barMask
            }

            Toast {
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: actionBar.top
                anchors.bottomMargin: Kirigami.Units.largeSpacing
                maximumWidth: parent.width - Kirigami.Units.gridUnit * 3
                text: backend.statusMessage
                dark: root.dark
                onDismissed: backend.showStatus("")
            }

            /*
             * OK | Aplicar | Cancelar, na ordem do estilo da plataforma (medida
             * com um QDialogButtonBox(Ok|Apply|Cancel): o Breeze põe OK, Aplicar,
             * Cancelar da esquerda para a direita).
             *
             * Nada destas páginas vai para o disco antes do Aplicar ou do OK, então
             * Cancelar (e o X da janela) só precisa fechar.
             */
            Kirigami.ShadowedRectangle {
                id: actionBar
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.leftMargin: Kirigami.Units.gridUnit
                anchors.rightMargin: Kirigami.Units.gridUnit
                anchors.bottomMargin: Kirigami.Units.largeSpacing * 1.5
                implicitHeight: barRow.implicitHeight + Kirigami.Units.largeSpacing * 2
                radius: Brand.radiusCard + 2
                // Vidro quase opaco no claro: a 0,68, o palco escuro da galeria
                // passava por baixo e a barra ficava cinza e manchada (fundo de
                // 183 a 242 de luminância, 60 níveis de variação, na página
                // Cápsula a 980×700; revisão "olho fresco" da 0.6). A 0,92, de
                // 237 a 252. No escuro, o que passa por baixo é escuro também.
                color: Qt.alpha(Brand.raised(root.dark), root.softwareRendering ? 0.95 : (root.dark ? 0.72 : 0.92))
                border.width: 1
                border.color: backend.dirty ? Qt.alpha(Brand.accent(root.dark), 0.45) : Brand.border(root.dark)
                // Degrau "floating" da escala de elevação: a barra flutua sobre
                // a página que rola por baixo dela.
                shadow.size: Brand.shadowShape("floating", "contact")[1]
                shadow.yOffset: Brand.shadowShape("floating", "contact")[0]
                shadow.color: Brand.shadowTint("floating", "contact", root.dark)

                ShadowLayer {
                    level: "floating"
                    dark: root.dark
                    surfaceRadius: actionBar.radius
                }
                Sheen {
                    dark: root.dark
                    radius: actionBar.radius
                }

                Behavior on border.color {
                    ColorAnimation { duration: Kirigami.Units.longDuration }
                }

                // Ao surgir a primeira alteração, a barra "acena" uma vez: o
                // Aplicar acabou de acender.
                Connections {
                    target: backend
                    function onDirtyChanged() {
                        if (backend.dirty) nudge.restart()
                    }
                }
                SequentialAnimation {
                    id: nudge
                    NumberAnimation { target: actionBar; property: "scale"; to: 1.015; duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic }
                    NumberAnimation { target: actionBar; property: "scale"; to: 1; duration: Kirigami.Units.longDuration; easing.type: Easing.OutBack }
                }

                RowLayout {
                    id: barRow
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.leftMargin: Kirigami.Units.gridUnit
                    anchors.rightMargin: Kirigami.Units.largeSpacing
                    spacing: Kirigami.Units.smallSpacing

                    Rectangle {
                        id: dirtyDot
                        implicitWidth: 8
                        implicitHeight: 8
                        radius: 4
                        color: backend.dirty ? Brand.accent(root.dark) : Brand.success(root.dark)
                        Behavior on color {
                            ColorAnimation { duration: Kirigami.Units.longDuration }
                        }
                        SequentialAnimation on opacity {
                            running: backend.dirty && Kirigami.Units.longDuration > 1
                            loops: Animation.Infinite
                            onRunningChanged: if (!running) dirtyDot.opacity = 1
                            NumberAnimation { to: 0.35; duration: 700; easing.type: Easing.InOutSine }
                            NumberAnimation { to: 1; duration: 700; easing.type: Easing.InOutSine }
                        }
                    }
                    QQC2.Label {
                        Layout.fillWidth: true
                        Layout.leftMargin: Kirigami.Units.smallSpacing
                        text: backend.dirty ? "Alterações não aplicadas" : "Nada a aplicar"
                        color: backend.dirty ? Brand.text(root.dark) : Brand.text2(root.dark)
                        font.pointSize: Kirigami.Theme.smallFont.pointSize
                        elide: Text.ElideRight
                    }
                    ActionButton {
                        text: "OK"
                        icon.name: "dialog-ok-symbolic"
                        tone: "primary"
                        dark: root.dark
                        // applyAndClose, não apply + Qt.quit: sair na mesma linha
                        // descarta o aviso ao daemon antes de ele ir para o socket.
                        onClicked: backend.applyAndClose()
                    }
                    ActionButton {
                        text: "Aplicar"
                        icon.name: "dialog-ok-apply"
                        tone: "secondary"
                        dark: root.dark
                        // Acende só quando o rascunho difere do gravado, e apaga
                        // sozinho se o valor voltar ao que era.
                        enabled: backend.dirty
                        onClicked: backend.apply()
                    }
                    ActionButton {
                        text: "Cancelar"
                        icon.name: "dialog-cancel-symbolic"
                        tone: "ghost"
                        dark: root.dark
                        onClicked: Qt.quit()
                    }
                }
            }
        }
    }

    Rectangle {
        id: windowMask
        anchors.fill: parent
        visible: false
        layer.enabled: true
        radius: root.windowRadius
        antialiasing: true
        // cor fixa: máscara, só o alfa conta
        color: "black"
    }

    // As bordas que redimensionam: por cima de tudo, fora do recorte.
    WindowResizeFrame {
        anchors.fill: parent
        visible: !root.maximized
    }
}
