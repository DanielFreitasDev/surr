---
name: The project is frozen — a new audit only on an explicit request or a real defect in use
description: freeze rule: no spontaneous audit; change only on Daniel's explicit request or a real defect in use.
type: project
category: decision
date: 2026-08-31
updated: 2026-12-01
---
<!-- Migrated from the old LEARNING.md on 2026-11-30 (plan 0.2, F1.4), with the original text preserved below. -->

**Update on 2026-11-30:** Daniel **unfroze** the project with an explicit
request, recorded in `docs/plan/REQUEST.md` and carried out by
`docs/plan/PLAN.md` (version 0.2). The rule below still holds for everything
that is not in that request: no session opens an audit on its own. At the end of
the plan the project is frozen again, at 0.2.0 (`ACCEPTANCE.md` carries the line
in force).

**Update on 2026-12-01:** **frozen again, at version 0.2.0**, with
`./verify.sh` at 20 green checks and 0.2.0 installed and working. The rule below
holds in full again; what was left for later is in `docs/plan/REPORT.md` and in
the pending items of `docs/plan/DIARY.md`.

### 2026-08-31 — The project is FROZEN: a new audit only with a real defect in use

**Category:** Architecture decisions

**Problem/Context:** `ACCEPTANCE.md` ends with the line

```
FROZEN at 27d27aa — 2026-08-31. Only touch with an explicit request from me or
a real defect in use.
```

It was written after a round of verification in a clean environment (no
`DISPLAY`, no `WAYLAND_DISPLAY`, no proxy variables) in which `./verify.sh`
exited 0 on all 12 checks and no P0 was reproduced — and after end-to-end
dictation was already marked in "Only I judge".

**Solution or insight:** A new session in this repository **does not open an
audit on its own.** No spontaneous "analyze and see whether everything is
right", no sweeping the code looking for improvements. What holds:

- an explicit request from Daniel — then do only what he asked;
- a real defect observed in use — then the defect is the starting point, not a
  sweep;
- a real code change — then run the **whole** `./verify.sh` and paste the
  output, without piping the script — in zsh `PIPESTATUS` does not exist and the
  verdict vanishes (see its entry in *Gotchas*).

Unfreezing is Daniel's decision, and deleting the line from `ACCEPTANCE.md` is
part of it.

**Why it matters:** This is the step that closes the endless review loop (the
verification protocol of the time, which no longer exists as a file, existed to
kill it). From here on, each extra round of review touches code that passes
today: the regression risk became **greater** than the risk of a remaining
defect. A clean session has no way of knowing that by reading the code — the
code looks as auditable as on the first day. That is why the note lives here,
which enters the context by itself, and not only in `ACCEPTANCE.md`, which
someone has to remember to open.
