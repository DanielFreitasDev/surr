---
name: A ScrollView's child needs availableWidth, not parent.width
description: inside a ScrollView the child binds to availableWidth; with the window width the scrollbar covers the right margin.
type: project
category: gotcha
date: 2026-08-31
---
<!-- Migrated from the old LEARNING.md on 2026-11-30 (plan 0.2, F1.4), with the original text preserved below. -->

### 2026-08-31 — A `ScrollView`'s child needs `availableWidth`, not `parent.width`

**Category:** Environment, dependency or library gotchas

**Problem/Context:** In the settings window, the buttons on the right edge
(*Delete*, *Change shortcut…*, *Authorize…*) touched the scrollbar, even though
the layout had `Layout.rightMargin: root.pad` (18px) on all the items. The margin
existed; what was missing was room for it.

`Settings.qml` did `ColumnLayout { width: root.width }` inside the `ScrollView`.
Measured at run time, with the window at the default size:

```
width= 640   availableWidth= 619   rightPadding= 21   vbarW= 21
```

The `ScrollView` puts the vertical bar's width into its own `rightPadding`, and
that is what separates `width` from `availableWidth`. Binding the column to
`root.width`, it went up to 640, the last 21px stayed under the bar, and the real
room on the right became 18 − 21 = **−3px**.

**Solution or insight:** Inside a `ScrollView`, the child binds to
`availableWidth`, never to the window width:

```qml
ScrollView {
    id: scroller
    contentWidth: availableWidth
    ColumnLayout { width: scroller.availableWidth }
}
```

Note that `contentWidth: availableWidth` **was already there** and did not solve
it: it governs the `Flickable`, not the child item's width — QQC2 does not bind
the child on its own. They are two distinct bindings, and it is easy to see the
first and think the second came along.

**Why it matters:** The symptom looks like "margin missing" and leads to
fiddling with `pad` — which only makes it worse, because the problem is the
column being too wide, not the margin too narrow. And measuring is how to
decide: if `rightPadding` equals the bar's width, the discount exists and the
fix is to swap the binding; if it is 0, the style does not reserve room and the
bar would have to be discounted by hand.
