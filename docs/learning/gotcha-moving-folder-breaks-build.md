---
name: Moving the project folder invalidates build/
description: CMakeCache stores absolute paths; after moving the repository, delete build/ and reconfigure with the prefix in ~/.local.
type: project
category: gotcha
date: 2026-10-28
---
<!-- Migrated from the old LEARNING.md on 2026-11-30 (plan 0.2, F1.4), with the original text preserved below. -->

### 2026-10-28 — Moving the project folder invalidates `build/`

**Category:** Environment, dependency or library gotchas

**Problem/Context:** After the repository moved from
`~/desenvolvimento/temporarios/surr` to `~/desenvolvimento/projetos/cpp/surr`,
`cmake --build build` failed with `ninja: error: rebuilding 'build.ninja':
subcommand failed`. `CMakeCache.txt` stores absolute paths of the source and of
the build itself, and `--regenerate-during-build` tried to use the old path.

**Solution or insight:** `build/` is only an artifact: `rm -rf build` and
reconfigure with the command from `CLAUDE.md` (the `CMAKE_INSTALL_PREFIX` in
`~/.local` has to go along, otherwise `cmake --install` goes to `/usr/local`).

**Why it matters:** The error does not mention the old path on the first line,
and looks like a defect in `CMakeLists.txt`. It is not: it is the cache of
another folder.
