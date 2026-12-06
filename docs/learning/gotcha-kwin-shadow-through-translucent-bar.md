---
name: The KWindowShadow shadow shows through the translucent part of the window
description: KWin paints the shadow after the blur and before the window; the corner tile that slips under the sidebar became a dark square. The shadow is zero inside the window shape, and the side comes from a row outside the arc.
type: project
category: gotcha
date: 2026-12-02
---
**What was seen.** In the nested KWin capture (8× magnifier), each left corner of
the Settings window had a darker 12 × 12 px square, in both themes
(`build-design/f5/sombra-janela/lupa-antes-cantos.png`).

**Why.** The KWindowShadow corner tiles slip `radius` px under the window, so
the shadow shows behind the rounded corners (which are transparent). KWin
paints, in this order: the blur behind the window, its shadow and the surface.
The sidebar is translucent (alpha 0.70 in light, 0.74 in dark, so the blur shows
through), so the shadow that continued underneath it showed through it, cut
straight at the tile edge.

**Fix (`src/ui/WindowShadow.cpp`).** The shadow is multiplied by
`1 − window coverage`, computed from the distance to the rounded rectangle, with
the soft edge of the arc per physical pixel: zero inside, full outside. This is
what Breeze does in its decoration (`CompositionMode_DestinationOut`).

**Second gotcha, in the same code.** A shadow with a downward offset has its top
arc lower than the window's. If the tile image is that of a minimal window of
`2r + 1` px, the row that becomes the side (1 px, which KWin stretches) falls
**inside the arc** of the offset layer, and the side comes out lighter than it
should, suddenly thickening near the bottom corner. The minimal window needs a
height of `2r + 1 + offset`, and the middle row sits at `offset + r`.

**How it is guaranteed.** `WindowShadowTest` assembles the eight tiles as KWin
does and compares them with the shadow computed directly for a 300 × 200
window, at scales 1 and 2 (at most 1 level of difference). Planting the old
middle row, the difference rises to 8–10 levels; removing the mask, shadow
shows under the window. Both go red.

**Applicability.** Every client-side shadow (KWindowShadow) on a window with any
translucent part, and every offset shadow cut into tiles.
