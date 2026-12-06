---
name: The T.Dialog footer hugs the edge, and a popup picture waits for opened
description: the T.Dialog footer sits outside the padding, flush with the bottom edge; and a picture taken after a fixed wait caught the dialog mid-entrance (67% of the pixels different).
type: project
category: gotcha
date: 2026-12-02
---
Two facts about `T.Dialog`: the `footer` does not receive the `padding`, sits
flush with the bottom edge and needs its own inset; and the entrance animation
can last longer than a fixed wait, so the picture and the measurement wait for
`opened`.

**Problem/Context:** in the confirmation dialog, the buttons touched the bottom
edge: a 36 px gap above them, −1 px below (A24 of `docs/design/PLAN.md`). When
measuring, the component lab photographed the "open" state after a fixed 400 ms
and, on Xvfb, sometimes caught the dialog entering: two pictures of the same
version differed in 67% of the pixels, and an inset measurement came out wrong
because of it.

**Why it matters:** an inset measured on a picture from the middle of the
animation is a false number, and a design decision built on it is too.

**How to apply:** `ConfirmDialog.qml` uses a single step (the `padding`, 22 px)
at the top, on the sides, in the gap to the buttons and at the bottom
(`bottomPadding: padding` and the footer with an `implicitHeight` of buttons +
`padding`). A test or tool that photographs a popup: `tryCompare(popup,
"opened", true)` before the picture.

**Evidence:** `c763d93` (test `test_dialogButtonsHaveEqualPadding`, red on the
old version: "bottom inset 0, the step is 22"); `2babc96` (two consecutive
pictures now differ by 0 pixels).
