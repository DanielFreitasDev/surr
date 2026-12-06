---
name: '"GETRAN" came out as G-Tran/GTRAN: the Vocabulary did not reach Groq'
description: the Vocabulary only went as hotwords to the own server; on Groq it goes as a prompt with a final period, and the TextReplacer guarantees the spelling.
type: project
category: bug
date: 2026-11-04
---
<!-- Migrated from the old LEARNING.md on 2026-11-30 (plan 0.2, F1.4), with the original text preserved below. -->

### 2026-11-04 — "GETRAN" came out as G-Tran/GTRAN: the Vocabulary did not reach Groq

**Category:** Bugs and solutions

**Problem/Context:** The user dictates the project name "GETRAN" and gets
`G-Tran`, `gtran`, `GTRAN` or `G-TRAN`. The **Vocabulary** field existed for
exactly this, but it only appeared with the own Whisper server and only became
`hotwords`, a field exclusive to that server. With Groq nothing was sent:
`Options::prompt` existed in `OpenAiCompatibleProvider`, and nobody filled it.

**Solution or insight:** Two layers.

- On Groq, the Vocabulary goes as `prompt`, **with a final period added**
  (the reason is in the entry under *Approaches that did NOT work*).
- **Replacements** (`TextReplacer`, in `surr_core`): one rule per line,
  `G-Tran, GTRAN, Getran = GETRAN`, whole word, case-insensitive, applied in the
  provider's `finished`, before the state machine. It is what guarantees the
  result on both services. It is read from `Settings` on every cycle, with no
  stored copy, so `reloadSettings` is enough and `applyLiveSettings()` does not
  need to know about it.

The `surr-probe-transcribe <wav> groq "<vocabulary>"` probe prints `text` (what
the API returned) and `corrected` (after the `surrrc` rules). It is the way to
measure both without having to dictate.

**Why it matters:** A field that only works on one of the services, with no
warning at all on the other, is the same silent-failure pattern as the rest of
the project: the setting exists, the user fills it in, and nothing happens.
