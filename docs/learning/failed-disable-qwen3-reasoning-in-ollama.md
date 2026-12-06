---
name: Qwen3's reasoning cannot be turned off through Ollama's compatible API
description: the 2025 qwen3 always thinks through /v1; reasoning_effort none puts the reasoning in the text, closed with </think>, which surr removes. On the 2026 models that think, the same field turns it off.
type: project
category: failed
date: 2026-12-01
updated: 2026-12-01
---
Through the OpenAI-compatible API, `qwen3:4b` always thinks.
`"reasoning_effort": "none"` only changes **where** the reasoning appears: in
`content`, with no opening `<think>` and **with** `</think>` at the end. surr's
`stripReasoning` removes that stretch. On the 2026 models that think (qwen3.5,
gemma4:12b, granite4.2, nemotron-3-nano, mimo-v2.6, ornith-1.5), the same field
really turns reasoning off, and surr started sending it to Ollama
([decision](decision-local-postprocess-model.md)).

**Problem/Context:** `qwen3:4b` thinks before answering. In post-processing
that costs ~30 s and sometimes blows the token limit.

**What was tried** (Ollama 0.33.2, `POST /v1/chat/completions`):

- `"think": false` → ignored: the reasoning stays in the `reasoning` field
  (832 characters for "say hi"). Also ignored on 0.40.19.
- `"reasoning_effort": "none"` → the reasoning goes into `content`.
  **Correction (measured again on 2026-12-01):** the first test used
  `max_tokens` 200, which cut the reasoning before the `</think>`, and that is
  why it looked "unmarked, impossible to separate". With 1500 tokens, the text
  ends in `…</think>`, followed by the corrected sentence, on 0.33.2 and on
  0.40.19. surr asks for at least 4096 tokens and removes everything up to the
  `</think>`.
- `/no_think` in the system message → 793 characters in `reasoning`.

**Why it matters:** whoever uses the 2025 qwen3 stays at 18 to 30 s per
dictation, and often the deadline blows and falls back to the original, with or
without the field. Only the native API (`/api/chat` with `think: false`) turns
it off, and surr speaks the compatible dialect. Sending `reasoning_effort`
never makes things worse: qwen3 stays the same, and the new models that think
become 10 to 190 times faster (gemma4:12b from 5.1 to 0.5 s; qwen3.5:4b from
57.7 to 0.3 s on 0.33.2).

**How to apply:** for fast local post-processing, use a 2026 model (see
[performance](performance-local-llm-postprocessing.md)), not qwen3. surr stays
safe with qwen3: deadline, fallback to the original and removal of the marked
reasoning.

**Evidence:** `docs/ENVIRONMENT-FINDINGS.md` §18 (first test) and §19
(correction: the direct request to `/v1`, described there, and surr's path on
Ollama 0.33.2 and 0.40.19).
