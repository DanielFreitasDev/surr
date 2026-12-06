---
name: C++'s digit separator breaks code scanners
description: 90'000 opens a false character literal in a naive scanner, which stays green without reading anything; test the check in both directions.
type: project
category: gotcha
date: 2026-08-31
---
<!-- Migrated from the old LEARNING.md on 2026-11-30 (plan 0.2, F1.4), with the original text preserved below. -->

### 2026-08-31 — C++'s digit separator breaks code scanners

**Category:** Environment, dependency and library gotchas

**Problem/Context:** When writing `verify.sh`'s `clean-log` check — a scanner
that strips strings and comments before looking for secrets in the `qCDebug`
calls — it came back green on a file where the leak had been planted on purpose.
The scanner was not finding **any** of the three log calls in
`OpenAiCompatibleProvider.cpp`.

The cause was not the regex: it was `constexpr int kDefaultTimeoutMs = 90'000;`
on line 20. The scanner treated `'` as the start of a character literal and
swallowed everything up to the next single quote — in this case, the one on line
128 (`, 'f', 1`). One hundred and eight lines of the file, including the logs,
vanished before the analysis.

**Solution or insight:** `'` only opens a character literal when the previous
character is **not** alphanumeric nor `_`. With that guard, `90'000` is a digit
separator and `'f'` is still a literal:

```python
elif c == "'" and not (i and (txt[i - 1].isalnum() or txt[i - 1] == "_")):
```

The failure was detected because the check was tested in **both** directions:
green on the real code and red on a copy with the defect planted. Only the
second test revealed it — the first passed for the wrong reason.

**Why it matters:** It holds for any tool that scans this code (a home-made
linter, a counter, a string extractor): the project uses a digit separator, and
a naive scanner fails **silently**, giving green because it read nothing. And it
is the general argument: a check that has never been seen turning red is not a
check, it is decoration.
