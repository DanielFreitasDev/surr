import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Effects
import QtQuick.Layouts
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import org.kde.ki18n
import "components"
import "pages"
import "components/Brand.js" as Brand

/*
 * Settings. Runs in the `--settings` process, which does not enable
 * layer-shell: it is a normal window, with a taskbar entry — but without the
 * system frame (Qt::FramelessWindowHint, in SettingsWindow). The Breeze title
 * bar clashed with the look (Daniel's request on 2026-12-01: "a rather ugly
 * bar"); in its place, the top strip drags the window, a double click
 * maximizes it, the window buttons sit in the corner and the edges resize.
 * Rounded corners and a shadow (from KWin, through KWindowShadow) complete the
 * frame.
 *
 * Its own look (since the "aurora" redesign): the identity of the README
 * banner — violet → teal, diffuse glows, the thin grid — with light and dark
 * palettes that follow the system theme (components/Brand.js). A sidebar with
 * groups and a sliding indicator; each page with its own pair of colors;
 * actions in a floating card at the bottom.
 *
 * The draft model is the usual one: nothing goes to disk before Apply or OK.
 * History and File act right away; API keys have their own button.
 */
Item {
    id: root

    Kirigami.Theme.colorSet: Kirigami.Theme.Window
    Kirigami.Theme.inherit: false

    /// Index of the open page; the snapshot tool changes it from outside.
    property int currentPage: 0
    readonly property bool dark: Brand.isDark(Kirigami.Theme.backgroundColor)
    // Animated background only with the window focused, Plasma animations on
    // (in the snapshot tool, Kirigami gives the long duration 1 ms) and
    // someone using the window: a continuous animation redraws the window at
    // 60 fps, and that does not pay off while it sits idle. Moving the mouse,
    // changing page or returning to the window wakes it up; after 40 s of
    // nothing, everything settles.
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

    // Input modality, like the web's :focus-visible: the sidebar focus ring
    // only lights up if the last thing was the keyboard (Tab bubbles up to here
    // because nobody accepts it; the arrow keys are registered by the list).
    // The focus the list receives when the window opens, or after a click,
    // gets no ring.
    property bool keyboardInput: false
    Keys.onPressed: (event) => {
        keyboardInput = true
        event.accepted = false
    }
    PointHandler {
        onActiveChanged: if (active) root.keyboardInput = false
    }
    readonly property var currentHue: Brand.hue(currentPage)
    /// Turned on by C++ (SettingsWindow) when KWin offers the blur behind the
    /// window: the sidebar becomes translucent, with the blurred wallpaper
    /// behind it. Without the effect (off, X11, snapshots), it is opaque.
    property bool translucentSidebar: false
    /// The width of the region C++ asks the compositor to blur.
    readonly property int sidebarWidth: sidebarPane.width
    // Without a GPU (the snapshots' software renderer) there is no content
    // blur: the action bar becomes almost opaque so the text stays legible.
    readonly property bool softwareRendering: GraphicsInfo.api === GraphicsInfo.Software
    readonly property bool maximized: Window.visibility === Window.Maximized
                                      || Window.visibility === Window.FullScreen
    /// Radius of the window corners; C++ draws the shadow and the blur with
    /// the same value. Maximized, the window touches the edges: square corner.
    readonly property int windowRadius: maximized ? 0 : 12

    readonly property var pages: [
        { key: "transcription", title: KI18n.i18n("Transcription"), icon: "audio-input-microphone-symbolic", source: "pages/PageTranscription.qml", group: KI18n.i18nc("@title:group sidebar", "Capture") },
        { key: "models", title: KI18n.i18n("Local models"), icon: "drive-harddisk-symbolic", source: "pages/PageModels.qml", group: KI18n.i18nc("@title:group sidebar", "Capture") },
        { key: "dictation", title: KI18n.i18n("Dictation"), icon: "input-keyboard-symbolic", source: "pages/PageDictation.qml", group: KI18n.i18nc("@title:group sidebar", "Capture") },
        { key: "capsule", title: KI18n.i18n("Capsule"), icon: "media-record-symbolic", source: "pages/PageCapsule.qml", group: KI18n.i18nc("@title:group sidebar", "Capture") },
        { key: "vocabulary", title: KI18n.i18n("Vocabulary"), icon: "accessories-dictionary-symbolic", source: "pages/PageVocabulary.qml", group: KI18n.i18nc("@title:group sidebar", "Text") },
        { key: "postprocess", title: KI18n.i18n("Post-processing"), icon: "tools-wizard-symbolic", source: "pages/PagePostProcess.qml", group: KI18n.i18nc("@title:group sidebar", "Text") },
        { key: "history", title: KI18n.i18n("History"), icon: "view-history-symbolic", source: "pages/PageHistory.qml", group: KI18n.i18nc("@title:group sidebar", "Library") },
        { key: "file", title: KI18n.i18n("File"), icon: "document-open-symbolic", source: "pages/PageFile.qml", group: KI18n.i18nc("@title:group sidebar", "Library") },
        { key: "audio", title: KI18n.i18n("Audio"), icon: "audio-volume-high-symbolic", source: "pages/PageAudio.qml", group: KI18n.i18nc("@title:group sidebar", "System") },
        { key: "paste", title: KI18n.i18n("Paste"), icon: "edit-paste-symbolic", source: "pages/PagePaste.qml", group: KI18n.i18nc("@title:group sidebar", "System") },
        { key: "app", title: KI18n.i18n("App"), icon: "configure-symbolic", source: "pages/PageApp.qml", group: KI18n.i18nc("@title:group sidebar", "System") }
    ]

    function startsGroup(index: int): bool {
        return index === 0 || pages[index - 1].group !== pages[index].group
    }

    // Loads only the open page: History's, for example, opens the database;
    // there is no reason to do that when the window opens on another page. The
    // icon and the colors go in as initial properties, before the page draws.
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
            // Page ids up to 0.9 (`surr --settings --page historico`), still
            // accepted so the user's scripts and launchers keep working.
            const legacy = { transcricao: "transcription", modelos: "models", ditado: "dictation",
                             capsula: "capsule", vocabulario: "vocabulary", pos: "postprocess",
                             historico: "history", arquivo: "file", colagem: "paste", aplicativo: "app" }
            const wanted = legacy[initialPage] !== undefined ? legacy[initialPage] : initialPage
            for (let i = 0; i < pages.length; ++i) {
                if (pages[i].key === wanted) start = i
            }
        }
        if (start !== currentPage) {
            currentPage = start // onCurrentPageChanged loads it
        } else {
            loadPage()
        }
        sidebar.focusQuietly()
        backend.refreshShortcut()
    }

    // The shortcut may have changed in the Plasma settings while the window
    // was behind: read it again when focus returns.
    Window.onActiveChanged: {
        if (Window.active) {
            backend.refreshShortcut()
            wake()
        }
    }

    // Everything you see lives here. With a GPU, the whole is clipped to the
    // window's rounded corners (the mask below); in the snapshots' software
    // renderer, it stays square — better than vanishing, which is what a
    // GPU-less effect would do.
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

        // The window has a transparent background (for the sidebar blur): each
        // area paints its own background, and none is left unpainted.
        Rectangle {
            anchors.left: sidebarPane.right
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            color: Brand.windowBg(root.dark)
        }

        // ---- Sidebar ---------------------------------------------------------
        Rectangle {
            id: sidebarPane
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            width: Kirigami.Units.gridUnit * 14
            // Translucent enough for the blurred wallpaper to show, and opaque
            // enough for the text to keep its contrast over any of them.
            color: root.translucentSidebar ? Qt.alpha(Brand.sidebarBg(root.dark), root.dark ? 0.74 : 0.70)
                                           : Brand.sidebarBg(root.dark)

            Rectangle {
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: 1
                color: Brand.border(root.dark)
            }

            // The top of the sidebar, with the brand, also moves the window.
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

                // Brand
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
                            text: KI18n.i18n("Settings · %1", backend.version)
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
                        // With the highlight not following the item, the list does
                        // not scroll to it by itself (short window, arrow keys).
                        positionViewAtIndex(currentIndex, ListView.Contain)
                    }
                    Accessible.role: Accessible.List
                    Accessible.name: KI18n.i18n("Settings sections")

                    T.ScrollBar.vertical: ScrollBarThin {
                        dark: root.dark
                    }

                    // The list consumes the arrow keys (they never reach the root): register them here.
                    property bool keyboardActive: false
                    function focusQuietly() {
                        forceActiveFocus()
                        keyboardActive = false
                    }
                    Keys.onPressed: (event) => {
                        keyboardActive = true
                        event.accepted = false
                    }

                    // Measures so the 11 pages and the shortcut card fit together
                    // in the default window (980 × 700); with 2.05 and 1.9, the
                    // 0.4 Capsule page hid the card.
                    readonly property real groupHeaderHeight: Math.round(Kirigami.Units.gridUnit * 1.65)
                    readonly property real itemHeight: Math.round(Kirigami.Units.gridUnit * 1.95)

                    // The open-page indicator: a tinted pill that slides from one
                    // item to the next, with a stroke in the page's gradient.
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
                                // Focus first: a number typed without Enter is only
                                // committed when the field loses focus, and its page
                                // goes away when the index changes.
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

                // The real shortcut, as the system registered it, in the spirit
                // of the banner's "Pause" key. Only shown when the daemon answers.
                Kirigami.ShadowedRectangle {
                    id: shortcutCard
                    Layout.fillWidth: true
                    Layout.margins: Kirigami.Units.largeSpacing
                    // In a short window, the page list has priority: the card
                    // only shows if the whole list fits above it. The math uses
                    // the list's real height, not a fixed number: with the
                    // Capsule page (0.4), the 34 gridUnits limit left "App"
                    // cut off in the 700 px window (README screenshots).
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
                    // The "card" step of the elevation scale, like the page cards.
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
                                if (mode === "toggle") return KI18n.i18n("press to start and stop")
                                if (mode === "hybrid") return KI18n.i18n("tap to lock · hold to record")
                                return KI18n.i18n("hold to talk")
                            }
                            color: Brand.text2(root.dark)
                            font.pointSize: Kirigami.Theme.smallFont.pointSize
                            wrapMode: Text.Wrap
                        }
                    }
                }
            }
        }

        // ---- Page ------------------------------------------------------------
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
                // Fades as the page scrolls up: the glow belongs to the header,
                // not to the form.
                readonly property real scrolled: {
                    const page = pageLoader.item as SurrPage
                    return page ? page.scrollY : 0
                }
                opacity: 1 - Math.min(1, scrolled / (Kirigami.Units.gridUnit * 14)) * 0.8
            }

            // The glow behind the page header icon. Inside the page, the
            // circle was cut by the top edge (just below the title strip) and
            // by the left one: a straight line in the middle of the background,
            // which continues behind both (the 0.7 "fresh eyes" review; a
            // 13-level step in dark). Here, behind the page and outside its
            // clip, it fades out entirely. It follows the page entrance and the
            // scrolling, and vanishes as soon as the header starts to rise, so
            // nothing is left over the title strip; on the left, it stops at
            // the sidebar.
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

            // Title strip: drags the window, a double click maximizes, and the
            // window buttons sit in the corner. The page starts below it, so
            // nothing scrolls behind the buttons.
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
                        tip: KI18n.i18nc("@info:tooltip", "Minimize")
                        dark: root.dark
                        onClicked: root.Window.window.showMinimized()
                    }
                    WindowButton {
                        kind: root.maximized ? "restore" : "maximize"
                        tip: root.maximized ? KI18n.i18nc("@info:tooltip", "Restore") : KI18n.i18nc("@info:tooltip", "Maximize")
                        dark: root.dark
                        onClicked: root.maximized ? root.Window.window.showNormal() : root.Window.window.showMaximized()
                    }
                    WindowButton {
                        kind: "close"
                        tip: KI18n.i18nc("@info:tooltip", "Close (same as Cancel: nothing is applied)")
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
                // The page content never draws outside its area.
                clip: true
                transform: Translate { id: pageShift }
            }
            // The page animates (the Capsule's live preview) only when the
            // window animates: active, with Plasma animating and someone
            // moving around.
            Binding {
                target: pageLoader.item
                property: "ambient"
                value: root.ambient
                when: pageLoader.item !== null
            }

            // Page entrance: it fades in and rises a few pixels.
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

            // The end of the page dissolves into the background before it passes
            // under the action bar.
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

            // Glass: the piece of the page that passes under the action bar,
            // blurred (GPU only; in software the MultiEffect draws nothing and
            // the bar becomes almost opaque).
            ShaderEffectSource {
                id: barBackdrop
                visible: false
                sourceItem: pageLoader
                // In the page's coordinates, which start below the title strip.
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
             * OK | Apply | Cancel, in the platform style's order (measured with a
             * QDialogButtonBox(Ok|Apply|Cancel): Breeze puts OK, Apply, Cancel
             * from left to right).
             *
             * Nothing on these pages goes to disk before Apply or OK, so Cancel
             * (and the window's X) only needs to close.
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
                // Almost opaque glass in light: at 0.68, the gallery's dark stage
                // showed through and the bar turned gray and blotchy (background
                // from 183 to 242 luminance, 60 levels of variation, on the
                // Capsule page at 980×700; the 0.7 "fresh eyes" review). At 0.92,
                // from 237 to 252. In dark, what passes underneath is dark too.
                color: Qt.alpha(Brand.raised(root.dark), root.softwareRendering ? 0.95 : (root.dark ? 0.72 : 0.92))
                border.width: 1
                border.color: backend.dirty ? Qt.alpha(Brand.accent(root.dark), 0.45) : Brand.border(root.dark)
                // The "floating" step of the elevation scale: the bar floats over
                // the page that scrolls underneath it.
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

                // When the first change appears, the bar "nods" once: Apply has
                // just lit up.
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
                        text: backend.dirty ? KI18n.i18n("Unapplied changes") : KI18n.i18n("Nothing to apply")
                        color: backend.dirty ? Brand.text(root.dark) : Brand.text2(root.dark)
                        font.pointSize: Kirigami.Theme.smallFont.pointSize
                        elide: Text.ElideRight
                    }
                    ActionButton {
                        text: KI18n.i18nc("@action:button", "OK")
                        icon.name: "dialog-ok-symbolic"
                        tone: "primary"
                        dark: root.dark
                        // applyAndClose, not apply + Qt.quit: quitting on the same line
                        // discards the notice to the daemon before it reaches the socket.
                        onClicked: backend.applyAndClose()
                    }
                    ActionButton {
                        text: KI18n.i18nc("@action:button", "Apply")
                        icon.name: "dialog-ok-apply"
                        tone: "secondary"
                        dark: root.dark
                        // Lights up only when the draft differs from what is saved, and
                        // turns off by itself if the value goes back to what it was.
                        enabled: backend.dirty
                        onClicked: backend.apply()
                    }
                    ActionButton {
                        text: KI18n.i18nc("@action:button", "Cancel")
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
        // fixed color: it is a mask, only the alpha counts
        color: "black"
    }

    // The edges that resize: on top of everything, outside the clip.
    WindowResizeFrame {
        anchors.fill: parent
        visible: !root.maximized
    }
}
