---
name: Training data needs the size and balance of real use
description: in the E2B fine-tuning, the training speech had a median of 36 words against 9 in the cases, and "ponto de exclamação" appeared more as a word than as a command; the validation loss flags neither. Fixing it in r3 solved the targeted case without changing the total. Check with balance.py.
type: project
category: gotcha
date: 2026-12-02
---
Before training, count the speech size and, for each spoken command, how many
examples convert it and how many keep it as a word
(`tools/finetune/balance.py <dataset folder>`). The validation loss shows neither
imbalance, because it is measured on data with the same imbalance.

**Problem/Context:** two imbalances showed up in the Gemma 4 E2B fine-tuning
rounds (`tools/finetune/`, ENVIRONMENT-FINDINGS §21).

1. **Speech size.** The generator writes texts of several sentences. In r2, the
   speech had a median of 36 words and only 5.6% of the examples had up to 12.
   The 103 cases of `dictation.json` and `dictation-dev.json`, like most
   push-to-talk dictations, have a median of 9, and 84 of them have up to 12.
2. **The phenomenon that competes with a command.** To teach that "tem ponto de
   interrogação demais nesse texto" (there are too many question marks in this
   text) does not take "?" (`dev-cmd-assunto`), the generator started writing
   texts that talk about punctuation. With 4 speeches per text, r2 ended up with
   "ponto de exclamação" (exclamation mark) as a word in 162 examples and as a
   command (becomes "!") in only 73. At r2's step 40, the "ponto de exclamação"
   dictated at the end of `dev-longo` became a period.

**What r3 changed, and what it measured:** `assemble.py --short 4000` (single
sentences, median of 11 words), 2 speeches per text that talks about punctuation
and "!" dictated added in the commands mode. The speech median fell to 25 words,
with 10.8% up to 12. "ponto de exclamação" went to 521 commands against 123
words, and `dev-longo` passed already at step 40. The total did not change: r3
written into Q4_0 got 52/53 and 48/50, against r2's 52/53 and 49/50. With fewer
texts about punctuation, "ponto de interrogação" as a word fell from 133 to 91
examples, and `dev-cmd-assunto` failed at step 80 and in the r3 written out.

**Why it matters:** the signals are weak. Between one point and another of the
same training, 1 or 2 cases come and go, and r2 got parentheses right at every
point with 70 commands against 119 words. The count is cheap and shows the
imbalance before spending 80 minutes of card time. What it does not prove is that
fixing it improves the total.

**How to apply:** run `balance.py` after `assemble.py`. A new phenomenon enters
with few speeches per text, and the command it imitates gets examples. Do not
chase a case that comes and goes between points: the 103 cases do not separate
that effect from noise.

**Evidence:** `tools/finetune/PLAN.md`, diary from 12:40 to 15:00;
`tools/finetune/out/r2*-cpu-*.txt`, `r3*-cpu-*.txt` and `r3p*-cpu-*.txt`;
`balance.py` counts over `dados/r2/treino.jsonl` and `dados/r3/treino.jsonl`
(outside git, in `~/.local/share/surr-finetune/`).
