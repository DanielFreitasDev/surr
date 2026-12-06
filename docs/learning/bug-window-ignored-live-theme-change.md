---
name: The Settings window did not follow Plasma's theme change
description: the app name changed after the QApplication ("surr" → "Surr"); Kirigami read the colors from a configuration that Plasma's theme does not reread. Final name before the QApplication.
type: project
category: bug
date: 2026-12-02
---
**Symptom.** With the Settings window open, switching Plasma's color scheme
(light ↔ dark) changed nothing in it: it stayed on the old theme until it was
closed and opened again. The capsule followed normally.

**How it showed up.** While proving that the window's shadow (KWindowShadow)
changes color with the theme, in the nested KWin (F5.3 of the visual
refinement, 0.7). The switch signal reached the window (`dbus-monitor` showed
the subscription to `/KGlobalSettings notifyChange` and the emission), and a
temporary log in the QML showed the exact point: after the signal, the
`SystemPalette` went to `#202326` (dark) and `Kirigami.Theme.backgroundColor`
stayed at `#eff0f1` (light).

**Cause.** Plasma's platform theme (KDEPlasmaPlatformTheme6) is born with the
`QApplication` and opens the application's main configuration (with
`kdeglobals` underneath) by the name the application has **at that moment**:
the one from `argv[0]`, `surr`. Afterwards, `main.cpp` sets the name `Surr` (the
capital `S` makes up `br.com.cepify.Surr` on the bus). From then on the default
`KColorScheme`, which Kirigami (`org.kde.desktop`) uses, opens **another** main
configuration (`Surrrc`), read once when the window loads. On the theme switch,
Plasma's theme rereads its own (`surrrc`) and builds the new palette; nobody
rereads Kirigami's.

**Causal proof, in a minimal program** (QApplication + QQuickView with one
rectangle on the palette and another on `Kirigami.Theme.backgroundColor`):

| App name | Palette after the signal | Kirigami after the signal |
|---|---|---|
| changes after the QApplication | dark (32, 35, 38) | **light (239, 240, 241)** |
| set before the QApplication | dark (32, 35, 38) | dark (32, 35, 38) |

**Fix.** `QCoreApplication::setOrganizationDomain` and
`setApplicationName("Surr")` before creating the `QApplication`
(`src/main.cpp`). The lines after `KAboutData::setApplicationData` stay, because
it rewrites both. The `surrrc` does not change: `Settings` opens it by a fixed
name. The `app-name` check of `verify.sh` requires the order (proved red with
`tools/plan/red_checks.sh app-name`).

**After the fix, in the nested KWin**, the live-switched window comes out equal
to the one opened already in the new theme, over the same wallpaper: 0 of
200,704 pixels in the shadow strip differ, and no pixel of the window changes
by more than 24 levels, in both directions
(`build-design/f5/sombra-janela/tema-ao-vivo/`).

**How to reproduce the theme switch without touching the user's session:**

```sh
tools/design/nested-kwin.sh --tamanho 1400x900 -- tools/design/kwin-window.sh \
    out/light.png light --trocar-tema out/switched.png
```

The script gives the window a D-Bus bus of its own, **with no `<servicedir>`**
(nothing is activated: KWallet, portal and daemon fail right away), writes the
other scheme into the temporary XDG's `kdeglobals` and emits what Plasma's
color panel emits: `KGlobalSettings.notifyChange(0, 0)` (0 = PaletteChanged).

**Applicability.** Any KDE application that changes `applicationName` after
creating the `QApplication`: the live theme switch breaks only in whatever
comes from Kirigami/KColorScheme, and Qt's palette stays right — which is why it
seems to work partially. `surr-snapshot` does not suffer (the name it sets is
the same as `argv[0]`).
