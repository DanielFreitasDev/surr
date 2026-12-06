---
name: surr-snapshot draws in software; a GPU effect only shows up in Xvfb
description: offscreen falls back to the software renderer (MultiEffect and ShaderEffect vanish without a warning); Xvfb + xcb + llvmpipe shows the real window.
type: project
category: gotcha
date: 2026-12-01
---
`surr-snapshot` with `QT_QPA_PLATFORM=offscreen` uses Qt Quick's software
renderer. There `MultiEffect`, `ShaderEffect` and particles draw nothing — and
give no warning. To see the window as in the session, run the same binary in an
Xvfb, with software OpenGL (llvmpipe):

```
xvfb-run -a -s "-screen 0 1920x1200x24" env QT_QPA_PLATFORM=xcb \
    build-dev/bin/surr-snapshot <folder> --theme dark --samples --no-notice
```

**Problem/Context:** with `QSG_INFO=1`, offscreen prints
`Warning: fallback to QtQuick software backend.`; in Xvfb, `Creating QRhi with
backend OpenGL … llvmpipe`. The action bar's glass blur only shows up in the
second.

**Why it matters:** the `qml` check of `verify.sh` runs in offscreen. An effect
that depends on the GPU has to degrade to something legible there (the action bar
uses `GraphicsInfo.api === GraphicsInfo.Software` to become almost opaque), and
the visual check of an effect needs Xvfb, otherwise what was not seen gets
approved.

**How to apply:** diffuse glow is done with a radial gradient (`Glow.qml`,
Shapes), which comes out the same in both; blur, shadow of arbitrary content and
shader, only with an explicit fallback to software. The compositor's blur
(KWindowEffects) does not show up in either: it is KWin that draws it.

**Evidence:** `QSG_INFO=1 build-dev/bin/surr-snapshot …` (software) and the same
under `xvfb-run … QT_QPA_PLATFORM=xcb` (OpenGL, llvmpipe), on 2026-12-01.
