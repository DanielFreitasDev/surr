---
name: A bold state widens the label and pushes the neighbors
description: checking a pill thickened the text and widened it by 3–4 px in a Flow, pushing the neighbors; ToggleLabel always reserves the bold width.
type: project
category: gotcha
date: 2026-12-02
---
Text that turns bold in a state (checked, selected) changes width.
`ToggleLabel.qml` always reserves the bold width (`TextMetrics`) and centers the
text in it; the control does not grow on click.

**Problem/Context:** "Favorites only" and the Capsule's phase chips turn bold
when checked. Bold is 3–4 px wider: the pill grew on click and, in a `Flow`,
pushed its neighbors.

**Why it matters:** a layout jump on click looks like a defect and moves the next
target out of place. The visual system (`docs/design/VISUAL-SYSTEM.md`) asks for
states without a jump.

**How to apply:** a control whose text changes weight by state uses
`ToggleLabel`. The bold states of the sidebar, the combo, the segmented control
and the button were left as they were: fixed width or out of flow, they move
nobody.

**Evidence:** `ced617f`; test in `tests/qml/tst_components.qml`, proved red by
swapping the reservation for the regular text's width.
