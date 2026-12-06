---
name: QtTest's grabImage, in software at scale 2, keeps only a quarter
description: with QT_QPA_PLATFORM=offscreen and QT_SCALE_FACTOR=2, grabImage crops the doubled window by the logical measures; the picture has the scale 1 size and shows the top-left corner. Use tools/design/capture.js.
type: project
category: gotcha
date: 2026-12-02
---
In software (`QT_QPA_PLATFORM=offscreen`) with `QT_SCALE_FACTOR=2`, a
`TestCase`'s `grabImage(item)` returns the picture with the item's **logical**
measures, cropped from the already doubled window: only the top-left quarter.
No error and no warning.

**Problem/Context:** in the 0.7 light table summary, 55 pairs from the capsule
lab in software at scale 2 came out identical between before and after,
including Island's done and error, whose colors changed. The pictures were
760 × 240, the scale 1 size (on the GPU at scale 2, 1520 × 480), and the capsule
was outside them or only a tip showed. The components lab had the same defect
(640 × 300 against 1280 × 600). The portrait before and after came out this way;
the `surr-snapshot` parts (capsule and window) did not, because it photographs
the whole window through C++.

**Cause:** `grabImage` photographs the window and crops the item's rectangle
multiplied by the **image's** pixel ratio. On the GPU (xcb on Xvfb), it arrives
with ratio 2 and the crop comes out right. In software, it arrives with 1, and
the crop uses the logical measures. Measured on a 200 × 100 rectangle with a
square in the bottom corner: 200 × 100 and without the square in software,
400 × 200 and with it on the GPU. `grabToImage` is no substitute: it draws the
item again, outside the window, and multiplies the requested size by the ratio
(400 × 200 requested became 800 × 400, on both renderers).

**Solution:** `tools/design/capture.js` checks the picture's size and, when it is
not the item's times `Screen.devicePixelRatio`, photographs an empty frame at the
same origin, with position and size already multiplied: the logical crop now
covers the whole item. At scale 1, nothing changes (46 Island pictures and 10 of
the primary button identical to those before the fix); on the GPU the size
already matches, and the picture is `grabImage`'s, as before.

**How to apply:** a QML lab picture through `qmltestrunner` goes through
`Capture.whole(test, item, frame, Screen.devicePixelRatio)`. When you see equal
images where there should be a change, first check the picture's size against
what is expected in device pixels.

**Evidence:** `96700d2`; minimal test and sheet in 0.7's `build-design/` (outside
git).
