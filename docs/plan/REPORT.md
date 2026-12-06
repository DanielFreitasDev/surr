# Execution report of plan 0.2

Daniel, surr 0.2.0 is ready, installed on your computer, working and
published: <https://github.com/DanielFreitasDev/surr/releases/tag/v0.2.0>.
Nothing that 0.1.0 did was removed. The daemon running in your session is
already 0.2.0 and came up without any dialog.

## What changed

**Local transcription.** The **Local** service runs the model on this
computer, with no internet. It uses
[transcribe.cpp](https://github.com/handy-computer/transcribe.cpp), the same
library as Handy, in a separate process (`surr-engine`). The files are the
same as Handy's:

- Whisper Large v3 Turbo Q8_0, the default;
- Parakeet Ultra, Parakeet TDT v3, Qwen3-ASR and Whisper Large v3.

The **Local models** page downloads the model, verifies the SHA-256, resumes
the download where it stopped and tests with a clip. Measured on your RTX
3060: Turbo transcribes 10 s of speech in 0.34 s.

**Parakeet, which you mentioned.** It came in, and it is the best on the
processor. On Parakeet Ultra the average error in pt-BR came out at 12.95%
(Turbo: 13.51%). On the CPU it takes 0.66 s for 10 s of speech, against
Turbo's 10.3 s. That is why the catalog recommends it for those without a
video card.

**Silence filter (VAD).** Before calling any service, Silero VAD checks
whether there was speech. A recording with no speech is not sent and does not
turn into the "Thanks for watching" that Whisper makes up. It comes on; if it
fails, the audio goes through whole, as before.

**History with the recordings.** You can search without accents, favorite,
listen, copy again, compare the raw text with the final one, re-transcribe
with another service, refine, export and delete.

**File transcription.** Through the window (drag and drop) or
`surr --transcribe file.mp3 --output subtitles.srt`. It accepts mp3, m4a,
ogg, opus, flac, wav and the audio of mp4, mkv and webm. A 5 min file takes
6.9 s on the GPU.

**Custom words.** You register "GETRAN" and whatever *sounds* similar
("G-Tran", "Gê Tran") becomes GETRAN. On a fixed set of 67 cases, it got 40
of 42 replacements right and replaced none of the 25 sentences that could not
change.

**LLM post-processing.** It is optional and starts off. It works with:

- Anthropic, OpenAI, OpenRouter, Groq, Moonshot, Z.ai, DeepSeek, Gemini,
  Mistral, xAI, Cerebras and Together;
- the local ones: Ollama, LM Studio, llama.cpp, vLLM and Jan;
- two custom ones, one OpenAI-compatible and one in Anthropic's format.

If the LLM fails, takes too long or returns something strange, surr pastes
the original text and warns you.

**What else Handy had that was good:**

- command-line control (`--start`, `--stop`, `--toggle`, `--cancel`,
  `--status`);
- "toggle" and "hybrid" key modes;
- optional refine and cancel shortcuts;
- model preload while the key is held down and unload after 5 min idle;
- start, end and error sounds;
- removal of hesitations;
- a hook for a program of yours;
- a space at the end of the text;
- a richer tray.

**New window.** It has side navigation in the look of Plasma's Settings and
works in the light and dark themes.

**The guides applied.** `AGENTS.md` became the common entry point,
`CLAUDE.md` became a bridge and `LEARNING.md` became an index, with 35 topics
in `docs/learning/`. The commits follow the guide's format.

## Where surr does better than Handy

- **The engine lives in a separate process.** If the video driver hangs, only
  it goes down. surr repeats that dictation on the processor and warns you.
  Exiting the process also returns all the video memory (measured).
- **A local server does not go through the proxy.** Handy had that defect.
- **No failure becomes pasted text, and no transcription is lost.** The text
  goes to the history before the paste.
- **The download is resumable** and is only used after being verified.

## What changed by default

- **The history comes on and keeps each dictation's recording.** Before, the
  audio was deleted right after sending. It stays only on your computer
  (`~/.local/share/surr/`, permission only yours): texts for 365 days,
  recordings for 30 days and up to 1 GB. To pause, use the tray → **Pause
  history**. To turn off or delete, use **Settings → History**.
- **The silence filter comes on.**
- Everything else starts off or without effect. Your service remains your own
  Whisper server and the shortcut remains Pause.

## How it was validated

- **The judge.** `./verify.sh` went from 12 to **20 checks**, all green, in
  316 s. Each of the 8 new checks was seen **red** with the defect planted in
  a temporary copy of the repository (table in `EVIDENCE.md`, F11.1).
- **The suite.** There are 26 tests, among them a fake engine that hangs,
  crashes and answers garbage, the real engine with FLEURS clips and a
  simulated LLM server.
- **End-to-end dictations without you.** An isolated test instance, with a
  virtual microphone, "spoke" FLEURS clips: word error 0% with the local
  model.
- **On the installed daemon, four rounds.** Local on the GPU, Local on the
  CPU, your Whisper server with the VAD on and your server with refinement
  through Ollama. All worked and ended up in the history.
- **Independent review.** Four clean-context reviewers (Sonnet and Opus; none
  Fable) read the new code. Two serious defects were found and fixed, each
  with a test that failed before:
  - cancelling during "Refining…" ended up pasting the text;
  - the engine sometimes answered "busy" to a chained request.

  Destination of each finding: `EVIDENCE.md`, F12.1.
- All the proofs, with command and output: `docs/plan/EVIDENCE.md`.

## Decisions I made for you

- **The local engine runs in a separate process**, with Vulkan, not CUDA.
  There is no CUDA on the system, and Vulkan was the fastest in the
  measurements.
- **The VAD always runs on the CPU**, in its own engine. Whoever uses only the
  cloud does not pay for the video card's initialization.
- **Anthropic starts at `claude-opus-5-5`**, which is what the official
  guidance dictates; the screen lets you change it. I did not use the
  server's `fallbacks`, because a model swapped behind your back would change
  the cost without you seeing it.
- **Edited prompts and LLM keys are saved immediately**, like the
  transcription keys. The rest of the window keeps Apply/OK.
- **The start sound mutes the first 380 ms of the recording.** Measured:
  without it, the sound came out of the speaker and into the microphone. The
  sounds start off.
- **They stay as they are, after the review:**
  - a common word registered as an acronym (for example "IA") changes the
    case in "eu ia falar" too. For those cases, use the exact Replacement;
  - the size margin that lets a "topics" prompt grow. The defense against
    injection is the prompt itself, which blocked 11 of 11 attempts in the
    evaluation.
- **I deleted the 4 test records from the real daemon**, with the recordings,
  after the proof. That way your history starts empty.

## What is still pending

- **Post-processing with a real key.** There is no paid LLM key on this
  machine, not even Groq's. That is why those providers were proven only
  against a simulated server. The checkbox is under "Only I judge".
- **The new "Only I judge" checkboxes are yours:**
  - dictate with Local through the Pause key, with your voice;
  - restart the machine without the dialog coming back;
  - turn on an optional shortcut;
  - listen to a recording;
  - transcribe a file through the window;
  - say whether the window turned out pretty;
  - check whether the custom words get your names right.
- **A local model that "thinks" is slow at refinement.** Ollama's `qwen3:4b`
  takes 20 to 50 s. Ollama 0.33 does not let you turn off reasoning through
  the OpenAI-compatible API (I tried three ways). Sometimes it blows the limit
  and surr pastes the original.
- **Low-severity review findings** were listed for 0.3, in the pending items
  of `DIARY.md`. None loses a transcription.
- **The `surr --status` client** sometimes prints Qt warnings on exit
  (`QThreadStorage …`). The answer is right. It is cosmetic, left for 0.3.
- **Your clipboard** was left with the sentence from a test clip ("O gabinete
  do governador afirmou que 19 dos feridos eram agentes policiais.").

## How to go back to 0.1.0, if needed

```bash
cd ~/desenvolvimento/projetos/cpp/surr
tools/plan/revert.sh            # stops the daemon, restores the 0.1.0 files and starts it
tools/plan/revert.sh --com-surrrc   # same, and also restores the old surrrc
```

The backup is in `~/.local/share/surr-backup/0.1.0/`, verified by SHA-256. A
`surrrc` written by 0.2 works on 0.1.0, which ignores the new keys.

## Execution numbers

- **Real daemon:** 2 restarts, out of a budget of 4. Both were healthy, in 2
  and 3 s.
- **Subagents:** 4, all for review and read-only.
- **Temperature:** the GPU went over 78 °C only during Ollama's responses. The
  evaluation waited for the card to get back to 65 °C before each case.

LEARNING: 12 new topics and 1 updated in `docs/learning/` (index in `LEARNING.md`, 35 topics); 0.2 commands in `AGENTS.md`.
