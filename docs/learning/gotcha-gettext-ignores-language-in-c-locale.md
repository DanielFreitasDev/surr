---
name: gettext ignores the chosen language in the C locale
description: with LC_MESSAGES=C, C.UTF-8 or POSIX, GNU gettext ignores LANGUAGE and every catalog, so KI18n returns English whatever setLanguages() says.
type: project
category: gotcha
date: 2026-12-06
---
Choosing a language is not enough on a system whose messages locale is C:
switch LC_MESSAGES to any installed UTF-8 locale first.

**Problem/Context:** the 0.10.0 package build failed: debhelper runs the suite
with `LC_ALL=C.UTF-8`, and `interfacelanguage` and `traymenu` got "Quit" where
they expected "Sair". The same happens to a user whose desktop runs in the C
locale: the interface would stay in English after choosing Portuguese.

**Cause:** GNU gettext disables translation (and ignores `LANGUAGE`, which KI18n
sets) when the LC_MESSAGES category is the C/POSIX locale; glibc's C.UTF-8
counts as C.

**How to apply:** `InterfaceLanguage::apply()` switches only LC_MESSAGES to an
installed UTF-8 locale (the chosen one, then en_US, en_GB…) when the current one
is C; numbers and dates keep the system's rules. With no UTF-8 locale installed
at all (a bare container, like the CI image), translation is impossible:
`InterfaceLanguage::canTranslate()` returns false and the translation tests
skip instead of failing.

**Evidence:** `LC_ALL=C.UTF-8 build-dev/bin/interfacelanguage` failed 2 cases
before the change and passes all 8 after it, including
`translatesUnderTheCLocale` (2026-12-06).
