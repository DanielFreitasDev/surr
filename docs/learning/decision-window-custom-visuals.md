---
name: The settings window has its own look, on QtQuick.Templates
description: palette in Brand.js and own controls (Templates) with the banner's identity; no FormCard, no singleton, no dynamic scope.
type: project
category: decision
date: 2026-12-01
updated: 2026-12-02
---
Since 2026-12-01 the Settings window does not use the Kirigami Addons look
(FormCard): it has its own palette and controls in `src/qml/components/`, with
the README banner's identity, and follows the system's light/dark.

**Problem/Context:** Daniel found the window "very ugly" and asked for something
"beautiful, modern, state of the art, delicate, with effects", like the web apps
he makes. FormCard only lets you change color and spacing; the controls' drawing
is Breeze's (`org.kde.desktop`).

**Decisions and why:**
- **Controls on `QtQuick.Templates` (T.Switch, T.ComboBox, T.SpinBox…):**
  behavior, keyboard and accessibility come from Qt; the drawing is ours. A
  whole QQC2 style (swapping `QT_QUICK_CONTROLS_STYLE`) would also touch the
  internal controls of Kirigami and the dialogs — a risk with no gain.
  **Exception: the text fields** (`Field.qml`, and through it password and
  search) inherit the `org.kde.desktop` style's `QQC2.TextField` and swap only
  the drawing: that is where the right-click menu (Paste) and the "undo" turned
  off in a password field come from. A plain `T.TextField` lost both (a finding
  of the independent review of 2026-12-01). `TextArea` likewise
  (`GrowingTextArea`).
- **Palette in `Brand.js` (`.pragma library`), each component with
  `dark: Brand.isDark(Kirigami.Theme.backgroundColor)`:** a QML singleton would
  require `import surr`, which `verify.sh`'s `qmllint` does not resolve (it runs
  on the sources, without the build path); dynamic scope (`root.tokens`) would
  break the component outside the window, as in the `GrowingTextArea` test.
  Popups come out right for free: each one computes its own `dark`.
- **2 to 4 short options become a segmented control** (language, accelerator,
  key mode, history filter); the transcription service became three cards.
- **The mouse wheel scrolls the page** over combo, number and slider
  (`wheelEnabled` false, the template's default). The old `NoWheelComboBox`
  swallowed the wheel and the page stopped scrolling.
- **Automatic rule between rows** (`RowDivider`): it appears only if there is a
  visible row before it; the condition repeated in each separator is gone.
- **Floating action bar over the page:** that is why the page scrolls to the
  item that receives focus (`SurrPage.revealFocus`) — without it Tab hid
  controls behind it. Its glass is almost opaque on light (0.92): at 0.68, the
  styles gallery's dark stage left the bar gray and blotchy (60 levels of
  variation in the background; with 0.92, 15). On dark, 0.72 is enough: what
  passes underneath is dark too (`7ac8ee2`).
- **Typographic line breaking** (`Brand.typeset`) in the subtitle and the
  descriptions: a non-breaking space before the last word and after a
  one-letter word, so no word is left alone on the last line (`97cc88e`).
- **Animations by `Kirigami.Units` durations** (they follow Plasma's speed; in
  "instant" the long one is worth 1 ms). The animated background only runs with
  the window in focus and someone touching it; 40 s idle, it settles.
- **Focus ring only with the keyboard** (like the web's `:focus-visible`):
  controls use `visualFocus`; the side list, which is not a Control, uses the
  modality recorded at the root (Tab climbs to it; a click resets it). Without
  this, the focus the window gives the list on activation lit the ring on
  opening.
- **The shortcut key comes from the daemon** (`refreshShortcut`, async D-Bus,
  `triggerDescription`): never a guess of "Pause". That is why `surr-snapshot`
  runs without a session bus (a photo cannot depend on the daemon running) and
  gained `--shortcut KEY` for the captures.

**How to apply:** a new control in the window goes in `src/qml/components/`,
with `dark` and colors from `Brand.js`; a new page inherits from `SurrPage` and
uses `SectionTitle` + `Card` + rows (`SettingRow`, `SwitchRow`, `ActionRow`).
No raw `QQC2.ComboBox`/`SpinBox`: they lose the look and go back to fighting the
wheel.

**Evidence:** `tests/qml/tst_components.qml` (ctest `qmlcomponents`, 11 cases;
each went red with the corresponding mutation: wheel accepted, rule never
visible, `onValueChanged` in place of `onValueModified`, label in place of the
value, click on the text blocked, "Ctrl++" naively split, dialog always
focusing Cancel, segmented control without arrows); `surr-snapshot` with no
warning in both themes; qmllint `-W 0`; independent review (opus) with no
option, key or action lost on any of the 10 pages.
