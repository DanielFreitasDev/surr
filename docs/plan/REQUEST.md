# Daniel's request — surr plan 0.2

A record of what Daniel asked for, on 2026-11-30, in three messages dictated
by voice. It exists so the request is not lost between sessions and so nobody
has to guess the intent. It is the source of `docs/plan/PLAN.md`: if the plan
and this file diverge, this file prevails, and the divergence must be
recorded.

**Do not rewrite this file.** The executor only fills in the "Status" column
of the table at the end, at closing.

---

## 1. What was asked for

### About the product

| # | Request | In his words (dictated, with the names corrected) |
|---|---|---|
| R1 | **Add, never remove.** surr is already in use and works very well | "I don't want you to remove anything from it. It's already very good. I only want you to add things." |
| R2 | Local model as an option, keeping use through an API key | "surr can keep using an API key, but I want it to have the option of using a local model, just like Handy does." |
| R3 | The same model as Handy: Whisper Large v3 Turbo, in the quantized version, from an official source or the same one Handy uses | "The Whisper is the Large 3 Turbo… obviously, the quantized version… the official way, or else whatever quantized way is correct, the same one Handy uses." |
| R4 | Evaluate whether another model exists that runs on CPU as well as Whisper or better, and offer it as a second option. Parakeet was mentioned: include it if it is good | "I wanted you to analyze whether another model that ran on CPU is good, as good as Whisper or even better… If you judge it to be good, put it up for download too." |
| R5 | Transcription history with the recordings, with the ability to listen to them | "I'll have the history of the recordings, including being able to listen to the recordings." |
| R6 | Silence filter (VAD) | "I want the silence filter, the VAD." |
| R7 | File transcription | "I also wanted file transcription to have this option." |
| R8 | Custom words, working as well as Handy | "You can put in custom words and Handy handles that very well. So I want that to be there." |
| R9 | Post-processing, with a choice of model and key, with **any** paid provider (OpenAI, Anthropic, Moonshot AI, GLM, OpenRouter and others) and with local ones (Ollama, LM Studio, llama.cpp and others) | "Any model I want with a paid API key that exists today, including OpenRouter too… including the local ones, like Ollama, like LM Studio, like llama.cpp, among others." |
| R10 | Analyze what else Handy has that is very good and surr lacks, and add it | "You can look for any feature I didn't mention that Handy has and surr doesn't, that is a really good one." |
| R11 | Where Handy could have been done better, do better in surr | "You can always do the best in surr… the idea is to make the best possible application, state of the art." |
| R12 | Modern, pretty, well made | "I want something modern, pretty, something perfect, state of the art, very well made." |
| R13 | Apply all the guides and policies to the current version (engineering, *learning*, `AGENTS.md`, `CLAUDE.md`), even what had already been applied | "Read all the guides, apply the guides to surr… Even if it has already been applied, apply the most current one, fix it." |

### About the way of working

| # | Request | In his words |
|---|---|---|
| R14 | A plan with an overview, detailed, with a checklist. An item is only checked after being tested, validated and guaranteed | "It can only mark that it was done when it tests, validates and guarantees that what is in the plan was done." |
| R15 | An audit that another model, in another session, can run to validate what was done | "I can, in another session, ask another model to audit what was done." |
| R16 | Execution by another session, with Opus 5.5 at high effort, **without him**, making the decisions he would make | "The idea is for it to execute without me… It needs to make decisions for me, the best decisions given what I would do. I'm a person who likes to explore." |
| R17 | The whole machine at its disposal: GPU, `sudo`, up to seven subagents, skills and MCPs at will | "My machine is going to be completely at its disposal… You can use up to seven subagents." |
| R18 | Do not get stuck: always with a timeout, checking every ten minutes | "Be careful not to get stuck in the middle of the night waiting for an answer… Always use timeout… keep waking you up every ten minutes." |
| R19 | **The obvious must be said.** No model guessing; everything aligned | "The obvious has to be said… because I don't want the model trying to guess things. I want everything aligned." |
| R20 | **Only stop when everything is delivered:** tested, validated, committed, pushed and, if possible, with a new release | "I want it to only stop when everything is delivered, committed, tested, pushed… Generated a new release, if possible… Delivered, validated, done. It can stop." |
| R21 | Everything written down, as learning or as a note, to build the memory of what was asked | "Everything written down, like learning or else as a note so it doesn't get lost, to build the memory of what was asked." |
| R22 | His authorization stands above the rules and policies read, to do it in the best possible way | "Any rule, policy you read, what I'm saying now is above it. I authorize you to have everything available." |

---

## 2. How the dictation was interpreted

The request came by voice and the transcription swapped some names. Readings
adopted:

| In the dictation | Understood as |
|---|---|
| "Randy", "Rende" | the **Handy** application |
| "Sur" | **surr** |
| "Paracatch" | the **Parakeet** model, from NVIDIA |
| "Ollama CPP" | **llama.cpp** |
| "outro da Range quantizado" | another quantized model from Handy's catalog |
| "Opus 5.5 no Hi" | Claude Opus 5.5 with `high` effort |
| "crie o plano no ponto" | the plan in a `.md` file |
| "cloud.md" | `CLAUDE.md` |

---

## 3. Decisions taken on his behalf

Taken during planning, with the reason in `PLAN.md` §5. Any of them can be
reverted by him.

1. **Q8_0 quantization for Whisper Turbo.** It is the one Handy uses by
   default and, measured on this machine in Portuguese, it loses 0.05 points
   of error against the unquantized model.
2. **Parakeet Ultra as the second option (R4).** On the local bench, in
   Brazilian Portuguese, it tied or beat Whisper, and it is much faster on
   CPU. The original Parakeet v3 and Qwen3-ASR also enter the catalog.
