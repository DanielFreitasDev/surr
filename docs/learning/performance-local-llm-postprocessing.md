---
name: Which local LLM to use for post-processing, on the GPU and on the CPU
description: 21 models measured with surr; gemma4:12b wins on the GPU (52/53, 0.9 s), nemotron-3.5-bolt:e4b on the CPU (49/53, 2.4 s); qwen3.5 on the CPU only through llama.cpp; Claude Haiku 5.5, in the cloud, is one case and ~0.2 s ahead; an E2B fine-tuned for surr gets 52/53 in 1 s on the CPU with 3.5 GiB (tools/finetune) and, since 0.6, leads the suggestion.
type: project
category: performance
date: 2026-12-01
updated: 2026-12-02
---
On the GPU, `gemma4:12b-it-qat` is the best. On the CPU, `nemotron-3.5-bolt:e4b`
gives the best quality under 3 s per dictation, with ~8 GiB of free RAM. With
less, use `gemma4:e4b-it-qat` (~6 GiB). With the factory prompts, the E2B
fine-tuned for surr (`surr-ditado:e2b`) ties with gemma4:12b using a fifth of the
memory, on the GPU or the CPU (last item).

**Method:** `surr-probe-llm --eval tools/eval/dictation.json` (53 cases, Natural
dictation prompt, 30 s timeout), Ollama 0.40.19 with what surr now sends
(reasoning off, temperature 0). A case counts as right when the model's own
answer passes; falling back to the original only counts in the empty case. RTX
3060 12 GB and Ryzen 5 4600G (6 cores, AVX2), 2026-12-01.

| Model | Right | GPU | Video | CPU, warm | CPU, cold | RAM on CPU |
|---|---|---|---|---|---|---|
| gemma4:12b-it-qat | 52/53 · 26/26 | 0.87 s | 7.6 GiB | 5.6 s¹ | 138 s | 8.2 GiB |
| ornith-1.5:9b² | 51/53 · 26/26 | 0.47 s | 6.2 GiB | 6.1 s (p90 17 s) | 76 s | — |
| mimo-v2.6:9b | 50/53 | 0.64 s | 6.2 GiB | — | — | — |
| nemotron-3.5-bolt:e4b | 49/53 · 25/26 | 0.22 s | 6.2 GiB | **2.4 s** | 51 s | 8.1 GiB |
| ministral-3:8b | 49/53 · 21/26 | 0.36 s | 6.2 GiB | 4.2 s¹ | 88 s | — |
| qwen3.5:4b | 48/53 · 25/26 | 0.46 s | 3.7 GiB | 10.2 s¹ ³ | 45 s | — |
| gemma4:e4b-it-qat | 47/53 · 24/26 | 0.28 s | 4.0 GiB | 2.2 s | 34 s | 6.1 GiB |
| gemma4:e2b-it-qat | 39/53 | 0.19 s | 2.6 GiB | 1.1 s¹ | 13 s | — |

The second number in "Right" is the `post-processing.json` set (26 cases with the
other prompts). "Video" is what `nvidia-smi` shows beyond the desktop, with the
4096 context. "RAM on CPU" is the RSS of Ollama's `llama-server` without a GPU,
after one dictation. `ollama ps` reports much less (3.0 GB on nemotron), and does
not serve for sizing. ¹ Only the first 12 cases. ² License not declared on
Ollama. ³ See item 6 of the
[gotcha](gotcha-ollama-in-postprocessing.md): through llama.cpp, 2.2 s.

- **The smallest fell behind:** from 27 to 39 right cases (qwen3.5 0.8b and 2b,
  gemma4:e2b, granite4.2:3b, ministral-3:3b, lfm3:1.7b, nemotron-3-nano:4b,
  bonsai-2:4b). Others that lost, measured only with the default sampling:
  granite4.2:8b (40), bonsai-2:9b (37) and lfm2.5:8b (26, 2.7 s).
- **The 2025 qwen3:4b**, previously cited in the README, always thinks: 18 to 30 s
  per dictation, and half overflowed the timeout.
- **Who thinks by default** (direct probe on `/v1`, model loaded): qwen3.5 (4b and
  9b), gemma4:12b, the granite4.2, nemotron-3-nano, mimo and ornith; from 1.4 to
  29 s on a short sentence. gemma4:e4b, nemotron-3.5-bolt and ministral-3 do not.
  With surr's `reasoning_effort` "none", all answer in 0.2 to 0.5 s.
