---
name: i18n in the window's QML requires the KLocalizedContext
description: Kirigami Addons components call i18ndc; without a KLocalizedContext on the QML engine it becomes a ReferenceError.
type: project
category: gotcha
date: 2026-11-30
---
**Problem/Context:** when switching the window to Kirigami + FormCard, the page
loaded with `ReferenceError: i18ndc is not defined`.

**Cause:** Kirigami Addons components use `i18ndc()` internally. Those functions
only exist in the QML engine after
`engine->rootContext()->setContextObject(new KLocalizedContext(engine))`.

**Solution:** `SettingsWindow` installs the `KLocalizedContext` before loading
`Settings.qml`. (The code now does this through
`KLocalization::setupLocalizedContext(engine)`, in `SettingsWindow.cpp` and
`OverlayController.cpp`.)

**How to apply:** any new `QQuickView`/`QQmlEngine` that uses a KDE component
needs the same; the `qml` check (snapshots with no warning) catches its absence.

**Evidence:** `surr-snapshot` failed with the warning; it passed after the line
(`1886673`).
