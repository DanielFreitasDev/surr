---
name: QLatin1String with an accent never matches UTF-8 text
description: the source is UTF-8, and QLatin1String reads the bytes as Latin-1; "histórico" becomes "histÃ³rico", and contains/compare fails silently.
type: project
category: gotcha
date: 2026-12-03
---
Text with an accent goes in `QStringLiteral` (UTF-8), never in `QLatin1String`.

**Problem/Context:** in `tests/UpdateSupervisorTest.cpp` (plan 0.9), three cases
checked the message with `lastText.contains(QLatin1String("histórico"))` and
failed with the right message in hand. The file is UTF-8: the "ó" is two bytes,
and `QLatin1String` treats each byte as a Latin-1 character. The searched text
became "histÃ³rico".

**Why it matters:** it compiles without a warning (`QT_NO_CAST_FROM_ASCII` does
not catch it, because it is an explicit constructor) and looks like a defect in
the code under test.

**How to apply:** `QLatin1String` only with ASCII (codes, keys, field names). To
check: `grep -nP 'QLatin1String\("[^"]*[^\x00-\x7F]'`.

**Evidence:** the three `updatesupervisor` failures went away by switching to
`QStringLiteral`, without changing the supervisor (2026-12-03). The 0.9
production code came out clean on the same grep.
