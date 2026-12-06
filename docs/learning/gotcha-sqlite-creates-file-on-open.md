---
name: Opening the history creates the database; probe and tool must check first
description: HistoryStore::open creates history.sqlite3 if it does not exist; a probe run outside an isolated XDG created an empty database in the real folder.
type: project
category: gotcha
date: 2026-12-01
---
**Problem/Context:** during plan 0.2 an empty
`~/.local/share/surr/history.sqlite3` showed up on Daniel's machine, before 0.2
was installed.

**Cause:** `surr-probe-history` opens the `HistoryStore`, and opening **creates**
the file (with `0600`, folder `0700`) when it does not exist. Run once without an
isolated `XDG_DATA_HOME`, it created the database in the real folder.

**Solution:** the probe checks that the file exists first and, without a
database, only says "total: 0"; the empty database was removed (0 records,
checked).

**How to apply:** a read tool never calls `HistoryStore::open()` without
checking the file; tests and UI tools use a temporary XDG (`surr-snapshot`,
`HistoryModelTest`, `tools/e2e/dictation.sh`).

**Evidence:** `docs/plan/DIARY.md` (live changes, 2026-12-01) and
`docs/ENVIRONMENT-FINDINGS.md` §18.
