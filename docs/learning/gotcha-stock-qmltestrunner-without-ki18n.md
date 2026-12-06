---
name: Qt's qmltestrunner cannot load the app's QML anymore
description: KI18n.i18n() only works in an engine set up by KLocalization::setupLocalizedContext; the stock runner fails with "Property 'i18n' of object org.kde.ki18n/KI18n is not a function".
type: project
category: gotcha
date: 2026-12-06
---
Run QML tests, the capsule lab and the design labs with
`build-dev/bin/surr-qmltest` (same arguments as `qmltestrunner`).

**Problem/Context:** since 0.10 the QML calls `KI18n.i18n()`. Importing
`org.kde.ki18n` is not enough: the `KI18n` singleton only exposes the
functions in an engine where `KLocalization::setupLocalizedContext()` ran.
Without it: `TypeError: Property 'i18n' of object org.kde.ki18n/KI18n is not a
function`, and the texts come out empty.

**How to apply:** `tests/qml/QmlTestMain.cpp` is Qt's runner plus that setup
(`QUICK_TEST_MAIN_WITH_SETUP`) and the catalogs next to the binary; the ctest
`qmlcomponents` and the `tools/design` scripts use it. Any new QQmlEngine,
QQuickView or tool that loads the app's QML needs the same call.

**Evidence:** a minimal engine without the setup printed the TypeError; with
`KLocalization::setupLocalizedContext(&engine)` the same QML switched between
pt_BR, es and en_US at runtime (prototype, 2026-12-06).
