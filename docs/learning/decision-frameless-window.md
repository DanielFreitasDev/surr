---
name: The settings window has no system frame
description: Qt::FramelessWindowHint; the QML drags (startSystemMove), maximizes and resizes; KWin draws the shadow (KWindowShadow) and the blur.
type: project
category: decision
date: 2026-12-01
---
The Settings window opens without the system title bar. The top strip belongs
to the QML itself. What the frame used to do stays the same: dragging, KWin
snapping, maximizing with a double click, minimizing, closing and resizing from
the edges.

**Problem/Context:** after the redesign, Daniel approved the look, but pointed
at the Breeze title bar, in the theme's gray, as "a kind of ugly bar" that
clashed. Painting the frame with surr's colors would leave the bar there.
Removing the frame is what apps like Spotify and VS Code do.

**How it was done and why:**
- **`Qt::FramelessWindowHint`** in `SettingsWindow`, before the window exists.
- **Moving and sizing belong to the compositor.** `WindowDragArea` calls
  `startSystemMove()` and `WindowResizeFrame` calls `startSystemResize(edges)`.
  On Wayland only the compositor moves a window, and this way KWin keeps edge
  snapping and "drag to the top maximizes". A simple click goes through to what
  is underneath; only a drag becomes a move.
- **Buttons drawn with strokes (`WindowButton`).** "Close" turns red. They stay
  out of the Tab order, like the frame's; Alt+F4 still works. Closing is
  `window.close()`, the same path as the old X, which applies nothing.
- **12 px corners by mask (`MultiEffect`) over the whole window, only with a
  GPU.** In the snapshots' software rendering, an effect without a GPU would
  make the window disappear; there the corner stays square.
- **Shadow through `KWindowShadow`.** Without a frame, KWin draws no shadow.
  The 8 tiles come from a hand-computed image: the opacity falls with the
  distance to a rectangle of radius 12. The corners go 12 px under the window:
  that is what shows in the transparent corner.
- **Blur with the left corners rounded.** Use a union of `QRegion`, not of
  `QPainterPath`: two overlapping paths become a hole in the polygon's
  even-odd fill.
- **Maximized:** square corner, no shadow, rectangular blur and no resize
  edges.

**How to apply:** a new control at the top of the page cannot sit under the
title strip: the page starts below it (`titleStrip`). Changed the radius?
Change both sides: `windowRadius` in Settings.qml and `kWindowRadius` in
SettingsWindow.cpp.

**Evidence:** nested KWin 6.6.7 on 2026-12-01 logged `blur … on` and no
`window shadow unavailable`, that is, `create()` accepted. The snapshots on
Xvfb show the transparent corners and the buttons, with no warning. The real
drag can only be checked with a mouse, in Daniel's session.
