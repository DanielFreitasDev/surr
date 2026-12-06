---
name: Training Gemma 4 E2B on a 12 GB RTX 3060
description: the PLE table stays on the CPU, several speeches per sequence with the prompt only once and a custom mask (including the 512 window), shared K/V only at the answer positions; the audio prevents sdpa at load time.
type: project
category: gotcha
date: 2026-12-02
---
LoRA on Gemma 4 E2B (`tools/finetune/train.py`) fits on the RTX 3060 with
sequences of 6,144 tokens, a peak of 7.9 GiB and ~840 tokens/s. Without the four
cares below, either it does not fit, or the training teaches something else.

1. **The per-layer embedding table (PLE) stays on the CPU.** It is 2.35 B
   parameters (4.7 GB in bf16), more than the rest of the model. It is only
   looked up; `PLEOnCPU` does the lookup on the CPU and sends the result to the
   card. The vision and audio towers leave the model after loading.
2. **The "Natural dictation" prompt has 2,274 tokens** and would dominate the cost
   of each example. Several speeches go in one sequence with the prompt only
   once, but each speech has to see exactly what it would see in an isolated surr
   request: the prompt and itself. Each speech's positions restart right after
   the prompt, and the mask is a dictionary with Gemma 4's two attentions, the
   full and the sliding (window of 512, measured by position difference, not
   index). `--check` compares the loss of each packed example with that of the
   same example alone: averages 0.0981/0.0944, 0.1068/0.1075, 0.0463/0.0422,
   0.0814/0.0814, 0.2705/0.2689, a difference the size of bf16 rounding.
3. **The final 20 layers reuse K/V from the earlier ones.** transformers only
   slices their input by an integer; a patch in `_maybe_slice_kv_shared_inputs`
   accepts the positions tensor, and only the positions that predict an answer
   token go through those layers.
4. **`sdpa` fails at load** ("Gemma4AudioModel does not support … sdpa"): load
   with the default attention and swap only the text model's
   (`language_model.config._attn_implementation = "sdpa"`).

Two more details: the output head has 262,144 tokens and goes through chunks of
512 positions with the softcap of 30 in fp32 (transformers applies it in bf16;
the difference from its head is 0.07 in the logit); and the Hugging Face model's
chat format is identical to that of Ollama's `gemma4` renderer for the small
models (no empty reasoning block), so training and Ollama see the same text.

**How to apply:** on a model with a long, fixed prompt, pack with the shared
prompt and prove the equivalence with an isolated request before training. On an
architecture with a sliding window, the sliding mask also has to respect the
boundary between examples.

**Evidence:** `tools/finetune/train.py` (`PLEOnCPU`, `_slice_kv_shared`,
`build_sequence`, `check_packing`); `tools/finetune/PLAN.md`, diary of
2026-12-02 09:35.
