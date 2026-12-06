/*
 * The window's own controls (src/qml/components) do what the Kirigami/FormCard
 * ones did, and more:
 *   - the whole row toggles the switch (click and Space);
 *   - the segmented control returns the value of the clicked option;
 *   - the divider shows only between visible rows, and follows the ones that
 *     disappear;
 *   - the mouse wheel changes neither a combo nor a number: it scrolls the
 *     page (the old combo swallowed the wheel, and the page stopped);
 *   - the number only reports changes made by the user, and what is typed
 *     without Enter counts when the field loses focus;
 *   - the combo moves with the arrow keys, and so does the segmented control;
 *   - the shortcut "Ctrl++" becomes the keys Ctrl and "+";
 *   - in the dialog, Enter confirms the ordinary action and cancels the
 *     destructive one;
 *   - the page scroll bar does not steal width from the content (otherwise
 *     text that wraps differently makes the bar appear and disappear forever,
 *     and the window freezes; seen in the CI container).
 *   - the glow that follows the mouse reaches the edge of the card and respects
 *     the rounded corner (before, a straight clip showed up as a square).
 *   - the pill that toggles makes the text bolder without changing width
 *     (before, checking a phase chip widened it and pushed its neighbors).
 *   - the delete button of each list item (dangerQuiet) has its neighbors'
 *     text and a red trash can, and turns all red with focus.
 *   - the row icon reads over the tinted little square, with the color of
 *     every page and every state, in both themes (3:1 on light, 4.5:1 on dark;
 *     before, violet was at 2.46:1 on dark).
 * Each case turns red if the corresponding behavior goes away.
 */
import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import QtTest
import org.kde.kirigami as Kirigami
import "../../src/qml/components"
import "../../src/qml/components/Brand.js" as Brand
import "../../src/qml/capsules/CapsuleTokens.js" as CapsuleTokens
import "../../src/qml/pages"

