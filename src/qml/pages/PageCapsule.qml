import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import "../components"
import "../components/Brand.js" as Brand
import "../capsules/Styles.js" as Styles
import "../capsules/CapsuleTokens.js" as CapsuleTokens

/*
 * A cápsula do jeito do usuário: estilo, cor, tema, tamanho e lugar.
 *
 * No alto, um palco com a cápsula de verdade (o mesmo CapsuleView do daemon)
 * passando pelas fases com uma voz simulada; os chips embaixo dele fixam uma
 * fase para olhar com calma. A galeria mostra cada estilo parado, com a cor
 * escolhida; com o mouse em cima, ele ganha vida. "Ver na tela" mostra a
 * cápsula de verdade, na borda da tela, com o rascunho — sem precisar Aplicar.
 *
 * Tudo aqui é rascunho (backend.setV): só o Aplicar/OK grava, como no resto da
 * janela.
 */
SurrPage {
    id: page
    title: "Cápsula"
    subtitle: "O aviso que aparece na tela enquanto você dita. Escolha o estilo, a cor, o tema, o tamanho e o lugar."

    readonly property string styleId: backend.v("Capsule/style", backend.revision)
    readonly property string colorChoice: backend.v("Capsule/color", backend.revision)
    readonly property string sizeId: backend.v("Capsule/size", backend.revision)
    readonly property string placement: backend.v("Capsule/position", backend.revision)
    /// "auto" (segue o Plasma, como esta janela), "light" ou "dark".
    readonly property string capsuleTheme: backend.v("Capsule/theme", backend.revision)
    readonly property var styleInfo: Styles.find(styleId)
    /// "auto" (a do estilo), "system" (a do Plasma) ou "custom" (#rrggbb).
    readonly property string colorMode: colorChoice === "system" ? "system"
                                      : Styles.isHex(colorChoice) ? "custom" : "auto"
    property bool lightWallpaper: false
    /// A última cor montada no seletor: voltar a "Outra cor…" depois de
    /// experimentar uma pronta devolve a que o usuário montou. Só o seletor e
    /// uma cor livre vinda de fora (Cancelar) mudam isto — nunca as prontas.
    property string lastCustom: Brand.violet
    /// O seletor livre está aberto. É estado da página, não conta feita sobre
    /// a cor: arrastando, a cor pode coincidir com uma pronta, e o seletor não
    /// pode sumir debaixo do mouse.
    property bool customOpen: false
    onColorChoiceChanged: syncColorMode()
    function syncColorMode() {
        if (!Styles.isHex(colorChoice)) {
            customOpen = false
        } else if (!isPreset(colorChoice)) {
            customOpen = true
            lastCustom = colorChoice
        }
    }

    // ---- Voz simulada e ciclo de fases ---------------------------------------
    // Os inteiros são os mesmos do C++ (OverlayController::State); a tradução
    // em fase e texto é do CapsuleView, aqui só se escolhe qual mostrar.
    readonly property var cycle: [
        { state: 0, ms: 800 },
        { state: 1, ms: 450 },
        { state: 2, ms: 3600 },
        { state: 3, ms: 1400 },
        { state: 4, ms: 1500 }
    ]
    readonly property var pins: [
        { state: -1, label: "Ciclo" },
        { state: 2, label: "Gravando" },
        { state: 3, label: "Transcrevendo" },
        { state: 6, label: "Carregando" },
        { state: 7, label: "Refinando" },
        { state: 4, label: "Pronto" },
        { state: 8, label: "Aviso", message: "Não ouvi fala" },
        { state: 5, label: "Erro", message: "A Groq recusou a chave de API." }
    ]
    property int pinned: -1
    // O ciclo começa gravando: quem abre a página vê a cápsula na hora, não
    // um palco vazio esperando a fase seguinte.
    property int step: 2
    property int simState: 0
    property string simMessage: ""
    property real simLevel: 0
    property real simSeconds: 0
    property real simClock: 0

    function enterStep() {
        const s = cycle[step]
        if (s.state === 1) {
            simSeconds = 0
        }
        simMessage = ""
        simState = s.state
        cycleTimer.interval = s.ms
        if (ambient) {
            cycleTimer.restart()
        }
    }
    function pin(entry) {
        pinned = entry.state
        if (entry.state < 0) {
            step = 0
            enterStep()
            return
        }
        cycleTimer.stop()
        simMessage = entry.message || ""
        simState = entry.state
    }
    /// Sílabas, frases e pausas: o bastante para a onda parecer voz.
    function speech(t) {
        const syllable = Math.pow(Math.abs(Math.sin(t * 5.3)), 0.7)
        const phrase = 0.6 + 0.4 * Math.sin(t * 0.85)
        const pause = (t % 3.4) > 2.95 ? 0.12 : 1
        return Math.min(1, 0.08 + 0.85 * syllable * phrase * pause)
    }

    Timer {
        id: cycleTimer
        repeat: false
        onTriggered: {
            page.step = (page.step + 1) % page.cycle.length
            page.enterStep()
        }
    }
    FrameAnimation {
        running: page.ambient
        onTriggered: {
            page.simClock += frameTime
            page.simLevel = page.speech(page.simClock)
            if (page.simState === 2) {
                page.simSeconds = (page.simSeconds + frameTime) % 60
            }
        }
    }
    Component.onCompleted: {
        syncColorMode()
        enterStep()
    }
    onAmbientChanged: {
        // Janela parada: o ciclo espera junto, e volta de onde estava.
        if (pinned < 0) {
            if (ambient) {
                cycleTimer.restart()
            } else {
                cycleTimer.stop()
            }
        }
    }

    // ---- Palco ----------------------------------------------------------------
    CapsuleStage {
        id: stage
        styleId: page.styleId
        colorChoice: page.colorChoice
        sizeId: page.sizeId
        placement: page.placement
        themeChoice: page.capsuleTheme
        systemDark: page.dark
        lightWallpaper: page.lightWallpaper
        capsuleState: page.simState
        // Janela parada: um quadro bonito e fixo, como nas miniaturas.
        level: page.ambient ? page.simLevel : 0.7
        seconds: page.ambient ? page.simSeconds : 3.2
        message: page.simMessage
        live: page.ambient

        IconButton {
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.margins: Kirigami.Units.smallSpacing
            icon.name: page.lightWallpaper ? "weather-clear-night-symbolic" : "weather-clear-symbolic"
            tip: page.lightWallpaper ? "Ver sobre papel de parede escuro" : "Ver sobre papel de parede claro"
            dark: !page.lightWallpaper
            onClicked: page.lightWallpaper = !page.lightWallpaper
        }
    }

    // Fixar uma fase: os chips logo abaixo do palco.
    Flow {
        Layout.fillWidth: true
        Layout.topMargin: Kirigami.Units.smallSpacing
        spacing: Kirigami.Units.smallSpacing

        Repeater {
            model: page.pins
            delegate: T.AbstractButton {
                id: chip
                required property var modelData
                readonly property bool on: page.pinned === modelData.state
                hoverEnabled: true
                text: modelData.label
                padding: Kirigami.Units.smallSpacing
                leftPadding: Math.round(Kirigami.Units.gridUnit * 0.7)
                rightPadding: leftPadding
                // O T.AbstractButton não tira tamanho do conteúdo (isso é do
                // estilo): sem estas duas linhas, cada chip tinha 0 × 0 e a
                // fileira inteira sumia entre o palco e "Estilo".
                implicitWidth: implicitContentWidth + leftPadding + rightPadding
                implicitHeight: implicitContentHeight + topPadding + bottomPadding
                contentItem: ToggleLabel {
                    text: chip.text
                    color: chip.on ? Brand.accent(page.dark) : Brand.text2(page.dark)
                    pointSize: Kirigami.Theme.smallFont.pointSize
                    strong: chip.on
                }
                background: Rectangle {
                    radius: height / 2
                    color: chip.on ? Brand.accentSoft(page.dark) : (chip.hovered ? Brand.hover(page.dark) : "transparent")
                    border.width: 1
                    border.color: chip.on ? Qt.alpha(Brand.accent(page.dark), 0.5) : Brand.border(page.dark)
                    FocusRing {
                        visible: chip.visualFocus
                        baseRadius: parent.radius
                        dark: page.dark
                    }
                }
                onClicked: page.pin(modelData)
                Accessible.role: Accessible.RadioButton
                Accessible.name: "Mostrar a fase " + text
                Accessible.checkable: true
                Accessible.checked: on
            }
        }
    }

    // ---- Estilo ---------------------------------------------------------------
    SectionTitle { title: "Estilo" }
    GridLayout {
        Layout.fillWidth: true
        columns: width > Kirigami.Units.gridUnit * 26 ? 2 : 1
        columnSpacing: Kirigami.Units.largeSpacing
        rowSpacing: Kirigami.Units.largeSpacing

        Repeater {
            model: Styles.styles
            delegate: StyleCard {
                required property var modelData
                // A fileira inteira com a mesma altura: frase de uma linha ao
                // lado de uma de duas não pode desalinhar os cartões.
                Layout.fillHeight: true
                styleId: modelData.id
                text: modelData.name
                description: modelData.description
                colorChoice: page.colorChoice
                themeChoice: page.capsuleTheme
                systemDark: page.dark
                selected: page.styleInfo.id === modelData.id
                lightWallpaper: page.lightWallpaper
                level: page.simLevel
                seconds: page.simClock % 60
                ambient: page.ambient
                onClicked: backend.setV("Capsule/style", modelData.id)
            }
        }
    }

    // ---- Cor --------------------------------------------------------------------
    SectionTitle { title: "Cor" }
    Card {
        SettingRow {
            iconName: "color-management-symbolic"
            tint: page.hue[1]
            title: "Cor da cápsula"
            description: page.colorMode === "system" ? "A cor de destaque do Plasma: muda junto com a das Configurações do Sistema."
                       : page.colorMode === "custom" ? "Personalizada: " + page.colorChoice.toUpperCase() + "."
                       : "A do estilo " + page.styleInfo.name + ", feita para ele."
            below: Flow {
                Layout.fillWidth: true
                spacing: Math.round(Kirigami.Units.smallSpacing / 2)

                ColorSwatch {
                    kind: "auto"
                    swatch: page.styleInfo.accent
                    text: "A do estilo"
                    selected: page.colorMode === "auto"
                    onClicked: backend.setV("Capsule/color", "")
                }
                ColorSwatch {
                    kind: "system"
                    swatch: Kirigami.Theme.highlightColor
                    text: "A cor de destaque do Plasma"
                    selected: page.colorMode === "system"
                    onClicked: backend.setV("Capsule/color", "system")
                }
                Repeater {
                    model: Styles.swatches
                    delegate: ColorSwatch {
                        required property var modelData
                        swatch: modelData.color
                        text: modelData.name
                        selected: !page.customOpen && page.colorChoice.toLowerCase() === modelData.color
                        onClicked: {
                            page.customOpen = false
                            backend.setV("Capsule/color", modelData.color)
                        }
                    }
                }
                ColorSwatch {
                    kind: "custom"
                    swatch: page.lastCustom
                    text: "Outra cor…"
                    selected: page.customOpen && page.colorMode === "custom"
                    onClicked: {
                        page.customOpen = true
                        backend.setV("Capsule/color", page.lastCustom)
                    }
                }
            }
        }
        SettingRow {
            visible: page.customOpen
            title: "Outra cor"
            description: "Arraste no quadrado e na faixa de cores, ou digite o código."
            below: ColorPicker {
                value: Styles.isHex(page.colorChoice) ? page.colorChoice : page.lastCustom
                dark: page.dark
                onPicked: (color) => {
                    page.lastCustom = color.toString()
                    backend.setV("Capsule/color", color.toString())
                }
            }
        }
        SettingRow {
            iconName: "color-mode-invert-text-symbolic"
            tint: page.hue[1]
            title: "Tema"
            description: page.capsuleTheme === "light" ? "Sempre clara, com qualquer tema do Plasma."
                       : page.capsuleTheme === "dark" ? "Sempre escura, com qualquer tema do Plasma."
                       : "Segue o tema do Plasma, como esta janela: clara no claro, escura no escuro."
            below: Segmented {
                options: CapsuleTokens.themes.map(t => ({ value: t.id, label: t.name }))
                value: page.capsuleTheme === "light" || page.capsuleTheme === "dark" ? page.capsuleTheme : "auto"
                onActivated: (value) => backend.setV("Capsule/theme", value)
            }
        }
    }
    function isPreset(code) {
        for (let i = 0; i < Styles.swatches.length; ++i) {
            if (Styles.swatches[i].color === String(code).toLowerCase()) {
                return true
            }
        }
        return false
    }

    // ---- Tamanho e lugar -----------------------------------------------------
    SectionTitle { title: "Tamanho e lugar" }
    Card {
        SettingRow {
            iconName: "zoom-in-symbolic"
            tint: page.hue[1]
            title: "Tamanho"
            description: "A Grande ajuda em telas grandes ou de alta resolução."
            below: Segmented {
                options: Styles.sizes.map(s => ({ value: s.id, label: s.name }))
                value: page.sizeId
                onActivated: (value) => backend.setV("Capsule/size", value)
            }
        }
        SettingRow {
            iconName: "align-vertical-bottom-symbolic"
            tint: page.hue[1]
            title: "Posição"
            description: "Perto de que borda da tela a cápsula aparece. A distância da borda é sempre a mesma."
            below: Segmented {
                options: Styles.placements.map(p => ({ value: p.id, label: p.name }))
                value: page.placement
                onActivated: (value) => backend.setV("Capsule/position", value)
            }
        }
        ActionRow {
            iconName: "view-visible-symbolic"
            tint: page.hue[1]
            text: "Ver na tela"
            description: "Mostra a cápsula de verdade por alguns segundos, com estas escolhas, sem gravar nada."
            onClicked: backend.previewCapsule(page.styleInfo.id, page.colorChoice, page.sizeId, page.placement,
                                              page.capsuleTheme)
        }
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: Kirigami.Units.smallSpacing
        Item { Layout.fillWidth: true }
        ActionButton {
            tone: "ghost"
            icon.name: "edit-undo-symbolic"
            text: "Voltar à cápsula padrão"
            enabled: page.styleInfo.id !== "classica" || page.colorChoice !== "" || page.sizeId !== "medium"
                     || page.placement !== "bottom" || page.capsuleTheme !== "auto"
            onClicked: {
                backend.setV("Capsule/style", "classica")
                backend.setV("Capsule/color", "")
                backend.setV("Capsule/size", "medium")
                backend.setV("Capsule/position", "bottom")
                backend.setV("Capsule/theme", "auto")
            }
        }
    }
}
