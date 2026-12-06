---
name: README screenshots — tools/design/readme.sh, in the nested KWin and at scale 2
description: since 0.7 the five images come from one command, in the nested KWin (gray text), at scale 2 and in both themes; the capsule with a transparent background, the window on a card with the stage. inkscape still checks the SVGs.
type: project
category: gotcha
date: 2026-10-28
updated: 2026-12-02
---
Since 0.7, the images in `docs/assets/` come from `tools/design/readme.sh
<folder>` (1 min 18 s), without touching the screen or the session: everything
runs in a nested KWin at scale 2, and only after looking is it copied to
`docs/assets/`.

**Problem/Context:** the 0.4 images came from an Xvfb at scale 1: text with the
subpixel color fringe (78 % of the pixels of a History row with chroma above
40), thumbnail bars off the grid, and only the dark theme on the capsule.

**Why it matters:** the README is seen on any screen and in both GitHub themes.
On KWin's virtual output the text comes out in shades of gray (it does not
report subpixel) and is clean on any screen.

**How to apply:**
- The capsule comes from the QML itself (`tools/design/tst_readme.qml`),
  photographed over black and over white; `readme.py` takes the exact
  transparent background from there and refuses the image if the two photos
  differ beyond the background. That is why the capsule stays still
  (`live: false`).
- The window comes from `surr-snapshot --samples --no-notice --shortcut Pause
  --hold` (invented data), photographed by KWin with the shadow and the blur, on
  a card with the stage behind it. A transparent background does not work for
  it: the sidebar is translucent, and the GitHub page would show through it.
- No personal data: `surr-snapshot` runs on a temporary XDG, and the History
  phrases are invented.

**Evidence:** `a1e21d2` (the generator); measurements and alternatives in F6.2 of
`docs/design/PLAN.md`.

## Before (until 0.5), preserved

<!-- Migrated from the old LEARNING.md on 2026-11-30 (plan 0.2, F1.4), with the original text preserved below. -->

### 2026-10-28 — README screenshots: capsule through `--preview`, window through `spectacle -a`

**Category:** Environment, dependency or library gotchas

**Problem/Context:** The images in `docs/assets/` had to show the real capsule
and window, without exposing the rest of the screen or any address or key.

**Solution or insight:**

- Capsule: `surr --preview` in the background and `spectacle -b -n -f -o s.png`
  every ~1 s. The whole screen (3 monitors, 5760×1080) stays out of the
  repository; only the 322×60 crop with a rounded mask
  (`magick ... -compose CopyOpacity`) goes in, on a transparent background.
- Window: `surr --settings` and `spectacle -b -n -a -e` (active window, no
  decoration). With the service on Groq, the *Address* field does not even show.
- `inkscape file.svg -o file.png` serves to check the SVGs before GitHub. That is
  how a disappearing gradient showed up: on a straight line the box has zero
  height, and the gradient in `objectBoundingBox` is not drawn. The way out is
  `gradientUnits="userSpaceOnUse"`.

**Why it matters:** On Wayland no program can capture the screen "from outside"
without the portal, but `spectacle` is KDE's own and captures directly. And the
tight crop is what keeps the other monitors' content from leaking.