- **llama.cpp b12909 × Ollama**, same files: same quality. On the GPU, same speed
  on gemma4:12b (0.88 s) and ornith; 27% faster on qwen3.5:4b. On the CPU, ~20%
  faster on gemma4:e4b (1.55 s) and nemotron (1.66 s), and 4.6 times on
  qwen3.5:4b (12 cases).
- **First dictation on the CPU, with the model out of memory:** it blows the 30 s
  and pastes the original. The next takes 20 s (nemotron) or 4 s (gemma4:e4b),
  and from then on ~2 s. On the CPU, keep the model loaded
  (`OLLAMA_KEEP_ALIVE=-1`).
- **Alongside local transcription:** gemma4:12b loaded and Whisper Turbo on the
  same RTX 3060 reached 10.0 of 12 GB, and the transcription worked.
- **First request after loading, on the GPU:** 2.45 s, against 0.64 s on the
  following ones (gemma4:12b, RTX 3060, short dictation, 8192 context). Ollama
  reads the whole instruction only on the first request and reuses that start on
  the following ones. Loading the model with `/api/generate` without a prompt
  does not help with that reading. With the model out of the card, the refinement
  took 6.4 s (2026-12-01, 4096 context). Measured on 2026-12-02 with surr 0.5.0
  installed (`tools/e2e/dictation.sh --bin /usr/bin/surr`) and Parakeet Ultra on
  Vulkan.
- **Against the cloud (Claude Haiku 5.5, 2026-12-02):** 53/53 in the 3 rounds,
  0.61 s on average, and 26/26 in 0.68 s. gemma4:12b, the same morning: 52/53 in
  0.84 s and 26/26 in 0.72 s. The difference is a single case, `regras-variantes`
  ("medrequest" in place of "merge request"), which gemma4:12b gets wrong in
  every round, on Ollama and on llama.cpp. In the daemon, this error does not
  reach the pasted text: the Replacements run before and after the LLM
  (`TextPipeline`), case-insensitively, and swap "medrequest" and "MedRequest"
  for "merge request". The probe measures only the model's answer. On a long
  dictation (~5 min of speech), 5.7 s against 27.7 s, both complete. The local one
  stays ~0.2 s behind on a short dictation, with no cost per use, no internet and
  without the text leaving the machine.
- **Ollama or llama.cpp:** with a graphics card, Ollama. On gemma4:12b it gives
  the same quality and the same speed, and Ollama downloads, loads and unloads
  the models by itself. On llama.cpp, the model file and the `llama-server`
  options (GPU layers, context, port) are up to whoever uses it. It only pays off
  on the processor (~20% less time) or with qwen3.5.
- **An E2B fine-tuned for surr (2026-12-02):** Gemma 4 E2B fine-tuned for Natural
  dictation (`tools/finetune/`, `surr-ditado:e2b`) got 52/53 in the 2 rounds and
  26/26 by the same method: 0.17 s on the GPU, with +1.6 GiB of video, and 1.0 s
  on the CPU, with 3.5 GiB of RAM and a cold load of 13 s. On the 50-case blind
  test, 45, like gemma4:12b (Haiku 5.5, 46). Long dictation takes 7.7 s on the
  GPU and 67 s on the CPU. Until 0.5 it stayed out of the suggestion and the
  table, because the 3.3 GB file only existed on the training machine. Since 0.6
  (2026-12-02) it is on Hugging Face, the page installs it into Ollama with a
  button, and the suggestion starts with it. The training used the factory
  prompts (26/26 on the other prompts, like gemma4:12b); with a user-written
  prompt, it was not measured, so the general models stay in the suggestion. The
  table stays with the 21 general ones; the E2B has its own section in the
  README. How to recreate it, the process and the numbers:
  [`tools/finetune/`](../../tools/finetune/README.md).

**How to apply:** the suggestion on the Post-processing page and the README table
come from here. When measuring again, repeat the method and update the three
together.

**Evidence:** ENVIRONMENT-FINDINGS §19 (complete tables, commands, logs) and §20
(the machine and the versions). Scripts and raw data of each case, by
configuration and round, in [`tools/llm-bench/`](../../tools/llm-bench/README.md).
