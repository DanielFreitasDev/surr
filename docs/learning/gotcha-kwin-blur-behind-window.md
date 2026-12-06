---
name: KWin blur behind the window — alpha before it exists, and how to test it
description: KWindowEffects needs an alpha format before the window is created; the nested KWin proves the effect and photographs the screen, with the capture variable in its own environment and the scale set by kscreen-doctor.
type: project
category: gotcha
date: 2026-12-01
updated: 2026-12-02
---
The Settings sidebar lets the wallpaper show through, blurred by KWin
(`KWindowEffects::enableBlurBehind`). Four gotchas:

1. **The alpha format must exist before the window does** (`QSurfaceFormat` with
   `setAlphaBufferSize(8)` and `setColor(Qt::transparent)` in the
   `SettingsWindow` constructor); after `show()` it is too late. With that, every
   QML area has to paint its own background: whatever is left unpainted is
   truly transparent.
2. **`isEffectAvailable(BlurBehind)` reflects KWin's "Blur" effect** and can
   change while the window is open: surr rereads it on every activation and,
   without the effect (turned off, X11, snapshots), leaves the sidebar opaque.
3. **Testing without the user's session:** `dbus-run-session` + `kwin_wayland
   --virtual --socket <name>` + surr with `WAYLAND_DISPLAY=<name>`. The socket
   path has a limit of 108 bytes: use a short `XDG_RUNTIME_DIR`
   (`/run/user/1000/<short>`), not the session's long temporary folder.
   **Photographing that KWin works** (fixed on 2026-12-02): `ScreenShot2` accepts
   the request with `KWIN_SCREENSHOT_NO_PERMISSION_CHECKS=1` in the environment
   of the **nested** `kwin_wayland` itself (the one that reads it is the
   `qt6/plugins/kwin/plugins/screenshot.so` plugin, KWin 6.6.7), never in the
   user's session. `spectacle` and `KWIN_WAYLAND_NO_PERMISSION_CHECKS` are still
   refused ("The process is not authorized to take a screenshot"). All of this
   is ready in `tools/design/nested-kwin.sh` and `capture.py`.
4. **The `--scale` of `kwin_wayland --virtual` does not scale the clients:** it
   only multiplies the output size, which KWin keeps at scale 1 (a test case in
   there read `Screen.devicePixelRatio` 1 on a 2800×1800 screen). The real scale
   goes in from inside, with `kscreen-doctor output.1.scale.2` after the socket
   opens; `nested-kwin.sh --escala 2` does that and waits for the output to
   confirm.

**Why it matters:** without item 1 the effect simply does not show; without 2,
the sidebar is translucent without blur and the sharp wallpaper gets in the
way of reading; without 3, the only proof is the log; without 4, a photo "at
scale 2" comes out at scale 1, and the sharpness proven in it is false.

**How to apply:** `QT_LOGGING_RULES="surr.ui.debug=true" surr --settings` shows
`blur behind the sidebar: on|off`. To see the glass without touching the real
session: `tools/design/nested-kwin.sh [--escala 2] -- <script>` with
`tools/design/kwin-window.sh` (the window over a wallpaper) or
`tools/design/readme.sh` (the README images).

**Evidence:** nested KWin 6.6.7 on 2026-12-01: `surr.ui: blur behind the
sidebar: on`, in the light and dark themes; `spectacle -b -n -f` refused.
On 2026-12-02: `ScreenShot2` captures in the nested KWin (F1 and F5.3 of
`docs/design/PLAN.md`), and the scale test case, 1 before and 2 after
`kscreen-doctor` (`2205fa6`).
