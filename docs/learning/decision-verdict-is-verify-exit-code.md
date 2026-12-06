---
name: The verdict of "done" is verify.sh's exit code
description: done is verify.sh exiting 0; only a check the machine decides on its own and that is known to turn red gets in.
type: project
category: decision
date: 2026-08-31
---
<!-- Migrated from the old LEARNING.md on 2026-11-30 (plan 0.2, F1.4), with the original text preserved below. -->

### 2026-08-31 — The verdict of "done" is the exit code of `verify.sh`

**Category:** Architecture decisions

**Problem/Context:** "Analyze and see whether everything is right" is a search
order, not a test: something always remains, and each clean session rediscovers
what the previous session had already considered and accepted. An audit without
a deterministic criterion does not end.

**Solution or insight:** The contract went into `ACCEPTANCE.md` and the judge
into `./verify.sh` — 12 checks, exits 0 only if all pass. The rules that
matter:

- **Only a check that the machine decides on its own gets in.** No network: a
  check that depends on the proxy or on Groq would say "FAILED" without the
  project having a defect.
- **Each check has an answer to "what would I break to turn it red?"** Without
  that answer, the check is decoration and leaves the list.
- **What depends on a human goes to "Only I judge"** and is marked **once** —
  it is the memory a clean session does not have. End-to-end dictation lives
  there: on Wayland there is no way to simulate the Pause key.
- **"NOT part of it" and "Accepted limitations" are definitive.** Nothing listed
  in them is reported again as a finding.

Three checks cover promises that no unit test reached: `no-x11` (X11 tooling
fails silently and is what a future session most tends to reintroduce "to fix
pasting"), `no-blocking` (a nested event loop reorders `Activated`/`Deactivated`
and breaks push-to-talk) and `clean-log` (a key, token or dictated text in a
`qCDebug`).

**Why it matters:** It takes the verdict out of opinion and puts it in an `rc`.
"Done" stops being "nobody finds anything else", which is unfalsifiable, and
becomes "`./verify.sh` exits 0". Without that, each round of review touches code
that already works — and the regression risk becomes greater than the risk of a
remaining defect. Full protocol: `ACCEPTANCE.md` itself and, in version 0.2,
`docs/plan/PLAN.md` with `docs/plan/AUDIT.md`.

*Correction on 2026-11-30:* the original version pointed to
`~/desenvolvimento/documentacao/PROMPT_DE_VERIFICACAO.md`, which no longer
exists.
