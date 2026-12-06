---
name: In zsh, an unquoted $var is not split into several words
description: set -- $spec and $CMD args pass the whole string as a single argument; use ${=var} or an array. Two capture loops broke this way.
type: project
category: gotcha
date: 2026-12-02
---
This machine's shell is zsh, and in zsh an unquoted `$var` is **not** split into
words, unlike bash. On the command line, use `${=var}` or an array.

**Problem/Context:** on 2026-12-02, two typed commands failed because of this:
- `for spec in "history light light" …; do set -- $spec` left
  `$1="history light light"`, and the files came out as
  `history light light--on-.kn.log`;
- `M="python3 -I tools/design/measure.py"; $M chroma …` answered "no such file or
  directory: python3 -I tools/design/measure.py": zsh looked for a program with
  that whole name.

**Why it matters:** the error shows up far from the cause (a strange file name, a
"nonexistent" program) and costs a whole capture round.

**How to apply:** `set -- ${=spec}`; `M=(python3 -I tools/design/measure.py);
$M chroma …`. The project's scripts have `#!/usr/bin/env bash` and do not suffer
from this; the gotcha is the typed command. Sister of
`gotcha-pipestatus-in-zsh.md`.

**Evidence:** the two errors above, in F6.2 of `docs/design/PLAN.md`;
`echo $SHELL` → `/usr/bin/zsh`.
