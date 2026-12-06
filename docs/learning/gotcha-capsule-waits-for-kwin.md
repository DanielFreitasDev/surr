---
name: The capsule only appears after KWin says which screen is active
description: show() waits for the activeOutputName answer over D-Bus; without a session bus the capsule never appears. The snapshot uses grabWindow, which does not need show.
type: project
category: gotcha
date: 2026-12-01
---
A capsule test **on screen** needs the session bus. A test that only takes a
picture does not.

**Problem/Context:** to check "See on screen", I ran `surr --preview` on an Xvfb
with `DBUS_SESSION_BUS_ADDRESS` pointing to a nonexistent socket, the usual
isolation of the tests. The capsule never appeared: no window mapped and a black
screen.

**Cause:** `showOnActiveScreen()` asks KWin for the active output
(`activeOutputName`) and only calls `show()` when the answer arrives. Without a
bus, the call is not even created, and the `QDBusPendingCallWatcher` never
signals the end. With the session bus, but no KWin that knows the Xvfb's
screens, the code falls back to the main screen and shows it. `surr-snapshot`
does not suffer from this, because `grabWindow()` renders the scene without the
window being visible.

**Also seen:** with LayerShellQt compiled in, `Window::get()` returns an object
on X11 too ("is not a wayland window"). The X11 positioning branch, in
`placeOn()`, never runs, and on Xvfb the window is born in the top left corner.
It predates 0.4 and does not affect Plasma on Wayland.

**How to apply:** to see the capsule for real on an Xvfb, run with the session
bus; the question to KWin is read-only. To test the logic, use `grabWindow()` or
properties, like `OverlayAppearanceTest`.

**Evidence:** `xwininfo -root -tree` without the capsule window with the fake
bus, and the capsule in the picture with the session one (2026-12-01).
