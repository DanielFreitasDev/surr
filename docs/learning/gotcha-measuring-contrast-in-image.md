---
name: Measuring text contrast in an image has four traps
description: the smoothed edge and the subpixel fringe look like background, glow copies look like faded text and a blink catches the off phase; tst_contrast.qml works around all four.
type: project
category: gotcha
date: 2026-12-02
updated: 2026-12-02
---
Text contrast measured in an image compares the declared text color with what is
drawn behind it, row by row; the background of each row is the median of the
pixels within 5 % of the largest ink × pixel ratio, not the worst pixel.

**Problem/Context:** `tools/capsules/tst_contrast.qml` measures 10 styles × 2
themes × 4 wallpapers × the phases with text, in software and on the GPU (1552
measurements). The traps, all in the tool's header:
1. the worst pixel of a group is the letter's smoothed edge, not the background;
2. a row that is almost all stroke (the bold "INIT") gives the subpixel fringe
   in place of the body;
3. the glow of Neon and Terminal generates copies of the text that look like
   faded text: only the most opaque of each group is measured;
4. a blink can be photographed in the off phase: the still scene is measured,
   like the thumbnail.

**Why it matters:** without this, the tool fails correct styles or approves
wrong ones. With it, it found a real defect: in the light Terminal, the glass
line darkened the row and the labels were at 4.3–4.4:1.

**How to apply:** a contrast measurement from an image uses the tool or the same
method. The measured table is in `docs/design/VISUAL-SYSTEM.md`. Measure on the
GPU and in software: translucent glass comes out darker on the GPU over a dark
wallpaper (the notice signal on the light Glass was 3.08:1 in software and
2.69:1 on the GPU, over the black wallpaper).

**Evidence:** `4cab75b` (the tool), `723001b` (the fixed Terminal, proven red
with it), `3b68ab3` (the Glass, found only on the GPU).
