---
name: A LoRA merged into a QAT model and requantized to Q4_0 loses the adjustment; Ollama 0.40 does not accept an adapter
description: the QAT checkpoint weights sit on the Q4_0 grid and rounding puts them back in place; the separate adapter (llama-server --lora) keeps everything, but Ollama 0.40.19 refuses ADAPTER; writing the adjustment into the official Q4_0 with stochastic rounding (merge_q4_0.py) or merging into a K grid keeps almost everything.
type: project
category: gotcha
date: 2026-12-02
---
The Gemma 4 E2B fine-tuning started from Google's QAT checkpoint
(`gemma-4-E2B-it-qat-q4_0-unquantized`). Its weights already sit exactly on the
Q4_0 grid: each block of 32 is `(q - 8) × d`. The LoRA adds to each weight a
difference smaller than half a step `d`; merging and quantizing again to Q4_0
rounds each weight back to the same `q`, and the adjustment vanishes.

Measured with the adapter from the short training (13 steps), on the CPU, with
`surr-probe-llm` (`tools/finetune/out/`):

| how the adjustment reaches the model | size | dictation.json | dictation-dev.json | median on dev |
|---|---|---|---|---|
| no adjustment (our Q4_0, control) | 3.3 GB | 39/53 | 29/50 | 1.14 s |
| merged and requantized to Q4_0 (`llama-quantize`) | 3.3 GB | 39/53 | 34/50 | 1.09 s |
| official Q4_0 + rounded Δ (`merge_q4_0.py --mode round`) | 3.3 GB | 38/53 | 30/50 | 1.10 s |
| **official Q4_0 + stochastic Δ** (`merge_q4_0.py`) | 3.3 GB | 46/53 | 44/50 | 1.02 s |
| merged into Q4_K_M | 3.4 GB | 46/53 | 42/50 | 1.19 s |
| merged into Q5_K_M | 3.6 GB | 46/53 | 43/50 | 1.24 s |
| merged into Q6_K | 3.8 GB | 47/53 | 44/50 | 1.33 s |
| merged into Q8_0 | 4.9 GB | 47/53 | 44/50 | 1.60 s |
| runtime adapter over the official Q4_0 | 3.3 GB + 105 MB | 47/53 | 45/50 | 1.22 s |

Bench count (`compare.py`, same as `tools/llm-bench/analyze.py`): when the model
fails and surr delivers the original, it only counts as a hit in the empty case.
With the r1 adapter at step 40, the stochastic merge and the runtime adapter hit
and missed exactly the same cases (51/53 and 48/50), with 2.45% of the weights
changing step. On the final r1 (2.96% of the weights), the same, except one case
(`termos-getran`) that only the stochastic merge got right: 51/53, 47/50 and
26/26 against 50/53, 47/50 and 26/26. Imported into Ollama 0.40.19 with
`num_gpu 0` (`ollama_create.sh`, `CPU=1`), the stochastic GGUF loaded in the
`llamacpp` runner (3.6 GB in `ollama ps`, context 8192 from the Modelfile) and
hit and missed the same cases as in `llama-server`.

The merge into Q4_0 changed the answer in only 5 of the 53 dictation cases. The
latencies were measured with the CPU shared with the training on the GPU: they
serve to compare the rows with each other, not as an absolute number.

**The separate adapter is the best on llama.cpp** (`llama-server --lora`,
`convert_lora_to_gguf.py`, 105 MB in f16): it keeps the QAT's Q4_0 intact and
costs ~7% in time. **But Ollama 0.40.19 does not accept an adapter**:
`ollama create` with `ADAPTER` answers "Error: LoRA adapters are no longer
supported". Through Ollama, the adjustment has to come merged into the GGUF.

**Why another grid works:** when the original weight is not on top of the grid
(Q8_0, Q6_K, Q5_K, Q4_K), its position inside the rounding interval is almost
random, and adding Δ changes the rounding with probability |Δ|/d. On average,
the adjustment survives. On top of the grid, the probability is zero.

**The same effect, without leaving Q4_0:** `merge_q4_0.py` copies the official
GGUF and only touches the q values, keeping the QAT scales d. Each weight goes
up or down one step with probability equal to the fraction of Δ/d (stochastic
rounding): on average it receives exactly Δ. The result has the size, the types
and the speed of the official one, and Ollama accepts it. On the short adapter,
0.95% of the weights changed step. The same program with ordinary rounding
reproduces the loss (38/53, 30/50), which confirms the explanation.

The weights of the Hugging Face checkpoint are `(q - 8) × d` rounded to bf16
(5.016 d instead of 5 d): only 52% match the official GGUF bit for bit, and even
so they are on the grid for rounding purposes.

**How to apply:** before concluding that a fine-tuning "did not take", measure
the runtime adapter. For a QAT model, never merge and requantize into the same
format as the QAT. Through Ollama, use `merge_q4_0.py` (or a K grid) and measure
against the runtime adapter.

**Evidence:** `tools/finetune/out/{base-nosso-q4,fumaca-*}-cpu-*.txt`,
`tools/finetune/out/{r1p40,r1}-{lora,q4qat}-cpu-*.txt`, `r1-ollama-cpu-*.txt`;
`tools/finetune/merge_q4_0.py`;
`tools/finetune/export.py`; `tools/finetune/PLAN.md`, diary of
2026-12-02 10:00.
