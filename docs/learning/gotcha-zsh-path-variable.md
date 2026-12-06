---
name: In zsh, `path` is PATH
description: The variable path (lowercase) is PATH as a list; using it as a loop counter wipes PATH and every command becomes "command not found".
type: project
category: gotcha
date: 2026-12-03
---
In zsh, `path` (lowercase) is `PATH` as a list, tied to it. A
`for path in /health /v1/models; do …` swaps `PATH` for `/health` and, inside the
loop, `curl`, `head` and `tr` vanish.

**Problem/Context:** on 2026-12-03, while probing local ports for a transcription
server, the loop `for p in …; do for path in /health /v1/models; do curl …`
answered "zsh: command not found: head" and "tr" on every turn, and `curl` did
not run.

**Why it matters:** the error looks like a broken environment, and not like the
variable's name; a whole probe vanishes without a result.

**How to apply:** in a command typed in zsh, never use `path`, `cdpath`, `fpath`
or `manpath` as a plain variable; use `route` or `url_path`. The project's scripts
run in bash and do not suffer from this. Sister of
`gotcha-zsh-no-word-splitting.md` and `gotcha-pipestatus-in-zsh.md`.

**Evidence:** the probe of 2026-12-03 (plan 0.8, F5): repeated with `route` in
place of `path`, it answered normally.
