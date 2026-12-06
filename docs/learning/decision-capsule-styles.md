---
name: The capsule has styles, and the daemon and the window draw the same one
description: CapsuleView translates the state and loads the style; each style only draws; the capsule window is bigger than the capsule, with a 24 px margin and the margin discounted.
type: project
category: decision
date: 2026-12-01
---
The 0.4 capsule has ten styles, color, size and position. The architecture:

- `src/qml/capsules/CapsuleView.qml` translates the C++ state (an integer) into
  phase, text and color, and loads the style through a `Loader`. `Overlay.qml`
  (the root of the daemon's window) is just a `CapsuleView`.
- Each style (`Capsule*.qml`) only draws and inherits the contract of
  `CapsuleStyle.qml`. The catalog lives in `Styles.js`.
- The Capsule page in Settings uses the same `CapsuleView`, with a simulated
  voice. "See on screen" runs `surr --preview --capsule-*` in another process,
  because layer-shell applies to the whole process.

**Why:** a separate preview would lie. With the same item, what the user picks
in the window is what appears on screen, and `surr-snapshot` and the lab test
exactly what the daemon shows.

**The window is bigger than the capsule** (560 × 144 at medium):
- **Margin:** the capsule sits 24 px from the window edge on the screen side,
  and the glow and shadow fade out inside it. With the previous 8 px, every
  larger glow hit the window edge and became a straight cut.
- **Offset:** layer-shell receives the margin minus that 24 px. The capsule is
  always 74 px from the bottom edge (or 48 from the top), at any size.
- **Size and position:** they recreate the surface, so they only change while
  the capsule is hidden. Style and color apply immediately.
- **The sizes are scales:** text and shapes stay sharp. That is why text never
  goes through `layer`/`MultiEffect`, which would be blurry at Large.
- **Shadow:** Classic swapped the `MultiEffect` shadow (which copied the text
  into a texture) for `Kirigami.ShadowedRectangle`. It came out identical to the
  old one, because the opacity and the border reproduce the double painting of
  the old technique.

**How to apply:** a new style follows `AGENTS.md` (conventions) and the rules in
`CapsuleStyle.qml`. Before building, prove it in the lab
(`tools/capsules/tst_lab.qml`), on the GPU and in software, on both backgrounds.
The pitfalls already paid for are in `gotcha-pitfalls-designing-capsule-style.md`.
