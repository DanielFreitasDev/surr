---
name: A multi-line box grows with the text; the page does the scrolling
description: a fixed-height TextArea hid the end of the list with no bar; the box grows (GrowingTextArea) and the page follows the cursor.
type: project
category: decision
date: 2026-12-01
---
A multi-line text box in Settings uses `GrowingTextArea`: a minimum height given
by the caller (`Layout.minimumHeight`), no maximum, and the page scrolls to the
cursor while typing.

**Problem/Context:** The Custom words, the Replacements and the prompt editor
had a fixed `Layout.preferredHeight`. A QQC2 `TextArea` outside a `ScrollView`
does not scroll by itself nor show a bar: past the limit, the end of the list
disappears (Daniel's report; a snapshot showed up to "Term4" of 15 lines).

**Why it matters:** Two ways out were weighed. A bar inside the box puts one
scroller inside another (the page already scrolls): the mouse wheel gets stuck
in the box, the same reason as `NoWheelComboBox`. Growing is what Kirigami
Addons 6's own `FormCard.FormTextAreaDelegate` does (no fixed height nor bar of
its own); we do not use it because it has no minimum height and does not follow
the cursor. Without following the cursor, typing at the end of a long list
throws the cursor below the visible area.

**How to apply:** A new editable multi-line box goes in as `GrowingTextArea`,
never a `TextArea` with a fixed height. To find the page, climb the parents with
`item as Flickable` and a typed function (`: Flickable`): `instanceof` and an
untyped `let` make `qmllint` flag `contentY`/`contentHeight` on `QQuickItem`
(`qml` check red, measured).

**Evidence:** `src/qml/pages/GrowingTextArea.qml`;
`tests/qml/tst_growingtextarea.qml` (ctest `qmlcomponents`) fails at "the page
scrolled" with the following removed; `surr-snapshot --samples --pages
vocabulary` shows the whole list; `verify.sh` rc 0 on 2026-12-01.
