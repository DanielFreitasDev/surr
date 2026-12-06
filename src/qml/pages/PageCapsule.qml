import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import org.kde.ki18n
import "../components"
import "../components/Brand.js" as Brand
import "../capsules/Styles.js" as Styles
import "../capsules/CapsuleTokens.js" as CapsuleTokens

/*
 * The capsule the way the user wants it: style, color, theme, size and place.
 *
 * At the top, a stage with the real capsule (the same CapsuleView as the
 * daemon) stepping through the phases with a simulated voice; the chips below
 * it pin a phase so you can look at it calmly. The gallery shows each style at
 * rest, with the chosen color; with the mouse over it, it comes alive. "View on
 * screen" shows the real capsule, at the screen edge, with the draft — no need
 * to Apply.
 *
 * Everything here is a draft (backend.setV): only Apply/OK saves, as in the
 * rest of the window.
 */
SurrPage {
    id: page
    title: KI18n.i18n("Capsule")
    subtitle: KI18n.i18n("The notice that appears on screen while you dictate. Choose the style, color, theme, size and place.")

    readonly property string styleId: backend.v("Capsule/style", backend.revision)
    readonly property string colorChoice: backend.v("Capsule/color", backend.revision)
    readonly property string sizeId: backend.v("Capsule/size", backend.revision)
    readonly property string placement: backend.v("Capsule/position", backend.revision)
    /// "auto" (follows Plasma, like this window), "light" or "dark".
    readonly property string capsuleTheme: backend.v("Capsule/theme", backend.revision)
    readonly property var styleInfo: Styles.find(styleId)
    /// "auto" (the style's own), "system" (Plasma's) or "custom" (#rrggbb).
    readonly property string colorMode: colorChoice === "system" ? "system"
                                      : Styles.isHex(colorChoice) ? "custom" : "auto"
    property bool lightWallpaper: false
    /// The last color built in the picker: going back to "Other color…" after
    /// trying a ready-made one brings back the one the user built. Only the
    /// picker and a free color coming from outside (Cancel) change this —
    /// never the ready-made ones.
    property string lastCustom: Brand.violet
    /// The free picker is open. It is page state, not a computation on the
    /// color: while dragging, the color may coincide with a ready-made one, and
    /// the picker must not vanish from under the mouse.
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

    // ---- Simulated voice and phase cycle -------------------------------------
    // The integers are the same as in C++ (OverlayController::State); the
    // translation into phase and text is CapsuleView's, here we only pick
    // which one to show.
    readonly property var cycle: [
        { state: 0, ms: 800 },
        { state: 1, ms: 450 },
        { state: 2, ms: 3600 },
        { state: 3, ms: 1400 },
        { state: 4, ms: 1500 }
    ]
    readonly property var pins: [
        { state: -1, label: KI18n.i18nc("@option capsule phase", "Cycle") },
        { state: 2, label: KI18n.i18nc("@option capsule phase", "Recording") },
        { state: 3, label: KI18n.i18nc("@option capsule phase", "Transcribing") },
        { state: 6, label: KI18n.i18nc("@option capsule phase", "Loading") },
        { state: 7, label: KI18n.i18nc("@option capsule phase", "Refining") },
        { state: 4, label: KI18n.i18nc("@option capsule phase", "Done") },
        { state: 8, label: KI18n.i18nc("@option capsule phase", "Notice"), message: KI18n.i18n("No speech detected") },
        { state: 5, label: KI18n.i18nc("@option capsule phase", "Error"), message: KI18n.i18n("%1 rejected the API key.", "Groq") }
    ]
    property int pinned: -1
    // The cycle starts on recording: whoever opens the page sees the capsule
    // right away, not an empty stage waiting for the next phase.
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
    /// Syllables, phrases and pauses: enough for the wave to look like voice.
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
        // Idle window: the cycle waits along with it, and resumes where it was.
        if (pinned < 0) {
            if (ambient) {
                cycleTimer.restart()
            } else {
                cycleTimer.stop()
            }
        }
    }

    // ---- Stage ----------------------------------------------------------------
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
        // Idle window: a nice, fixed frame, as in the thumbnails.
        level: page.ambient ? page.simLevel : 0.7
        seconds: page.ambient ? page.simSeconds : 3.2
        message: page.simMessage
        live: page.ambient

        IconButton {
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.margins: Kirigami.Units.smallSpacing
            icon.name: page.lightWallpaper ? "weather-clear-night-symbolic" : "weather-clear-symbolic"
            tip: page.lightWallpaper ? KI18n.i18nc("@info:tooltip", "View over a dark wallpaper") : KI18n.i18nc("@info:tooltip", "View over a light wallpaper")
            dark: !page.lightWallpaper
            onClicked: page.lightWallpaper = !page.lightWallpaper
        }
    }

    // Pinning a phase: the chips right below the stage.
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
                // T.AbstractButton does not take its size from the content (that
                // is the style's job): without these two lines, each chip was
                // 0 × 0 and the whole row vanished between the stage and "Style".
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
                Accessible.name: KI18n.i18n("Show the %1 phase", text)
                Accessible.checkable: true
                Accessible.checked: on
            }
        }
    }

    // ---- Style ----------------------------------------------------------------
    SectionTitle { title: KI18n.i18n("Style") }
    GridLayout {
        Layout.fillWidth: true
        columns: width > Kirigami.Units.gridUnit * 26 ? 2 : 1
        columnSpacing: Kirigami.Units.largeSpacing
        rowSpacing: Kirigami.Units.largeSpacing

        Repeater {
            model: Styles.styles
            delegate: StyleCard {
                required property var modelData
                // The whole row with the same height: a one-line sentence next to
                // a two-line one must not misalign the cards.
                Layout.fillHeight: true
                styleId: modelData.id
                // Styles.js keeps English names (a .pragma library cannot reach
                // KI18n); they are translated here, where they are shown.
                text: KI18n.i18n(modelData.name)
                description: KI18n.i18n(modelData.description)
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

    // ---- Color ------------------------------------------------------------------
    SectionTitle { title: KI18n.i18nc("@title:group", "Color") }
    Card {
        SettingRow {
            iconName: "color-management-symbolic"
            tint: page.hue[1]
            title: KI18n.i18n("Capsule color")
            description: page.colorMode === "system" ? KI18n.i18n("The Plasma accent color: it changes along with the one in System Settings.")
                       : page.colorMode === "custom" ? KI18n.i18n("Custom: %1.", page.colorChoice.toUpperCase())
                       : KI18n.i18n("The %1 style's own, made for it.", KI18n.i18n(page.styleInfo.name))
            below: Flow {
                Layout.fillWidth: true
                spacing: Math.round(Kirigami.Units.smallSpacing / 2)

                ColorSwatch {
                    kind: "auto"
                    swatch: page.styleInfo.accent
                    text: KI18n.i18n("The style's own")
                    selected: page.colorMode === "auto"
                    onClicked: backend.setV("Capsule/color", "")
                }
                ColorSwatch {
                    kind: "system"
                    swatch: Kirigami.Theme.highlightColor
                    text: KI18n.i18n("The Plasma accent color")
                    selected: page.colorMode === "system"
                    onClicked: backend.setV("Capsule/color", "system")
                }
                Repeater {
                    model: Styles.swatches
                    delegate: ColorSwatch {
                        required property var modelData
                        swatch: modelData.color
                        text: KI18n.i18n(modelData.name)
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
                    text: KI18n.i18n("Other color…")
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
            title: KI18n.i18n("Other color")
            description: KI18n.i18n("Drag on the square and the color strip, or type the code.")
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
            title: KI18n.i18n("Theme")
            description: page.capsuleTheme === "light" ? KI18n.i18n("Always light, with any Plasma theme.")
                       : page.capsuleTheme === "dark" ? KI18n.i18n("Always dark, with any Plasma theme.")
                       : KI18n.i18n("Follows the Plasma theme, like this window: light on light, dark on dark.")
            below: Segmented {
                options: CapsuleTokens.themes.map(t => ({ value: t.id, label: KI18n.i18n(t.name) }))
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

    // ---- Size and place ------------------------------------------------------
    SectionTitle { title: KI18n.i18n("Size and place") }
    Card {
        SettingRow {
            iconName: "zoom-in-symbolic"
            tint: page.hue[1]
            title: KI18n.i18n("Size")
            description: KI18n.i18n("Large helps on big or high-resolution screens.")
            below: Segmented {
                options: Styles.sizes.map(s => ({ value: s.id, label: KI18n.i18n(s.name) }))
                value: page.sizeId
                onActivated: (value) => backend.setV("Capsule/size", value)
            }
        }
        SettingRow {
            iconName: "align-vertical-bottom-symbolic"
            tint: page.hue[1]
            title: KI18n.i18n("Position")
            description: KI18n.i18n("Which screen edge the capsule appears near. The distance from the edge is always the same.")
            below: Segmented {
                options: Styles.placements.map(p => ({ value: p.id, label: KI18n.i18n(p.name) }))
                value: page.placement
                onActivated: (value) => backend.setV("Capsule/position", value)
            }
        }
        ActionRow {
            iconName: "view-visible-symbolic"
            tint: page.hue[1]
            text: KI18n.i18n("View on screen")
            description: KI18n.i18n("Shows the real capsule for a few seconds, with these choices, without saving anything.")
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
            text: KI18n.i18n("Back to the default capsule")
            enabled: page.styleInfo.id !== "classic" || page.colorChoice !== "" || page.sizeId !== "medium"
                     || page.placement !== "bottom" || page.capsuleTheme !== "auto"
            onClicked: {
                backend.setV("Capsule/style", "classic")
                backend.setV("Capsule/color", "")
                backend.setV("Capsule/size", "medium")
                backend.setV("Capsule/position", "bottom")
                backend.setV("Capsule/theme", "auto")
            }
        }
    }
}
