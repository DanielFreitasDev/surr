---
name: surr asks the local LLM not to think and to use temperature 0, and suggests the measured model
description: reasoning_effort none and temperature 0 in the Ollama and llama.cpp profiles; the page suggests surr-ditado:e2b (since 0.6), gemma4:12b (GPU) and nemotron-3.5-bolt (CPU), without making them the default.
type: project
category: decision
date: 2026-12-01
updated: 2026-12-02
---
The `ollama` and `llamacpp` profiles send reasoning off, `temperature` 0 and
`presence_penalty` 0. The Post-processing page shows, with Ollama chosen, the
models that won the measurement: `gemma4:12b-it-qat` with a video card and
`nemotron-3.5-bolt:e4b` with a smaller card or only the processor. Since 0.6,
the suggestion starts with `surr-ditado:e2b`, installed by a button on the same
page.

**Problem/Context:** Daniel asked for a measured reference of the best small
local LLM for post-processing, on the GPU and the CPU (2026-12-01). 21 models
were measured through surr's path ([performance](performance-local-llm-postprocessing.md)).
Without the two changes, a good part of the 2026 models thought for 1.4 to 60 s
or came back empty. With them, they answer in under 1 s on the GPU. The more
random ones also erred more: qwen3.5:4b went from 43 to 48 correct cases.

**Why this way:**

- `reasoning_effort: "none"` is the only field Ollama's compatible API obeys
  (0.33.2 and 0.40.19). On the 2025 qwen3, which always thinks, the reasoning
  comes in the text closed by `</think>`, which `stripReasoning` removes. The
  result is the same as before, never worse
  ([note](failed-disable-qwen3-reasoning-in-ollama.md)).
- The temperature is sent explicitly because, without it, Ollama used 1.0 up to
  0.40.13 and the model's default afterwards (on qwen3.5, 1.0 with penalty 1.5).
  So each version would give a different result. No model got worse with 0
  beyond the variation between repetitions. Only the measured profiles changed:
  LM Studio, vLLM and Jan remain with no extra field.
- The suggestion is text only (`LlmProfile::modelHint`), only on the local
  profiles and never becomes the default. Models change, and the same rule holds
  for `defaultModel`.
- **The fine-tuned E2B comes first, but not alone (2026-12-02).** It ties with
  gemma4:12b (52/53, 45/50 on the blind test and 26/26 on the other factory
  prompts) with a fifth of the memory, on the GPU or the CPU. The training used
  only the factory prompts; with a user-written prompt, it was not measured.
  That is why gemma4:12b and nemotron-3.5-bolt stay in the suggestion, as
  "general models". Nothing was removed from it: the project's rule is to add.
- **Old Ollama:** before 0.11.5, the field does not exist and is ignored. From
  0.11.5 to 0.12.3 (August and September 2025), validation only accepts "high",
  "medium" and "low", and "none" returns HTTP 400 on any model. From 0.12.4 on,
  it turns reasoning off. On that 400, `LlmClient` repeats the request once,
  without the field and within the same deadline: whoever stayed on one of
  those versions gets the old post-processing, without the gain. The suggested
  models require 0.30.5 or newer, so the repetition only serves older models.

**Discarded alternatives:**

- Ollama's native API (`/api/chat` with `think: false`) also turns qwen3 off,
  but requires a third dialect in `LlmClient` (different request, response,
  errors and limit). The gain would be only on the 2025 qwen3, which loses to
  the new models anyway.
- Asking for a larger context through the API: `/v1` ignores `num_ctx`. What
  remains is the service's configuration ([gotcha](gotcha-ollama-in-postprocessing.md)).
- Asking for the version (`/api/version`) before sending the field: one more
  request on every dictation, and only for Ollama. The repetition only costs
  something to whoever is on a 2025 version that refuses the field.
- Pre-warming the LLM when the key is pressed, as the transcription engine
  does: postponed. On gemma4 and qwen3.5 on the CPU, an extra request rereads
  hundreds to thousands of tokens and can delay the short dictation instead of
  speeding it up.

**How to apply:** to measure again (new models), use the method of
ENVIRONMENT-FINDINGS §19 and update together the `modelHint`, the README table and the
performance topic. For a new local provider, only send `temperature` after
measuring with surr.

**Evidence:** ENVIRONMENT-FINDINGS §19; `LlmClientTest::providerQuirks` (the Ollama and
llama.cpp body), `LlmClientTest::ollamaThatRefusesReasoningEffort` (the 0.12.3
400, the repetition without the field and the deadline) and
`LlmClientTest::everyProfileLoads` (suggestion only on the local ones).
