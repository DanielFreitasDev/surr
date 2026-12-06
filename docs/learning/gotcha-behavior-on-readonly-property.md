---
name: A Behavior on a readonly property takes the whole component down
description: "Invalid property assignment … read-only" at runtime; the type becomes "unavailable" for whoever uses it, and qmllint does not flag it.
type: project
category: gotcha
date: 2026-12-01
---
`Behavior on x` requires `x` to be writable. On a `readonly` property, QML
refuses when loading — and every page that uses the component pays for it.

**Problem/Context:** the `SliderControl`'s handle had
`readonly property real size: …` and `Behavior on size { … }`. `qmllint -W 0`
passed clean; `surr-snapshot` flagged
`SliderControl.qml:68:9: Invalid property assignment: "size" is a read-only
property` and, on the pages, `Type SliderControl unavailable`: Vocabulary and
Audio without the control.

**Why it matters:** the lint does not catch it, and the symptom shows up far from
the cause (on the page, as an unavailable type). Without the `qml` check
(snapshots with no warning), the page would have come out broken.

**How to apply:** a property animated by a `Behavior` is a `property`, never a
`readonly property`. A new component is only considered done after
`surr-snapshot` with no warning, not just the lint.

**Evidence:** `surr-snapshot --samples` failed with the 4 warnings above on
2026-12-01; it passed after switching to `property real knobSize`. Minimal
reproduction in `qmltestrunner` (Qt 6.10.2): `readonly property real size` +
`Behavior on size` → `compile()` fails with the same message;
`property real size` (the same name, writable) + `Behavior` loads and animates
— the problem is the `readonly`, not the name.
