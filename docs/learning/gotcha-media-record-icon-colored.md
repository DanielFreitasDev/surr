---
name: Breeze's media-record-symbolic is colored and does not follow the theme in software
description: it is a link to the red media-record, without a ColorScheme class; only tinting by shader recolors it, which the software renderer does not have. PageGlyph draws the disc.
type: project
category: gotcha
date: 2026-12-02
---
Breeze's `media-record-symbolic` is not recolored when rasterized: it is a link
to `media-record.svg`, with the red `#da4453` baked in and without the theme
color class. `Kirigami.Icon` with `color` only tints it by shader (`isMask`),
which the software renderer does not have.

**Problem/Context:** the dot of the Capsule page (sidebar and header) came out
red in software, and red on orange in the header square (A14 of
`docs/design/PLAN.md`). On the GPU it looked right.

**Why it matters:** `surr-snapshot`, `verify.sh` and the package test draw in
software; an icon that is only right on the GPU fools the proof.

**How to apply:** `PageGlyph.qml` uses the theme icon and, for this dot, draws
the same disc (radius 6 in 16, even diameter) in the requested color. A new page
or row icon is checked in software and on the GPU (`tools/design/portrait.sh`);
a colored theme icon goes through `PageGlyph`.

**Evidence:** `5458fd6`; `ls -la /usr/share/icons/breeze/actions/16/media-record-symbolic.svg`
→ `media-record.svg` (this machine's Breeze, 2026-12-02).