Item {
    width: 640
    height: 480

    QQC2.ScrollView {
        id: sv
        anchors.fill: parent
        contentWidth: availableWidth

        ColumnLayout {
            width: sv.availableWidth
            spacing: 8

            Card {
                SettingRow { id: rowA; title: "A"; visible: false }
                SettingRow { id: rowB; title: "B" }
                SwitchRow { id: sw; text: "Turn on"; description: "A description." }
            }
            Segmented {
                id: seg
                property var last: null
                options: [
                    { value: "a", label: "One" },
                    { value: "b", label: "Two" },
                    { value: "c", label: "Three" }
                ]
                value: "a"
                onActivated: (value) => last = value
            }
            Select {
                id: combo
                model: ["x", "y", "z"]
            }
            Stepper {
                id: stepper
                property int modified: 0
                from: 0
                to: 100
                stepSize: 10
                value: 50
                onValueModified: modified++
            }
            Field { id: otherField }
            KeyCombo { id: keys }
            ToggleLabel { id: pillLabel; text: "Transcribing" }
            QQC2.Label { id: pillRegular; text: "Transcribing" }
            ActionButton { id: quietDelete; tone: "dangerQuiet"; text: "Delete"; icon.name: "edit-delete-symbolic" }
            RowText { id: rowIcon; title: "Row"; iconName: "configure-symbolic" }
            Item { Layout.preferredHeight: 1600 }
        }
    }

    // A page that overflows: the scroll bar shows up.
    Item {
        x: 700
        width: 360
        height: 240
        SurrPage {
            id: longPage
            anchors.fill: parent
            title: "Long page"
            Repeater {
                model: 30
                delegate: HelpText {
                    required property int index
                    text: "Line " + index + " of a text that wraps according to the available width of the column."
                }
            }
        }
    }

    ConfirmDialog {
        id: plainDialog
        property int accepts: 0
        property int rejects: 0
        title: "Transcribe again?"
        confirmText: "Transcribe again"
        confirmTone: "primary"
        onAccepted: accepts++
        onRejected: rejects++
    }
    ConfirmDialog {
        id: dangerDialog
        property int accepts: 0
        property int rejects: 0
        title: "Delete?"
        onAccepted: accepts++
        onRejected: rejects++
    }
    // Only for measuring: the padding test does not touch the others' counters.
    ConfirmDialog {
        id: layoutDialog
        title: "Delete this record?"
        message: "The text and the recording are removed from disk. This cannot be undone."
    }

    // The glow that follows the mouse, over an opaque black background, inside
    // the test window (the snapshot clips to the window).
    Rectangle {
        id: spotBox
        x: 420
        y: 360
        width: 200
        height: 100
        color: "black"
        Spotlight {
            id: spotItem
            anchors.fill: parent
            radius: 14
            edge: 1.5
            tint: "#ffffff"
            strength: 0.6
            edgeStrength: 1
            pointX: 100
            pointY: 0
            active: true
        }
    }

    TestCase {
        name: "Components"
        when: windowShown

        function divider(row) {
            return findChild(row, "rowDivider")
        }

        // Each case starts from the same place: a failure does not contaminate the next.
        function init() {
            rowA.visible = false
            sw.checked = false
            seg.last = null
            combo.currentIndex = 0
            stepper.value = 50
            stepper.modified = 0
            sv.contentItem.contentY = 0
            wait(50)
        }

        function test_dividerOnlyBetweenVisibleRows() {
            verify(!divider(rowB).visible, "B is the first visible: no divider")
            verify(divider(sw).visible, "the switch comes after B: with divider")
            rowA.visible = true
            wait(50)
            verify(!divider(rowA).visible, "A is the first again")
            verify(divider(rowB).visible, "B got the divider")
        }

        function test_wholeRowTogglesTheSwitch() {
            // Click on the text, away from the switch drawing.
            mouseClick(sw, 30, sw.height / 2)
            verify(sw.checked, "click on the title turned it on")
            sw.forceActiveFocus()
            keyClick(Qt.Key_Space)
            verify(!sw.checked, "Space turned it off")
        }

        function test_segmentedReturnsTheValue() {
            mouseClick(seg, seg.width * 5 / 6, seg.height / 2)
            compare(seg.last, "c")
            mouseClick(seg, seg.width / 2, seg.height / 2)
            compare(seg.last, "b")
        }

        function test_wheelScrollsThePageAndChangesNoValues() {
            const flick = sv.contentItem
            mouseWheel(combo, 10, combo.height / 2, 0, -120)
            mouseWheel(stepper, 10, stepper.height / 2, 0, -120)
            wait(400)
            compare(combo.currentIndex, 0, "the wheel did not change the combo")
            compare(stepper.value, 50, "the wheel did not touch the number")
            compare(stepper.modified, 0)
            verify(flick.contentY > 0, "the page scrolled: " + flick.contentY)
        }

        function test_wrappingLeavesNoLoneWord() {
            // The last word goes with the one before it, and a one-letter word
            // with the next: only spaces become non-breaking.
            const nb = " "
            compare(Brand.typeset("Pick a style, a color, a theme, a size and a place."),
                    "Pick a" + nb + "style, a" + nb + "color, a" + nb + "theme, a" + nb + "size and a" + nb + "place.")
            compare(Brand.typeset("Start"), "Start")
            compare(Brand.typeset(""), "")
            const sentence = "The notice that shows on screen while you dictate."
            compare(Brand.typeset(sentence).replace(/ /g, " "), sentence)
        }

        function test_headerGlowFollowsTheIcon() {
            // Settings.qml draws the glow behind the page, outside its clip, at
            // the center of the header icon: the page says where it is, already
            // accounting for scrolling, and its diameter (zero without an icon).
            compare(longPage.glowSize, 0, "no icon, no glow")
            longPage.iconName = "input-keyboard-symbolic"
            longPage.flickable.contentY = 0
            waitForRendering(longPage)
            const icon = Math.round(Kirigami.Units.gridUnit * 3)
            fuzzyCompare(longPage.glowSize, icon * 2.4, 0.01)
            fuzzyCompare(longPage.glowCenter.x, Math.round(Kirigami.Units.gridUnit * 1.6) + icon / 2, 1)
            fuzzyCompare(longPage.glowCenter.y, Math.round(Kirigami.Units.gridUnit * 0.5) + icon / 2, 1)
            const still = longPage.glowCenter.y
            longPage.flickable.contentY = 40
            fuzzyCompare(longPage.glowCenter.y, still - 40, 0.01)
            longPage.flickable.contentY = 0
            longPage.iconName = ""
            compare(longPage.glowSize, 0)
        }

        function test_numberOnlyReportsUserChanges() {
            stepper.value = 30
            compare(stepper.modified, 0, "a change from code does not count")
            const spin = findChild(stepper, "spin")
            verify(spin !== null)
            mouseClick(spin, spin.width - 8, spin.height / 2)
            compare(stepper.value, 40)
            compare(stepper.modified, 1)
        }

        function test_typedNumberCountsWhenLeavingTheField() {
            const spin = findChild(stepper, "spin")
            spin.forceActiveFocus()
            spin.contentItem.selectAll()
            keyClick(Qt.Key_7)
            keyClick(Qt.Key_0)
            compare(stepper.modified, 0, "still typing")
            otherField.forceActiveFocus()
            compare(stepper.value, 70)
            compare(stepper.modified, 1, "confirmed on losing focus")
        }

        function test_segmentedMovesWithArrows() {
            mouseClick(seg, seg.width / 6, seg.height / 2)
            compare(seg.last, "a")
            keyClick(Qt.Key_Right)
            compare(seg.last, "b", "right arrow picks the next one")
            seg.value = "b"
            keyClick(Qt.Key_Left)
            compare(seg.last, "a")
        }

        function test_shortcutWithPlusBecomesTwoKeys() {
            compare(keys.keys("Ctrl++"), ["Ctrl", "+"])
            compare(keys.keys("Meta+Shift+D"), ["Meta", "Shift", "D"])
            compare(keys.keys("Pause, Meta+D"), ["Pause"])
            compare(keys.keys(""), [])
        }

        function test_enterInTheDialog() {
            plainDialog.open()
            tryCompare(plainDialog, "opened", true)
            keyClick(Qt.Key_Return)
            tryCompare(plainDialog, "visible", false)
            compare(plainDialog.accepts, 1, "Enter confirmed the ordinary action")

            dangerDialog.open()
            tryCompare(dangerDialog, "opened", true)
            keyClick(Qt.Key_Return)
            tryCompare(dangerDialog, "visible", false)
            compare(dangerDialog.accepts, 0, "Enter never deletes")
            compare(dangerDialog.rejects, 1)
        }

        // The footer of a T.Dialog sticks to the bottom edge. The buttons must
        // have the same padding on the right and bottom, and so must the gap
        // to the content: before 0.7, the red button touched the edge (0 px
        // below, 36 px above).
        function test_dialogButtonsHaveEqualPadding() {
            layoutDialog.open()
            tryCompare(layoutDialog, "opened", true)
            const row = layoutDialog.footer.children[0]
            const surface = layoutDialog.background
            const p = row.mapToItem(surface, 0, 0)
            const below = surface.height - (p.y + row.height)
            const right = surface.width - (p.x + row.width)
            const content = layoutDialog.contentItem.mapToItem(surface, 0, 0)
            const gap = p.y - (content.y + layoutDialog.contentItem.height)
            const step = layoutDialog.padding
            // Close before checking: left open, the dimmed backdrop would ruin
            // the following tests if this one failed.
            layoutDialog.close()
            tryCompare(layoutDialog, "visible", false)
            verify(Math.abs(below - step) <= 1, "bottom padding " + below + ", the step is " + step)
            verify(Math.abs(right - step) <= 1, "right padding " + right + ", the step is " + step)
            verify(Math.abs(gap - step) <= 1, "gap to the content " + gap + ", the step is " + step)
        }

        function test_scrollBarDoesNotStealWidth() {
            const flick = longPage.contentItem as Flickable
            tryVerify(() => flick.contentHeight > flick.height, 2000, "the page overflows")
            const bar = longPage.QQC2.ScrollBar.vertical
            verify(bar.visible, "the scroll bar shows up")
            compare(longPage.availableWidth, longPage.width, "the content uses the whole width")
        }

        function test_comboMovesWithArrows() {
            combo.forceActiveFocus()
            keyClick(Qt.Key_Down)
            compare(combo.currentIndex, 1)
            keyClick(Qt.Key_Up)
            compare(combo.currentIndex, 0)
        }

        function test_checkedPillDoesNotChangeWidth() {
            pillLabel.strong = false
            const off = pillLabel.implicitWidth
            pillLabel.strong = true
            compare(pillLabel.implicitWidth, off, "checking does not change the width")
            // The reservation is needed: bold is wider than regular.
            verify(pillRegular.implicitWidth < off, "regular " + pillRegular.implicitWidth + " x reserved " + off)
            pillLabel.strong = false
        }

        // A red "Delete" on every History card competed with the dictated text:
        // at rest it has its neighbors' text, and the red stays on the trash
        // can; it lights up entirely when the action is about to happen.
        function test_quietDeleteLightsUpWithFocus() {
            const dark = quietDelete.dark
            verify(Qt.colorEqual(quietDelete.foreground, Brand.text(dark)),
                   "at rest, the neighbors' text: " + quietDelete.foreground)
            verify(Qt.colorEqual(quietDelete.iconColor, Brand.danger(dark)),
                   "the trash can stays red: " + quietDelete.iconColor)
            quietDelete.forceActiveFocus(Qt.TabFocusReason)
            verify(quietDelete.visualFocus, "keyboard focus")
            verify(Qt.colorEqual(quietDelete.foreground, Brand.danger(dark)),
                   "with focus, all red: " + quietDelete.foreground)
            quietDelete.focus = false
            verify(Qt.colorEqual(quietDelete.foreground, Brand.text(dark)), "without focus, it goes back")
        }

        function test_rowIconReadsOverTheLittleSquare() {
            const tints = Brand.hues.map(pair => pair[1]).concat(Brand.hues.map(pair => pair[0]))
                .concat([Brand.teal, Brand.violet])
            const ratio = c => CapsuleTokens.contrast(CapsuleTokens.luminance(CapsuleTokens.toRgb(c)),
                                                      CapsuleTokens.luminance(CapsuleTokens.toRgb(rowIcon.tile)))
            const failures = []
            for (const dark of [false, true]) {
                rowIcon.dark = dark
                const need = dark ? 4.5 : 3.0
                const states = [Brand.success(dark), Brand.warning(dark), Brand.danger(dark), Brand.accent(dark)]
                for (const tint of tints.concat(states)) {
                    rowIcon.tint = tint
                    const r = ratio(rowIcon.glyph)
                    if (r < need - 0.005) {
                        failures.push((dark ? "dark " : "light ") + tint + ": " + r.toFixed(2))
                    }
                }
            }
            verify(failures.length === 0, failures.join("; "))
        }

        // The glow is drawn with the shape of the card. Before, a straight clip
        // 6 px inside the edge cut the glow, and the cut showed up as a square
        // when the mouse got close to the edge.
        function test_glowReachesTheEdgeAndRespectsTheCorner() {
            spotItem.pointX = 100
            spotItem.pointY = 0
            let img = grabImage(spotBox)
            verify(img.pixel(100, 3).r > 0.25, "lit just below the top edge: " + img.pixel(100, 3).r)
            spotItem.pointX = 2
            spotItem.pointY = 2
            img = grabImage(spotBox)
            compare(img.pixel(1, 1).r, 0, "nothing lit outside the rounded corner")
            verify(img.pixel(8, 8).r > 0.25, "lit inside the corner: " + img.pixel(8, 8).r)
        }
    }
}
