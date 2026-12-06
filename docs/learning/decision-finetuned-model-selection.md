---
name: The fine-tuned model is chosen by a rule written beforehand, and the blind test is measured once
description: across the checkpoints and rounds of the E2B fine-tuning, 1 or 2 cases swing back and forth and the validation loss does not follow the hits; the chosen one came from a rule recorded before seeing r3, and dictation-test.json was measured once, only on it.
type: project
category: decision
date: 2026-12-02
---
Choosing among a training's checkpoints by the best number on the evaluation
cases is, in large part, choosing noise. The chosen one comes from a rule
written before seeing the numbers, and the blind set is only measured once, on
the chosen one. That is what keeps the published number honest.

**Problem/Context:** in the Gemma 4 E2B fine-tuning (`tools/finetune/`), there
were three rounds, with a checkpoint saved every 40 steps. Measured as an
adapter, r2 gave 52/53 and 49/50 at steps 40 and 80, and 52/53 and 50/50 from
120 on. r3 gave 51/53, 52/53, 52/53 and 52/53 at steps 40, 80 and 120 and at
the end, with 48 to 50 on dev. Writing the tuning into Q4_0 with stochastic
rounding (`merge_q4_0.py`) changes another 0 to 2 cases. The validation loss
does not guide either: in r1, it fell from 0.0186 at step 40 to 0.0093 at the
end, and the adapter went from 51/53 and 48/50 to 50/53 and 47/50. Between
rounds it is not even comparable, because each has its own validation set.

**Decision** (diary of 2026-12-02 13:45, before the end of r3):

- the candidate is the GGUF that goes to Ollama (the Q4_0 from
  `merge_q4_0.py`), not the adapter;
- the highest sum of `dictation.json` + `dictation-dev.json` (103 cases) wins;
- on a tie, `post-processing.json` (26 cases) decides, and then the end of the
  newest round;
- the merge seed is not chosen by the cases;
- only the chosen one is measured on `dictation-test.json`, once, and the number
  goes out as it came.

**Result:** r2 won (52 + 49 = 101, against r3's 52 + 48 = 100). On the blind
test, through `llama-server` on the CPU, r2 got 45 of 50. Haiku 5.5 got 46 and
gemma4:12b on the GPU, 45. Each misses different cases.

**Why it matters:** `dictation-dev.json` guided the rounds' data, so its numbers
and those of `dictation.json` pull upward. `dictation-test.json` is the only
number without that bias, and it stops being blind the moment you choose by it.

**How to apply:** in a new round, write the rule in the diary before measuring.
To compare with this result, measure the new candidate on the test once. If the
test starts guiding decisions, create another blind set. A difference of 1 or 2
cases between candidates is not a signal.

**Evidence:** `tools/finetune/PLAN.md` (13:45, the rule; 15:00, the choice and
the test); `tools/finetune/out/r2-q4qat-cpu-*.txt`, `r3-q4qat-cpu-*.txt`,
`r2-q4qat-cpu-ditado-teste.txt`; ENVIRONMENT-FINDINGS §21.
