---
name: App icon in Plasma — currentColor comes out black, and the window sends its own
description: an SVG in currentColor without the current-color-scheme sheet comes out black in both themes; Qt 6.10 sends the window icon to KWin over Wayland; an icon sheet in a test also isolates XDG_DATA_HOME.
type: project
category: gotcha
date: 2026-12-02
---
Three icon pitfalls, found when checking surr's at the real sizes:

1. **KIconLoader only paints the `ColorScheme-*` classes** of an SVG with
   `<style id="current-color-scheme">`. A bare `fill="currentColor"` comes out
   black, in both themes: surr's old icon sat at 1.33:1 over the dark panel.
2. **The window icon goes to KWin over Wayland.** Qt 6.10's xdg-shell plugin
   implements `xdg_toplevel_icon_v1`: `QApplication::setWindowIcon` (name and
   images) is what the taskbar and Alt+Tab show. What was sending Breeze's
   microphone was surr itself, not the `.desktop`.
3. **An icon sheet in a test also isolates `XDG_DATA_HOME`:** the installed icon
   (package in `/usr/share`, or `~/.local`) beats the one in the tree, and three
   different drawings came out the same.

**Why it matters:** all three mislead without a warning: the icon looks right in
the file, and Plasma shows something else.

**How to apply:** an icon that must follow the theme carries the
`current-color-scheme` sheet; the app's is colored on purpose
(`decision-app-icon-is-the-brand.md`). To see how Plasma shows it, use
`tools/design/icons.sh`. To know what the window sends, `WAYLAND_DEBUG=client`
in a nested KWin (`tools/design/nested-kwin.sh`).

**Evidence:** probe in the nested KWin (2026-12-02):
`set_name("audio-input-microphone")` before and `set_name("br.com.cepify.Surr")`
after `b49c04b`; sheets before and after in `3a81926` and `3c67f2b`.
