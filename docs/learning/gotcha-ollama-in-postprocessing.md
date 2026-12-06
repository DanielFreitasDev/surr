---
name: Ollama in post-processing: version, 4096 context, first load, cache, RAM on the CPU and the Hugging Face pull
description: 2026 models require a new Ollama; the default context cuts ~5 min dictations and /v1 ignores num_ctx; qwen3.5 on the CPU rereads 500 tokens; ollama ps underestimates RAM; 0.11.5 to 0.12.3 refuse "none"; ollama pull hf.co/ of Gemma 4 comes without the recipe unless the repository ships template, params and system; ollama rm of a test unloads the model in use from the same file.
type: project
category: gotcha
date: 2026-12-01
updated: 2026-12-02
---
Ollama brings ten gotchas for post-processing, and almost none shows up as a
clear error: the version, the context, the timeout, the first load, the
sampling, the instruction cache on qwen3.5 models on the CPU, the RAM that
`ollama ps` reports, the reasoning in the 2025 versions, the recipe that
`ollama pull hf.co/…` delivers and the `ollama rm` that unloads another model.

**Problem/Context:** measurement of local LLMs with surr on 2026-12-01
(Ollama 0.33.2 and 0.40.19, RTX 3060, Ryzen 5 4600G; ENVIRONMENT-FINDINGS §19).

1. **Version.** A new model fails on `ollama pull` with
   `412: requires a newer version of Ollama` (lfm3 and bonsai-2 on 0.33.2).
   `ollama show <model>` shows the minimum in `requires`:
   `nemotron-3.5-bolt:e4b` asks for 0.40.10, `mimo-v2.6:9b` 0.40.15;
   `gemma4:12b-it-qat` runs since 0.30.5.
2. **4096 context.** It is Ollama's default with less than 24 GiB of video
   memory. The Natural dictation prompt takes ~2,310 tokens. A dictation of 824
   words (~5 min of speech) enters with 3,196, leaving ~900 for the answer, and
   it is cut in the middle of a sentence (`finish_reason: length`). surr reports
   `truncated` and pastes the original. The practical limit is ~750 words
   (~4.5 min of speech). The compatible API **ignores** `options.num_ctx` and
   `num_ctx` in the body (0.40.19): surr cannot solve this alone. The way out is
   `OLLAMA_CONTEXT_LENGTH=8192` in the service, or a Modelfile with
   `PARAMETER num_ctx 8192`. With 8192, gemma4:12b, ornith-1.5:9b and
   nemotron-3.5-bolt finished the whole text. gemma4:12b used 0.3 GB more video
   memory.
3. **Timeout.** The same 5 min of speech take 27.9 s on gemma4:12b, 19.3 s on
   ornith-1.5:9b and 5.2 s on nemotron-3.5-bolt (GPU). With the default timeout
   of 30 s, a long dictation on gemma4:12b is at the limit: raise it to 60 s.
4. **First load.** After updating Ollama or turning the machine on, the first
   load of each model took 36 to 65 s (cold disk). The following ones take 3 to
   7 s on the GPU. The model leaves memory after 5 min idle
   (`OLLAMA_KEEP_ALIVE`).
5. **Sampling.** Without `temperature` in the request, the compatible API used
   1.0 up to 0.40.13 and, since 0.40.14, uses the model's default (release
   note). On qwen3.5, the default is 1.0 with presence penalty 1.5. surr now
   sends 0 for both
   ([decision](decision-local-postprocess-model.md)).

6. **Instruction cache on the CPU.** The Natural dictation prompt is the same in
   every dictation, and Ollama's `llama-server` reuses it. On the `qwen35`
   architecture, which is partly recurrent, it is only possible to go back to a
   resume point (*checkpoint*). On `qwen3.5:4b`, the only point that works is
   ~512 tokens before the end of the previous request, and each dictation
   rereads ~500 tokens of the instruction. That is 8.4 s at 60 tokens/s on the
   Ryzen 5 4600G (`restored context checkpoint (pos_min = 1819…)`, then
   `prompt processing, n_tokens = 504 … 8.42 s`). On the GPU it is milliseconds.
   `ornith-1.5:9b`, of the same architecture, resumes right before the message
   (`pos_min = 2291`) and rereads 36 tokens. llama.cpp directly, with
   `qwen3.5:4b`, also rereads 36 (2.2 s per dictation). The probable difference:
   qwen3.5's text is assembled by Ollama itself (`renderer` in `ollama show`),
   and ornith's comes from the file's chat template. `mimo-v2.6` also has a
   `renderer`, but was not measured on the CPU. The gemma4 models and
   nemotron-3.5-bolt, which is gemma4, do not suffer from this: ~2 s per
   dictation on the same CPU.
7. **RAM on the CPU.** `ollama ps` underestimates the size: on Ollama without a
   GPU, it said 3.0 GB for `nemotron-3.5-bolt:e4b`, and `llama-server` held 8.1
   GiB of RSS, almost all anonymous memory. On `gemma4:e4b-it-qat`, 5.5 GB
   against 6.1 GiB; on `gemma4:12b-it-qat`, 7.7 GB against 8.2 GiB. To say how
   much RAM a model needs, measure the process RSS (`/proc/<pid>/status`).
