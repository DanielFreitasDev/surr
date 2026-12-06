---
name: Pitfalls when designing a capsule style
description: fractional measures and small shapes in the software renderer, ShadowedRectangle border, FINAL property, outlined waves and an uncompressed spectrum.
type: project
category: gotcha
date: 2026-12-01
updated: 2026-12-02
---
What cost time to the ten 0.4 styles. The capsule runs on the GPU in the daemon,
but `surr-snapshot` and the package test draw **in software**, and a style has to
come out right in both.

- **`font.pixelSize` only accepts an integer.** With 13.5, the whole style does
  not load ("int expected"), and the error only shows up at load time.
- **A fractional measure in software falls on the pixel grid.** 2.5 px bars came
  out as 2 and 3 px. A glyph assembled with a `Rectangle` smaller than 1 px
  became another letter: the "i" became "l". Use integer measures, and glyphs
  with `Shape`.
- **A small circle with a gradient comes out octagonal in software** when it is
  a `Rectangle` with `gradient` and `radius`. Use `Shape` with
  `PathRectangle { radius }`.
- **`Kirigami.ShadowedRectangle` paints the border over the shadow**, not over
  the body. A translucent border lets the background leak in a light ring. Use a
  border color already mixed with the body; Classic uses
  `rgba(0.225, 0.225, 0.243, 0.99)`.
- **`left` is a FINAL property of `Item`.** `property real left` gives "Cannot
  override FINAL property", and `qmllint` does not flag it.
- **Overlapping outlined waves become a white "wire"** where they cross, on the
  middle line. The volume comes from a gradient, without an outline (Wave style).
- **A synthesized spectrum with taller bass** needs compression (power 0.8),
  otherwise the treble ends up 2 to 3 px.
- **A width that depends on the text's `implicitWidth`** can cause a binding loop
  when the font changes between phases: give the time a fixed width (Glass
  style).
- **Stopped clock in the thumbnail:** with `live: false`, zero the step clock.
  Otherwise the still frame catches an ugly instant, like Terminal's blanked
  cursor.
- **A shadow made of a vertical-only gradient reads as a slab.** Aurora, Wave and
  Spectrum had a strip with straight sides under the pill (11.6-level step
  between neighbors). Use the two token layers in a `ShadowedRectangle`; under a
  translucent body, with `color: "transparent"` (the shadow shows beneath the
  body too, and an opaque body would swap the background the glass lets
  through).
- **A state tone also needs a floor in the translucent style.** The tone's 3:1
  floor holds over the solid body; over glass, and even more on a badge tinted
  with the tone itself, the background is darker. Glass took the notice's amber
  to 2.69:1 on the black wallpaper, on the GPU (in software, 3.08). Take the tone
  to the floor against the worst background where it is drawn (`atLeast`).

**How to apply:** design with integer measures and run the lab in software before
calling the style done (`AGENTS.md`, commands).

**Evidence:** reports from the four agents who wrote the styles and the lab's
contact sheets, on the GPU and in software (2026-12-01). The shadow and the tone
floor: `f31d753` and `3b68ab3` (2026-12-02).
