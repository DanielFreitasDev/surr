---
name: The capsule draws at each size, in whole pixels, never with scale
description: the Loader enlarged the finished drawing (0.85 and 1.2) and the thumbnails used transform Scale, pushing the bars off the grid; now each style draws in unit with px(), and the test requires designWidth/designHeight.
type: project
category: decision
date: 2026-12-02
---
Each capsule style draws at the requested size: every measure goes through
`px()` (whole pixels at the `unit` scale), and neither `CapsuleView`, nor the
stage, nor the gallery enlarges the finished drawing. The gallery and the stage
pass their own `unit`.

**Problem/Context:** the Small (0.85) and Large (1.2) sizes were the Medium
drawing enlarged by the `Loader`'s `scale`, and the thumbnails used
`transform: Scale` (A02–A04 of `docs/design/PLAN.md`). Measured on Classic, on
the middle row of the bars: at Large, widths 3, 4, 4, 4, 3, 3… and steps 7, 7,
7, 8… → 4 on all and step 8; at Small, 3, 3, 2, 2… and steps 5, 6, 5… → 3 and
6. On the thumbnail in the 0.4 README image: widths 3, 3, 4, 3… and steps 5, 5,
6, 5… → 18 bars of 6 px every 12 px at scale 2.

**Why it matters:** "no pixelation" is an acceptance criterion of the
refinement. The colored fringe of the text at 1:1 is the system's subpixel and
follows its configuration; the defect was the text and geometry being scaled
after being drawn.

**How to apply:** a new style declares `designWidth`/`designHeight` and draws
everything with `px()`; no `scale` or `transform: Scale` in the capsule or the
thumbnail. The whole-measure test (`tests/qml/tst_capsules.qml`) requires both
on every style.

**Evidence:** `50e07b6` (`unit` and `px()` in the contract), `23debbc` (Classic,
measures above), `fb5e69a` (the provisional resource goes away; red test zeroing
Classic's width).
