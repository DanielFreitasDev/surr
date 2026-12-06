---
name: Whisper's prompt alone does not pin an acronym's spelling
description: the prompt imitates style, does not obey a list: "GETRAN" in the prompt got worse, to GTRAN; the guarantee stays in post-processing.
type: project
category: failed
date: 2026-11-04
---
<!-- Migrated from the old LEARNING.md on 2026-11-30 (plan 0.2, F1.4), with the original text preserved below. -->

### 2026-11-04 — Whisper's `prompt` alone does not pin an acronym's spelling

**Category:** Approaches that did NOT work

**Problem/Context:** To make "GETRAN" come out right, the first attempt was to
send the raw Vocabulary as `prompt` on Groq. Measured with the user's real voice
(full table in `docs/ENVIRONMENT-FINDINGS.md` §16): without a prompt it came out
`Getran`; with the prompt `GETRAN` it came out **`GTRAN`**, worse than with
nothing. `GETRAN.` got it right, `Vocabulário: GETRAN` gave `G-TRAN`, and a list
of three terms varied among `G-TRAN`, `Getran.` and `GETRAN.`.

**Solution or insight:** The `prompt` works as "previous text" for the model: it
imitates the style, it does not obey a list. Details like the final period
change the result, and there is no way to know beforehand which format works for
each word. It stays as a nudge (with the final period, which was what got it
right), and the guarantee lives in the `TextReplacer`, after the transcription.

**Why it matters:** "Put it in the prompt" is the default answer for vocabulary
in Whisper, and with a single word it can even make things worse. Before
trusting the prompt for another term, measure with the probe: the `text` column
shows what the model did, `corrected` shows what will be pasted.
