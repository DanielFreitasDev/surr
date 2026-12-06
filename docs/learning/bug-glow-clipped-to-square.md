---
name: The glow that follows the mouse showed up clipped to a square
description: a rectangular clip, or a shape that ends before the gradient reaches zero, leaves a straight edge on the glow; draw the gradient with the exact shape and let it reach zero inside it. This also applies to the page's clip (the header glow lives in the window).
type: project
category: bug
date: 2026-12-01
updated: 2026-12-02
---
A glow is never cut by a `clip` nor drawn in a shape that ends before the
gradient reaches zero: both leave a visible straight edge.

**Problem/Context:** on the cards of the Transcription page, with the mouse
near the edge, the glow that follows the pointer showed a "square" (screenshot
from Daniel on 2026-12-01).

**Cause:** the glow (a radial gradient in a square) sat inside an
`Item { clip: true }` 6 px in from the edge, so as not to touch the rounded
corners. Near the edge, the straight cut showed. In the screenshot's pixels,
the card color (`201f31`) jumped straight to the glow (`32415b`) between one
row and the next.

**Solution:** `Spotlight.qml` draws the glow with the card's own shape
(`PathRectangle` with `radius`), and the radial gradient centered on the mouse
fades out by itself. The border lights up as a ring: two rounded rectangles in
the same `ShapePath`, with `fillRule: ShapePath.OddEvenFill`. It works the same
in software.

**The same trap in an elliptical glow:** a circular `RadialGradient` inside a
flattened pill or ellipse ends before reaching zero at the top and bottom
edges. The Aurora capsule's aura showed that straight band. The way out is to
draw the gradient in a square, with `centerRadius` equal to half a side (it
reaches zero at the inscribed circle), and flatten it with `transform: Scale`.

**The clip can belong to a parent, and the background continues behind it:**
the glow behind each page's header icon (2.4 times the square) went past the
top edge of the page, which clips everything (`clip` and `layer.enabled` on
`SurrPage`, because of the cards' shadow). The aurora and the grid continue
behind the title strip, so the cut was a straight line in the middle of the
background (a step of 10.6 levels in dark and 14.7 in light; "fresh eyes"
review of 0.7). The way out was for the page to report the center and diameter
(`glowCenter`, `glowSize`) and for the window to draw the glow behind it,
outside the clip, together with the aurora, following the entrance and the
scroll (1.6 and 2.0 levels). Smaller, the glow fit but became an outline;
moved down, a colored shadow.

**How to apply:** a glow is a gradient that ends at alpha 0 inside the shape
where it is drawn and inside every parent that clips. If the background
continues beyond the clip, draw the glow on the background layer. To check,
zoom into the pixels at the edge of the glow.

**Evidence:** `tst_components.qml`, case
`test_glowReachesTheEdgeAndRespectsTheCorner`. It goes red with the 6 px clip
(it read 0 just below the edge) and with square corners (it read 0.996 outside
the corner). The header one: `7ba3816`, case `test_headerGlowFollowsTheIcon`,
and the alternatives in `build-design/f7/brilho/`.
