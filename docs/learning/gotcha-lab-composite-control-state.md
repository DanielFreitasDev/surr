---
name: In the lab, a composite control's state is simulated on the child
description: hover in the middle of the segmented control hits the checked option (no hover background, on purpose) and forced focus on the root does not light a ring; aim at the option that receives the mouse and the Tab.
type: project
category: gotcha
date: 2026-12-02
---
A state photo of a control made of several buttons (the `Segmented`) simulates
the state on the child that receives it, not on the root.

**Problem/Context:** in `tools/design/tst_components_lab.qml`, the segmented
control's hover and focus came out the same as at rest, and the 0.7 "fresh eye"
review flagged it as a component defect.

**Cause:** the lab moved the mouse to the middle of the control, which is the
option already checked, and by design it gets no hover background. And it gave
focus to the root (an `Item`), which draws no ring: the ring belongs to the
option (`visualFocus`), and Tab takes the focus to the checked option's button
(a strong `focusPolicy` only on it).

**Solution:** on the segmented control, hover goes on the first (unchecked)
option and focus on the checked option's button. Both themes show the hover
background and the ring (`build-design/f7/segmentado/`).

**How to apply:** before calling a state that does not show up in the photo a
defect, check that the simulation hits the child that receives it in the real
window. A new composite control in the lab gets the same care.

**Evidence:** `2949594`.