8. **Reasoning on the 2025 Ollama.** Before 0.11.5, the compatible API ignores
   `reasoning_effort`. From 0.11.5 to 0.12.3, it passes "none" along as text,
   and validation only accepts "high", "medium" and "low": HTTP 400 on any
   model (`invalid think value: "none" (must be "high", "medium", "low", true,
   or false)`, reproduced with the 0.12.3 binary). From 0.12.4 on, "none"
   becomes `false`. surr repeats the request without the field on that 400
   ([decision](decision-local-postprocess-model.md)).
9. **`ollama pull hf.co/…` with Gemma 4 (2026-12-02).** Hugging Face builds, for
   Ollama, a manifest from the GGUF. For the repositories
   `google/gemma-4-E2B-it-qat-q4_0-gguf` and `ggml-org/gemma-4-E2B-it-GGUF`, it
   brings a generic Go TEMPLATE, with `<bos>` only inside the system block, and
   parameters with only `stop`. It does not bring `RENDERER gemma4` (the text
   assembled by Ollama itself, which is that of the library's `gemma4` models),
   nor temperature 0, nor `num_ctx` 8192. A model fine-tuned with that recipe is
   measured one way and used another. The 0.6 button creates the model through
   `/api/create` with the catalog's recipe
   ([architecture](../ARCHITECTURE.md)).
   **The solution, in the repository:** the Hub reads the `template` (Go),
   `params` (JSON) and `system` files from the repository, when they exist.
   `Daniel178452/surr-ditado-e2b` ships the three: `template` assembles the same
   text as `RENDERER gemma4` for text messages
   (`<bos><|turn>system\n…<turn|>\n<|turn>user\n…<turn|>\n<|turn>model\n`);
   `params` gives temperature 0, `num_ctx` 8192 and the stops; `system` is the
   Natural dictation prompt. Two subtleties: llama-server's executor strips the
   leading `<bos>` from the prompt, because Gemma 4's tokenizer already adds it;
   and the Go template has no trim function, while `RENDERER` trims the ends of
   each message (surr already sends them trimmed). With that, the `pull` gives
   the same answers and the same tokens as the `Modelfile`.
10. **`ollama rm` of one name unloads the loaded model that uses the same file
    (2026-12-02).** Before deleting, `ollama rm` asks the server to unload the
    model (an `/api/generate` with `keep_alive` 0), and the scheduler finds the
    runner by file, not by name. A test model created from the same GGUF, when
    removed, takes down the daily one, even with `OLLAMA_KEEP_ALIVE=-1`; it only
    comes back on the next request, with a cold load (3 s on the card). Test
    recipes on an isolated Ollama (own `OLLAMA_HOST` and `OLLAMA_MODELS`), as
    `check-ollama.sh` and `tools/e2e/post-model.sh` do.

**Why it matters:** each item fails silently. The text arrives, but without
post-processing, slow, or different from one version to another. Without
knowing this, someone may blame the model or surr.

**How to apply:** before recommending a model, check `requires`. For a long
dictation, adjust the context and the timeout. On the CPU, the cold load (13 to
138 s, depending on the model) blows the 30 s timeout: the first dictation after
5 min idle goes out without post-processing. Recommend
`OLLAMA_KEEP_ALIVE=-1` and avoid qwen3.5 through Ollama. Memory, by RSS, never
by `ollama ps`. Measure latency with the model already loaded (pre-warm before
measuring) and once with the cold load. To test without touching the service,
bring up a second instance (`OLLAMA_HOST=127.0.0.1:<port>`, same
`OLLAMA_MODELS`, `OLLAMA_NOPRUNE=1`).

**Evidence:** ENVIRONMENT-FINDINGS §19; answers cut at `finish_reason: length`
with `-c 4096` in Ollama's `llama-server` log; Ollama 0.40.14 release note
("OpenAI-compatible endpoints no longer override a model's packaged sampler
defaults"); Ollama source (`openai/openai.go` and `api/types.go` at tags
v0.11.4, v0.11.5, v0.12.3 and v0.12.4) and
`LlmClientTest::ollamaThatRefusesReasoningEffort`. Item 9: manifest from
`https://hf.co/v2/google/gemma-4-E2B-it-qat-q4_0-gguf/manifests/latest`
requested with `User-Agent: ollama/0.40.19` (159-byte template, `params`
`{"stop":["<bos>","<|turn>","<turn|>","<|turn>user"]}`), compared with
`ollama show --modelfile surr-ditado:e2b` (`RENDERER gemma4`, `PARSER gemma4`,
`num_ctx 8192`, `temperature 0`). The Ollama library's `gemma4:12b-it-qat` also
comes with `RENDERER gemma4` and `PARSER gemma4` (`ollama show --modelfile`). The
solution: Hub documentation (`hub-docs/docs/hub/ollama.md`, "Custom Chat
Template and Parameters"); Ollama v0.40.19 source (`model/renderers/gemma4.go`,
`renderer.go` and `llm/llama_server.go`, `completionPrompt`); and
`tools/finetune/publication/check-ollama.sh --hf Daniel178452/surr-ditado-e2b`
on 2026-12-02, on an isolated Ollama on the processor only: the `pull` against
the `Modelfile` gave equal tokens and answers in the 129 cases (dictation, dev
and other prompts), with the recipe run twice as a control, and `ollama run` and
`curl` without a system message returned the clean text. Item 10: on this
machine's Ollama, `surr-ditado:e2b` (loaded forever) disappeared between 16:15
and 16:59 on 2026-12-02, after two `ollama rm` of test models from the same GGUF
(the log shows an `/api/generate` before each `/api/delete`); on an isolated
Ollama, `used:1` loaded with `keep_alive` -1 left `ollama ps` right after
`ollama rm test:1`.
