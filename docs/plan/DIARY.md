# Execution diary of plan 0.2

Reread this (with §3 of the plan and the phase in progress) after any context
summary.

## Status

- **Plan 0.2 completed (2026-12-01 05:20 UTC):** all checkboxes `[x]`; 0.2.0 installed, `main` and tag
  `v0.2.0` pushed, release published. Project frozen again at 0.2.0.
- Restarts of the real daemon: **2 of 4** (F0.5, 2026-11-30 22:58, healthy in 2 s; F12.3, 2026-12-01 02:07,
  installation of 0.2.0, healthy in 3 s)

## Live changes on the machine

| Since | What | How to undo |
|---|---|---|
| ~~2026-11-30 22:57~~ | ~~`systemd-inhibit --what=sleep` for 12 h~~ | **ended 2026-12-01 02:12** (F12.5) |
| 2026-12-01 02:07 | 0.2.0 installed in `~/.local` (daemon in use) | it is the deliverable; way back: `tools/plan/revert.sh` |
| ~~2026-12-01 02:15~~ | ~~F12.4: `surrrc` altered during the rounds~~ | **ended 02:10 (UTC 05:10)**: restored, SHA equal, clean `diff` |

- 2026-12-01 00:53: removed `~/.local/share/surr/history.sqlite3` (+ `-wal`, `-shm`) and empty
  `recordings/`, created by `surr-probe-history` run without an isolated XDG (0 records,
  0 recordings, checked beforehand). The probe now does not create a database. The models in `models/` stay (F4).

## Measured facts that diverge from the plan or complete it

- The binary installed at `~/.local/bin/surr` (0.1.0, from 18/10) is **older** than
  HEAD `43eb8d3`: it has no `TextReplacer` (zero occurrences of `replacements`
  in the binary). The backup keeps exactly what was installed.
- The service in use by Daniel is his **own Whisper** (`provider=cepify`), with
  `terminalPaste=true` and a chosen USB microphone. F12.4 (iii) uses this
  service.
- `verify.sh` baseline on the untouched `main`: 12/12, `rc=0`.

## Guide rules that change what the project did (F1.1)

- **CONTEXT:** `AGENTS.md` becomes the common and mandatory entry point; 
  `CLAUDE.md` becomes a bridge (`@AGENTS.md`, `@LEARNING.md`); `LEARNING.md` becomes
  an index under 200 lines and one topic per file in `docs/learning/`,
  with a header (`name`, `description`, `type`, `category`, `date`).
- **COMMITS:** Conventional Commits in pt-BR (before: "Area: sentence"); no AI
  attribution footer (it prevails over Claude Code's automatic reminder); never
  `git add -A` blindly.
- **ENGINEERING:** §8 timeout on every network call and external process; §7 parameterized SQL,
  `CHECK`/`NOT NULL`, dates in UTC; §10 loading, empty,
  error and success states on every page; §14 regression test first, never loosen a
  test; §15 prompt injection is risk no. 1, LLM output is untrusted data,
  evaluation with a fixed set of cases; §18 diff review before delivering.
- **ORCHESTRATION:** explicit `model` and `effort`; writing on a single thread; at most 10
  subagents in the task without an "ok"; never Fable.
- **COMMUNICATION:** report in didactic pt-BR: what changed, why, how it was
  validated; explain a technical term the first time.

## Decisions

- **Phase order:** F3/F4 before F2, because the engine is the biggest risk and the long build runs in the
  background while the rest is written. F2 is done before the pages of the other phases.
- **VAD in its own engine, always CPU** (`VadAnalyzer`): whoever uses only Groq does not pay for Vulkan
  initialization; the process is small and exits after 10 min idle.
- **`--instance` always without the portal** and without tray/notifications: a test can never open a dialog
  or show up on Daniel's desktop.
- **History search with FTS5** (Qt 6.10's SQLite has `ENABLE_FTS5`): accent- and case-insensitive,
  better than `LIKE` for Portuguese; plan B (`LIKE`) was not needed.
- **Cancelling a download deletes the `.part`**; a network drop keeps it for resuming.
- **`--accelerator` is an engine start argument**, because transcribe.cpp's backend mask is
  fixed at the first registration. Switching accelerators starts another process.
- **Commit `bdeeca5` does not compile on its own** (the probe uses `Settings::localModel`, which entered in the next
  commit `85db033`). It was already pushed; I do not rewrite history. From now on, check the order.

- **No `fallbacks` on Anthropic's side:** the model is the user's choice and, if the LLM refuses or
  fails, surr already pastes the original text and warns. A second model chosen by the server would change
  the cost and the behavior without the user seeing it.
- **Edited prompts and LLM keys are saved immediately**, outside the draft (Apply/OK): they are, like the
  transcription keys, things with their own "Save" button; the rest of the page follows the draft.
- **Services assembled in one place** (`Services::makeTranscriber`, `Services::postProcessConfig`):
  daemon, window and command line assemble the same way, and the key is read from KWallet at that moment.
- **Evaluation on Ollama with `--cooldown`:** the GPU went over 78 °C several times with qwen3:4b (the Android
  emulator and Daniel's whisper-turbo-api share the card). Pausing the probe cools nothing —
  Ollama is the one generating —, so the probe waits for the card to get back to 65 °C before each case.

- **Groq with no key on this machine:** the F8.7 evaluation ran only on Ollama; Groq and the other providers with
  a key stay on the simulated server and in a checkbox under "Only I judge" (the item's own rule).
- **qwen3:4b on Ollama 0.33 does not turn off reasoning through the OpenAI-compatible API** (measured:
  `think:false` ignored; `reasoning_effort:"none"` puts the reasoning in `content`, with no markers). There is no way to
  remove that on surr's side without a native Ollama dialect; the timeout and the fallback to the original cover it.
- **Sounds:** the guard mutes capture until 380 ms after the start sound (130 ms of sound + 250 ms of
  latencies). Measured with the virtual microphone, the worst case.

- **Review of 0.2, what stays as it is:** (1) custom words that only change the case of a common
  word ("ia" → "IA") — without a dictionary there is no way to tell them apart; whoever registers an acronym that is a common word uses the
  exact Replacement; (2) a +200-character margin in the LLM validation — it exists for prompts that
  expand; the defense against injection is the prompt (11/11 in the evaluation).

## Pending

- Commits `a561975`, `31788db`, `925ac1d` do not compile the new tests on their own (the CMake entered in the next
  commit); each one's code compiles. Already pushed; noted, and I proceed with more care.
- Test instance: `--instance` forces `--no-portal` (a conservative decision; see Decisions).
- **For 0.3 (low-severity findings from the review, F12.1):** generation number in the callbacks of
  `LocalProvider` and `ModelDownloader`; reentrancy in `EngineClient`'s timeout; deleting a model during
  verification; a corrupted file re-summed on every `refresh`; `importFile` with an active download; `fsync` before
  `rename`; save the raw text if the daemon exits during refinement; partial result on the failure of a file chunk; do not apply a
  configuration in the middle of a dictation; WAV name per instance; `runId` guard on the delayed
  transcription failure.
- `surr --status` sometimes prints `QThreadStorage … destroyed before end of thread` on exit (cosmetic).