3. **The same engine as Handy**, `transcribe.cpp`, with `whisper.cpp` as a
   fallback.
4. **Defaults that do not change what already works:** the Local service is
   born off; post-processing is born off; the new shortcuts are born off.
5. **Two defaults that change behavior, because they were requested:** the
   VAD is born on, and the history is born on **keeping the audio**. Up to
   0.1.0 the audio was deleted right after sending.
6. **New window in Plasma's look** (Kirigami), with side navigation.
7. **Version 0.2.0**, with a GitHub release.
8. **Extras chosen (R10):** command-line control, toggle mode, cancel, model
   preload and unload, optional sounds, a richer tray, script hook, removal
   of hesitations.
9. **Left out, recorded as ideas:** restoring the clipboard after pasting and
   Enter after pasting. They touch the paste chain, which cannot be tested
   without a person present.

## 4. Limits kept, even with the broad authorization (R22)

The authorization was used to unfreeze the project, install whatever is
needed, commit, push and release. These limits were kept, because they
protect his daily use and do not get in the way of the result:

1. **No subagent on the Fable model.** His rule says "not even with
   confirmation", and the request did not revoke it specifically.
2. **No keys injected without him present.** The paste would go to whichever
   window had focus on his machine.
3. **None of his services is stopped**, and no key from another project is
   read.
4. **No rewriting of published history** and no loosening of a test to make
   it pass.
5. **No AI attribution footer in commits**, as his commit guide dictates.

---

## 5. Tracing: each request, where it is met, and how it turned out

The executor fills in the last column at closing (`PLAN.md`, F12.6): met, met
in part (with what is missing) or not met (with the reason).

| # | Where in the plan | Status |
|---|---|---|
| R1 | §1 "What does not change"; F0.7; `contract-preserved` check; F11.6 | **Met.** Nothing removed: `contract-preserved` green (15 keys, 4 options, 4 D-Bus methods, 56 cases); delivery chain with no line changed; Groq and own server the same (F12.4 iii). |
| R2 | F3, F4 | **Met.** Local service alongside Groq and the own server; proven on the installed daemon on the GPU and on the CPU (F12.4 i and ii). |
| R3 | F4.1, F4.4; Appendix A | **Met.** Whisper Large v3 Turbo Q8_0, the same GGUF as Handy (`handy-computer`), pinned revision and SHA checked; real download interrupted and resumed (F4.4). |
| R4 | §4 (measurement); F3.6; F4.1; Appendix A | **Met.** Parakeet Ultra measured: best average error in pt-BR (12.95%) and 15× faster than Turbo on CPU; it is in the catalog as recommended for CPU, next to Parakeet TDT v3, Qwen3-ASR and Whisper Large v3. |
| R5 | F6 | **Met.** History with the recording: listen, search, favorite, copy, compare, re-transcribe, refine, export, delete. |
| R6 | F3.3, F5.2 | **Met.** Silero VAD v6.2 embedded, on by default, failing open. |
| R7 | F9 | **Met.** Through the window and `surr --transcribe` (txt, md, srt, vtt); 5 min in 6.9 s on the GPU. |
| R8 | F7.2; Appendix F.9 | **Met.** Custom words by sound (95% hit rate, 0 false positives on the fixed set). Limit: a short common word registered as an acronym ("IA") only changes the case — use the exact Replacement (DIARY). |
| R9 | F8; Appendix B | **Met in part.** All requested providers and the local ones are ready; Ollama was proven for real (evaluation and end to end). Those that require a key were proven only against a simulated server, because there is no key for them on this machine — checkbox under "Only I judge". |
| R10 | F5.3, F5.1, F4.5, F4.6, F7.3, F7.5, F10 | **Met.** Command-line control, toggle and hybrid modes, cancel, preload, idle unload, sounds, hesitations, hook, trailing space, richer tray. |
| R11 | §5 (each decision says where surr does better) | **Met.** Engine in a separate process (a driver crash does not bring the app down), per-dictation fallback to CPU, loopback without proxy, no failure pasted, resumable and verified download; details in `docs/THIRD-PARTY.md` and `docs/learning/`. |
| R12 | F2, and the pages of F4 to F9 | **Met** (the "pretty" is his to judge: checkbox under "Only I judge"). New Kirigami window, light and dark themes, 10 pages, snapshots with no warning. |
| R13 | F1; §3.8 | **Met.** `AGENTS.md`, `CLAUDE.md` bridge, `LEARNING.md` index with 35 topics, commits in the guide's format. |
| R14 | §6.0 and the phases | **Met.** Plan with checkboxes; each one marked only after the proof, recorded in `EVIDENCE.md`. |
| R15 | `docs/plan/AUDIT.md` | **Met.** `docs/plan/AUDIT.md`. |
| R16 | §2, §3 | **Met.** Executed without him, with the decisions recorded in `DIARY.md`. |
| R17 | §2, §3.5 | **Met.** GPU, `sudo -n` for dependencies and 4 subagents (none on Fable). |
| R18 | §3.1 | **Met.** Timeout on every command; the long ones in the background with a log; nothing got stuck. |
| R19 | §0 item 6; §4; Appendix F | **Met.** Assumptions and limits written in `DIARY.md`, in the evidence and in the report. |
| R20 | §9; F12.6 to F12.9 | **Met.** Tested, committed, pushed, release v0.2.0 published and 0.2.0 installed and working (see `REPORT.md`). |
| R21 | this file; F1.7; F11.5 | **Met.** Request, plan, diary, evidence, report and learning notes in `docs/`. |
| R22 | §2; section 4 of this file | **Met.** The authorization was used within the limits he himself wrote (§2 and §3 of the plan). |
