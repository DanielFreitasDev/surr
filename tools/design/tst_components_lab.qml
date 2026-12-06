/*
 * State lab for the Settings window's components.
 *
 * Renders each component of src/qml/components, on a window card, in every
 * state it has: rest, hover, pressed, keyboard focus, disabled, selected and
 * open (list, dialog, toast). In both themes. Reads the QML straight from the
 * source, nothing to build beyond the runner.
 *
 *   cd <output-dir>
 *   QT_QPA_PLATFORM=offscreen "${BUILD:-build-dev}/bin/surr-qmltest" \
 *       -input <repo>/tools/design/tst_components_lab.qml [Components::test_state:<id>]
 *
 * The files go to the current folder: <component>-<state>-theme-<light|dark>.png.
 * Any QML warning fails. For the GPU effects, the same command inside
 * xvfb-run … env QT_QPA_PLATFORM=xcb (see tools/design/README.md).
 */
import QtQuick
import QtQuick.Controls as QQC2
import QtTest
import org.kde.kirigami as Kirigami
import "../../src/qml/components"
import "../../src/qml/components/Brand.js" as Brand
import "capture.js" as Capture

Item {
    id: lab
    width: 640
    height: 300

    property bool dark: false

    Rectangle {
        id: frame
        anchors.fill: parent
        color: Brand.windowBg(lab.dark)

        Card {
            id: card
            anchors.fill: parent
            anchors.margins: 24
            dark: lab.dark
        }
        Item {
            id: slot
            anchors.fill: card
            anchors.margins: 24
        }
    }

    // ---- Specimens ----------------------------------------------------------
    Component { id: cPrimary; ActionButton { tone: "primary"; text: "Save"; icon.name: "document-save-symbolic" } }
    Component { id: cSecondary; ActionButton { tone: "secondary"; text: "Test connection"; icon.name: "network-connect-symbolic" } }
    Component { id: cGhost; ActionButton { tone: "ghost"; text: "Copy"; icon.name: "edit-copy-symbolic" } }
    Component { id: cDanger; ActionButton { tone: "danger"; text: "Delete"; icon.name: "edit-delete-symbolic" } }
    Component { id: cDangerQuiet; ActionButton { tone: "dangerQuiet"; text: "Delete"; icon.name: "edit-delete-symbolic" } }
    Component { id: cIcon; IconButton { icon.name: "weather-clear-symbolic"; tip: "View over a light wallpaper" } }
    Component { id: cWinClose; WindowButton { kind: "close"; tip: "Close" } }
    Component { id: cWinMin; WindowButton { kind: "minimize"; tip: "Minimize" } }
    Component { id: cWinMax; WindowButton { kind: "maximize"; tip: "Maximize" } }
    Component {
        id: cChoice
        ChoiceCard {
            width: 300
            text: "Groq"
            description: "In the cloud: fast and free, with an API key."
            iconName: "cloud-upload-symbolic"
            hue: Brand.hue(0)
        }
    }
    Component { id: cSwatch; ColorSwatch { swatch: "#7c5cff"; kind: "color" } }
    Component { id: cSwatchAuto; ColorSwatch { swatch: "#e05252"; kind: "auto" } }
    Component { id: cSwatchSystem; ColorSwatch { swatch: "#3daee9"; kind: "system" } }
    Component { id: cSwatchCustom; ColorSwatch { swatch: "#ff9f43"; kind: "custom" } }
    Component {
        id: cSegmented
        Segmented {
            width: 320
            options: [{ value: "small", label: "Small" }, { value: "medium", label: "Medium" },
                      { value: "large", label: "Large" }]
            value: "medium"
        }
    }
    Component { id: cSelect; Select { width: 280; model: ["Groq", "Custom Whisper server", "Local"] } }
    Component { id: cField; Field { width: 320; placeholderText: "Server address" } }
    Component { id: cPassword; PasswordField { width: 320; text: "example-secret" } }
    Component { id: cSearch; SearchBox { width: 320; placeholderText: "Search what was dictated" } }
    Component {
        id: cSwitch
        SwitchRow {
            width: 520
            text: "Paste automatically"
            description: "Pastes the text where the cursor was, as soon as the transcription arrives."
            iconName: "edit-paste-symbolic"
            tint: Brand.hue(9)[0]
        }
    }
    Component { id: cSlider; SliderControl { width: 300; from: 0; to: 100; value: 40 } }
    Component { id: cStepper; Stepper { from: 0; to: 60; value: 30; unit: "s"; accessibleName: "Time" } }
    Component { id: cChipAccent; Chip { text: "Active"; tone: "accent"; dot: true } }
    Component { id: cChipSuccess; Chip { text: "Done"; tone: "success"; iconName: "checkmark-symbolic" } }
    Component { id: cChipWarning; Chip { text: "no speech"; tone: "warning" } }
    Component { id: cChipDanger; Chip { text: "failed"; tone: "danger" } }
    Component { id: cBannerAccent; Banner { width: 520; tone: "accent"; text: "The local model runs on this computer, with no internet."; iconName: "documentinfo-symbolic" } }
    Component { id: cBannerDanger; Banner { width: 520; tone: "danger"; text: "Groq rejected the API key."; iconName: "dialog-error-symbolic" } }
    Component { id: cBannerGhost; Banner { width: 520; tone: "ghost"; text: "Nothing to apply."; iconName: "dialog-information-symbolic" } }
    Component { id: cToast; Toast { maximumWidth: 520 } }
    Component {
        id: cDialog
        ConfirmDialog {
            title: "Delete the whole history?"
            message: "The texts and the recordings disappear from this computer. This cannot be undone."
            iconName: "edit-delete-symbolic"
            confirmText: "Delete everything"
            confirmTone: "danger"
        }
    }
    Component {
        id: cDialogFill
        // The real History one: the default tone, solid red.
        ConfirmDialog {
            title: "Delete this record?"
            message: "The text and the recording are removed from the disk. This cannot be undone."
        }
    }
    Component { id: cPicker; ColorPicker { value: "#7c5cff" } }
    Component { id: cKeys; KeyCombo { shortcut: "Ctrl+Alt+Space" } }
    Component { id: cKeycap; Keycap { text: "Pause" } }
    Component { id: cProgress; ProgressLine { width: 320; value: 0.4 } }
    Component { id: cProgressBusy; ProgressLine { width: 320; indeterminate: true } }
    Component { id: cSpinner; Spinner { running: false } }
    Component { id: cWave; Waveform { running: false } }
    Component {
        id: cActionRow
        ActionRow {
            width: 520
            text: "Open the recordings folder"
            description: "The files stay only on this computer."
            iconName: "folder-open-symbolic"
            tint: Brand.hue(6)[0]
            showChevron: true
        }
    }
    Component {
        id: cEmpty
        EmptyState {
            width: 520
            title: "Nothing dictated yet"
            explanation: "Hold the key, speak and release: the text shows up here."
            iconName: "view-history"
            hue: Brand.hue(6)
        }
    }
    Component { id: cSection; SectionTitle { width: 520; title: "Style" } }
    Component {
        id: cScroll
        ScrollBarThin { height: 200; orientation: Qt.Vertical; size: 0.3; position: 0.2; active: true; policy: QQC2.ScrollBar.AlwaysOn }
    }

    // ---- States --------------------------------------------------------------
    TestCase {
        id: test
        name: "Components"
        when: windowShown

        // states: r rest, h hover, p pressed, f focus, d disabled,
        // s selected, a open; "sel" says which property turns the
        // selected state on; "open" opens whatever can be opened.
        readonly property var specimens: [
            { id: "button-primary", c: cPrimary, st: "rhpfd" },
            { id: "button-secondary", c: cSecondary, st: "rhpfd" },
            { id: "button-ghost", c: cGhost, st: "rhpfd" },
            { id: "button-danger", c: cDanger, st: "rhpfd" },
            { id: "button-danger-quiet", c: cDangerQuiet, st: "rhpfd" },
            { id: "button-icon", c: cIcon, st: "rhpfds", sel: "active" },
            { id: "window-close", c: cWinClose, st: "rhpf" },
            { id: "window-minimize", c: cWinMin, st: "rhpf" },
            { id: "window-maximize", c: cWinMax, st: "rhpf" },
            { id: "choice", c: cChoice, st: "rhpfds", sel: "selected" },
            { id: "color", c: cSwatch, st: "rhfs", sel: "selected" },
            { id: "color-auto", c: cSwatchAuto, st: "rhfs", sel: "selected" },
            { id: "color-system", c: cSwatchSystem, st: "rhfs", sel: "selected" },
            { id: "color-custom", c: cSwatchCustom, st: "rhfs", sel: "selected" },
            { id: "segmented", c: cSegmented, st: "rhfd" },
            { id: "select", c: cSelect, st: "rhfda" },
            { id: "field", c: cField, st: "rhfd" },
            { id: "password", c: cPassword, st: "rfds", sel: "revealed" },
            { id: "search", c: cSearch, st: "rhf" },
            { id: "switch", c: cSwitch, st: "rhpfds", sel: "checked" },
            { id: "slider", c: cSlider, st: "rhpfd" },
            { id: "stepper", c: cStepper, st: "rfd" },
            { id: "chip-accent", c: cChipAccent, st: "r" },
            { id: "chip-success", c: cChipSuccess, st: "r" },
            { id: "chip-warning", c: cChipWarning, st: "r" },
            { id: "chip-danger", c: cChipDanger, st: "r" },
            { id: "banner-accent", c: cBannerAccent, st: "r" },
            { id: "banner-danger", c: cBannerDanger, st: "r" },
            { id: "banner-neutral", c: cBannerGhost, st: "r" },
            { id: "toast", c: cToast, st: "a" },
            { id: "dialog", c: cDialog, st: "a" },
            { id: "dialog-delete", c: cDialogFill, st: "a" },
            { id: "color-picker", c: cPicker, st: "r" },
            { id: "shortcut", c: cKeys, st: "r" },
            { id: "keycap", c: cKeycap, st: "r" },
            { id: "progress", c: cProgress, st: "rd" },
            { id: "progress-indeterminate", c: cProgressBusy, st: "r" },
            { id: "spinner", c: cSpinner, st: "r" },
            { id: "waveform", c: cWave, st: "r", noTheme: true },
            { id: "action-row", c: cActionRow, st: "rhpfd" },
            { id: "empty", c: cEmpty, st: "r" },
            { id: "section-title", c: cSection, st: "r" },
            { id: "scrollbar", c: cScroll, st: "rhp" }
        ]
        readonly property var names: ({ r: "rest", h: "hover", p: "pressed", f: "focus",
                                        d: "disabled", s: "selected", a: "open" })

        function init() {
            failOnWarning(/./)
        }

        function test_state_data() {
            return specimens.map(s => ({ tag: s.id, spec: s }))
        }

        function place(obj) {
            obj.x = Math.round((slot.width - obj.width) / 2)
            obj.y = Math.round((slot.height - obj.height) / 2)
        }

        // The Segmented's marked option (the button that receives the Tab).
        function markedOption(seg) {
            for (const child of seg.children) {
                for (const option of child.children) {
                    if (option.selected === true) {
                        return option
                    }
                }
            }
            return null
        }

        function enterState(obj, spec, code) {
            // In the segmented control, the middle is the marked option, which gets
            // no hover background (on purpose); the hover goes on the first one,
            // which is not marked. And the Tab focus belongs to the marked
            // option's button, not the root: forcing focus on the root lights up
            // no ring at all.
            const segmented = spec.id === "segmented"
            const cx = segmented && code === "h" ? obj.width / 6 : obj.width / 2
            const cy = obj.height / 2
            if (code === "h") {
                mouseMove(obj, cx, cy)
            } else if (code === "p") {
                mouseMove(obj, cx, cy)
                mousePress(obj, cx, cy)
            } else if (code === "f") {
                (segmented ? markedOption(obj) : obj).forceActiveFocus(Qt.TabFocusReason)
            } else if (code === "d") {
                obj.enabled = false
            } else if (code === "s") {
                obj[spec.sel] = true
            } else if (code === "a") {
                if (spec.id === "toast") {
                    obj.text = "Settings saved"
                } else if (spec.id === "select") {
                    obj.popup.open()
                } else {
                    obj.open()
                }
            }
        }

        function leaveState(obj, code) {
            if (code === "p") {
                mouseRelease(obj, obj.width / 2, obj.height / 2)
            }
            mouseMove(lab, 1, 1)
        }

        function test_state(row) {
            const spec = row.spec
            for (const dark of [false, true]) {
                lab.dark = dark
                for (const code of spec.st.split("")) {
                    // The Waveform has no theme: the colors are the banner's in both.
                    const obj = createTemporaryObject(spec.c, slot, spec.noTheme ? {} : { dark: dark })
                    verify(obj, spec.id + " loaded")
                    place(obj)
                    wait(50)
                    enterState(obj, spec, code)
                    // Dialog and list: the shot only after the entrance finishes
                    // (opened). On Xvfb, the fixed 400 ms sometimes caught the
                    // dialog still growing and half transparent, and two shots of
                    // the same version differed in 67 % of the pixels.
                    const popup = code === "a" ? (spec.id === "select" ? obj.popup : (obj.opened !== undefined ? obj : null)) : null
                    if (popup) {
                        tryCompare(popup, "opened", true, 5000)
                    }
                    // The color and shadow Behaviors (and the background dimming) take
                    // up to ~250 ms.
                    wait(400)
                    const target = lab.Window.contentItem ? lab.Window.contentItem : lab
                    Capture.whole(test, target, pixelFrame, Screen.devicePixelRatio).save(spec.id + "-" + names[code] + "-theme-" + (dark ? "dark" : "light") + ".png")
                    leaveState(obj, code)
                    obj.destroy()
                    wait(30)
                }
            }
            lab.dark = false
        }
    }

    // The frame of the whole shot (capture.js): empty, draws nothing.
    Item { id: pixelFrame }
}
