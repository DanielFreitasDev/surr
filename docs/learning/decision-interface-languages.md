---
name: The interface speaks three languages through KI18n
description: English source strings, pt_BR and es gettext catalogs built next to the binary, KLocalizedQmlContext for live switching, JSON catalog texts translated at use time.
type: project
category: decision
date: 2026-12-06
---
The interface is translated with KDE's KI18n (gettext), not Qt Linguist: the
project already linked it, the Kirigami components use it, and `.po` files are
what translators know.

**Context:** on 2026-12-06 Daniel decided that surr follows an international
standard: everything in English, and the interface in US English, Brazilian
Portuguese and Spanish, chosen at runtime.

**How it works:**
- Source strings are English: `i18n()`/`i18nc()`/`i18np()` in C++ and
  `KI18n.i18n*()` (with `import org.kde.ki18n`) in QML. `po/pt_BR/surr.po` holds
  the exact Portuguese text users saw until 0.9, so the Brazilian interface did
  not change.
- `po/CMakeLists.txt` compiles each catalog to
  `<build>/share/locale/<lang>/LC_MESSAGES/surr.mo`, the installed layout, and
  `InterfaceLanguage::registerCatalogs()` adds `<bin>/../share/locale` as a
  catalog folder: a development binary uses its own catalogs.
- `App/interfaceLanguage` (system, en_US, pt_BR, es) is applied before the
  first `i18n()` in `main.cpp` and again on `reloadSettings`.
  `InterfaceLanguage::apply()` calls `KLocalizedString::setLanguages()` and
  posts `QEvent::LanguageChange`; every QML engine is set up with
  `KLocalization::setupLocalizedContext()` (KLocalizedQmlContext), which
  re-evaluates the `KI18n.i18n()` bindings on that event. Texts built once in
  C++ (the tray menu) are rewritten by `TrayIcon::retranslate()`.
- The display texts of `src/core/catalog/*.json` are English and go through
  `i18n()` when handed to the window (`display*()` accessors);
  `tools/i18n/catalog_strings.py` feeds them to the template, because xgettext
  cannot see them. `.pragma library` scripts (Styles.js) cannot reach KI18n:
  their names are marked with a no-op `ki18n()` for extraction and translated
  where they are shown.
- Never translate a fragment inside a translated sentence: noticeFor() has a
  full sentence per context.
- `tools/i18n/extract.sh` refreshes the template and the catalogs; the `i18n`
  check fails on an untranslated, fuzzy or stale entry.

**Evidence:** `tests/InterfaceLanguageTest.cpp` (C++ and a QML binding switch
live between en_US, pt_BR and es), `tests/TrayMenuTest.cpp::retranslatesInPlace`,
`surr-snapshot --language es` renders every page in Spanish.

**How to apply:** every new or changed user-visible string gets its pt_BR and es
translation in the same change; every new QML engine calls
`KLocalization::setupLocalizedContext()`.
