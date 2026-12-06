---
name: Resizing a live window and then destroying it loses the size
description: with the platform window created, QWindow::resize only takes effect when the platform confirms; destroy() before that discards the new size. Destroy first, resize after.
type: project
category: gotcha
date: 2026-12-01
---
To recreate the surface with another size, call `destroy()` **before**
`resize()`.

**Problem/Context:** the capsule recreates the layer-shell surface when the size
changes, because on an already created surface the new size does not take
reliably. The first version of `applyGeometry()` did `resize()` and then
`destroy()`, and the window kept the old size.

**Cause:** with the platform window existing, `QWindow::resize()` only passes the
request on to it. `QWindow`'s `geometry()` changes when the platform confirms, in
a later event. The `destroy()` right after deletes the platform window before the
confirmation, and the new size is lost. Without a platform window, `resize()`
stores the size at once.

**How to apply:** destroy first and resize after; the next `show()` creates the
surface already at the right size. It applies to any window that is recreated to
change size or anchor.

**Evidence:** `tests/OverlayAppearanceTest.cpp`, case
`geometryWaitsForTheCapsuleToHide`, failed with the old order (the window stayed
560 wide after `dismiss()`) and passes with the new (2026-12-01, `offscreen`
platform).
