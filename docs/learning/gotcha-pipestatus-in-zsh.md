---
name: PIPESTATUS is bash's; in zsh the verify.sh verdict vanishes
description: in zsh the array is pipestatus; piping verify.sh loses the rc. Redirect to a file of your own (mktemp) and read the $? of the call: the fixed path in $XDG_RUNTIME_DIR is shared with other sessions.
type: project
category: gotcha
date: 2026-08-31
updated: 2026-12-02
---
<!-- Migrated from the old LEARNING.md on 2026-11-30 (plan 0.2, F1.4), with the original text preserved below. -->

### 2026-08-31 — `PIPESTATUS` is bash's; in zsh the `verify.sh` verdict vanishes

**Category:** Environment, dependency or library gotchas

**Problem/Context:** The `ACCEPTANCE.md` contract says "done" is the **exit
code** of `verify.sh`. In one verification round, the script was run like this,
to see the output and keep the log at the same time:

```
$ ./verify.sh 2>&1 | tee run.txt; echo "rc=${PIPESTATUS[0]}"
[...]
PASSED — 12 of 12 checks
rc=
```

All 12 checks passed, but the `rc` came back **empty**. This machine's default
shell is zsh, and in zsh the array is called `pipestatus` (lowercase);
`PIPESTATUS` does not exist and, without `set -u`, expands to nothing. A plain
`$?` would not do either: in a pipe it is `tee`'s status, which is always 0.

**Solution or insight:** In a verification round, **do not pipe `verify.sh`**.
Redirect to a file and read the `$?` of the call itself:

```bash
./verify.sh > run.txt 2>&1
rc=$?
cat run.txt
echo "rc=$rc"
```

The script already prints `PASSED`/`FAILED` on the last line, but the text is
confirmation — the `rc` is what decides.

**Why it matters:** It is the only way for the contract's mechanics to fail
silently. An empty `rc` looks like success: nobody sees `✘`, the last line says
`PASSED`, and the round would be taken as good without ever having read the
verdict. The whole project swapped "opinion" for "exit code" precisely so as not
to depend on reading — losing that number in the pipe undoes the swap.

### 2026-12-02 — the fixed output file is shared with other sessions

**Problem/Context:** the `AGENTS.md` command wrote the output to
`$XDG_RUNTIME_DIR/verificar.txt`, a path equal for every process of the user.
Two Claude sessions, in two surr checkouts
(`~/desenvolvimento/projetos/cpp/surr` and a temporary one), ran the judge at
the same time, and the outputs got mixed: the file ended up with the other
session's header (`root:` of the other checkout) and its list of checks, with
the beginning erased. Each one's `rc` stayed right, because it belongs to the
process itself.

**How to apply:** write the output to a file of your own and check, at the top
of it, the `root:` line:

```bash
out=$(mktemp "$XDG_RUNTIME_DIR/verify.XXXXXX"); ./verify.sh > "$out" 2>&1; rc=$?
```

**Evidence:** round of 2026-12-02 around 17:55: the output read carried
`root: /home/…/temporarios/surr`, and the `rc=0` was this session's process's.
