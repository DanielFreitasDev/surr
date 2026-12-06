---
name: On this machine /tmp is memory, and a whole parallel build exhausts it
description: /tmp is a 7.7 GB tmpfs; verify.sh builds from scratch inside it with 24 jobs, swap reached 14 GB and Claude Code killed the judge. TMPDIR on disk and 12 jobs fixed it (5.6 min).
type: project
category: gotcha
date: 2026-12-03
---
A whole build (`verify.sh`, `red_checks.sh`, test packages) runs with the
temporary folder on disk and with half the cores.

**Problem/Context:** this machine's `/tmp` is a 7.7 GB tmpfs, and the machine has
15 GB of RAM and 24 cores. `verify.sh` creates the build folder with `mktemp -d`
(in `/tmp`) and builds everything, engine included, with Ninja at 24 jobs. On
2026-12-03, with other programs open, swap reached 14 GB and Claude Code
interrupted the judge for lack of memory. The build folder was left behind (the
`trap` does not run on a kill), taking up the tmpfs.

**Why it matters:** the judge does not finish, and what it leaves in `/tmp` keeps
eating memory. In the same session, a runaway test log had already filled the
same tmpfs (`gotcha-qverify-in-helper-function.md`).

**How to apply:**

```bash
mkdir -p ~/.cache/surr-verify-tmp
out=$(mktemp "$XDG_RUNTIME_DIR/verify.XXXXXX")
TMPDIR=~/.cache/surr-verify-tmp CMAKE_BUILD_PARALLEL_LEVEL=12 ./verify.sh > "$out" 2>&1; rc=$?
```

`cmake --build` (and the engine's, which is a separate project) obeys
`CMAKE_BUILD_PARALLEL_LEVEL`; `tools/update/test-package.sh` obeys `PARALLEL`
(default: half the cores). After an interrupted judge, look in `/tmp` for the
folder with `build/` and `cmake.log` and delete it.

**Evidence:** judge interrupted with swap at 14 GB and 73 MB of build abandoned in
`/tmp`; the same judge with `TMPDIR` on disk and 12 jobs finished in 339 s, with
11 GB free (2026-12-03).
