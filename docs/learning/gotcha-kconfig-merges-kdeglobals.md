---
name: A KConfig is never empty on a Plasma desktop
description: KConfig("surrrc") also merges kdeglobals from XDG_CONFIG_DIRS, so groupList() lists General, KDE, Icons even before surr wrote anything.
type: project
category: gotcha
date: 2026-12-06
---
To know whether surr's own config file exists, check the file, never
`KConfig::groupList()`.

**Problem/Context:** the 0.10 migration (`migrateTo010` in
`src/platform/Settings.cpp`) took a non-empty `groupList()` as "existing
install" and pinned `Transcription/language=pt`. On this Plasma machine a
brand-new install got Portuguese forced as well.

**Cause:** a `KConfig` opened by name also merges `kdeglobals` found in
`XDG_CONFIG_DIRS` (`~/.config/kdedefaults`,
`/usr/share/kubuntu-default-settings/kf5-settings`). A nonexistent `surrrc`
returned the groups `General, KDE, Icons`; with `XDG_CONFIG_DIRS` pointed
elsewhere, `[]`.

**How to apply:** test `QFile::exists(<GenericConfigLocation>/surrrc)`, or open
the KConfig with `KConfig::SimpleConfig` when the cascade is not wanted. A test
that depends on "no config yet" plants a `kdeglobals` in a temporary
`XDG_CONFIG_DIRS`, so it fails on any machine if the check regresses.

**Evidence:** `SettingsTest::freshInstallGetsNoForcedLanguage` went red with the
`groupList()` version and green with the file check (2026-12-06).
