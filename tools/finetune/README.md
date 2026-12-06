# Fine-tuning a small LLM for post-processing

Programs, evaluation data, measurements and the step-by-step of fine-tuning
Gemma 4 E2B for surr's "Natural dictation" prompt (2026-12-02). The diary,
with each decision written down as it was made, is in [PLAN.md](PLAN.md). The
raw measurements are in [§21 of the findings](../../docs/ENVIRONMENT-FINDINGS.md).

## Result in brief

The fine-tuned Gemma 4 E2B (`surr-ditado:e2b` on Ollama) gets the same number
of cases right as gemma4:12b on the blind test, and one fewer than Claude Haiku
5.5. It takes a fifth of the 12b's video memory, answers a short dictation in
~1 s on the CPU alone, and cold-loads within surr's timeout.

| Model | dictation (53) | dev (50) | blind test (50) | other prompts (26) | short dictation | ~5 min of speech | memory |
|---|---|---|---|---|---|---|---|
| **Fine-tuned E2B, video card** | 52 | 49 | 45 | 26 | 0.17 s | 7.7 s | 1.6 GiB of video memory |
| **Fine-tuned E2B, CPU only** | 52 | 49¹ | 45¹ | 26 | 1.0 s | 67 s | 3.5 GiB of RAM |
| gemma4:12b-it-qat, video card | 52 | 45 | 45 | 26 | 0.9 s | ~28 s | 7.6 GiB of video memory |
| nemotron-3.5-bolt:e4b, CPU only | 49 | - | - | 25 | 2.4 s | - | 8.1 GiB of RAM |
| Claude Haiku 5.5 (cloud) | 53 | 47 | 46 | 26 | 0.6 s | 5.7 s | - |
| Gemma 4 E2B without fine-tuning, CPU | 38 | 29 | - | 23² | 0.9 s | 69 s | - |

Strict count (see [How it is tested](#how-it-is-tested)); the short dictation
time is the median with the model loaded; RTX 3060 12 GB and Ryzen 5 4600G
(6 cores). ¹ Through `llama-server`, with the same file; through Ollama on the
card, the same cases right and wrong. ² The same checkpoint through our
converter.

**How to read these numbers:**

- `dictation-dev.json` and, in part, `dictation.json` guided the data of the
  rounds, so their numbers lean in favor of the fine-tuned model.
- The **blind test** is the only one without that bias: nobody looked at it
  before the final measurement, which was made once, on the chosen model only.
- On it, the fine-tuned E2B gets 45 of 50, gemma4:12b also 45 and Haiku 5.5, 46.
  Each one misses different cases.
- Two of the fine-tuned E2B's five errors delete content: the "não" of an
  answer and, in one case, the middle line, which surr's length guard caught
  (it pasted the original).

**What it does not solve:** long dictation on the CPU (5 min of speech in 67 s)
goes past the default 30 s post-processing timeout; see
[Using it in surr](#using-it-in-surr).

## The idea in one sentence

A large open model (gemma4:12b, Apache 2.0) writes clean texts already in the
format the prompt asks for; a program (`speech.py`) undoes the writing and
produces the matching raw speech, with numbers spelled out, punctuation
spoken or lost, hesitations, self-corrections and misspelled terms; the
(speech, clean text) pair teaches the small model. The label is exact by
construction, because the speech is born from the clean text, not the other
way around.

**No text from Claude goes into the training.** Anthropic's Usage Policy
forbids using Claude's outputs to train another model without authorization.
Claude wrote the programs and evaluated; the texts come from Gemma 4 and the
transformations from rules written in code. The Anthropic key was used only
to measure Haiku 5.5 as a reference
([decision](../../docs/learning/decision-finetune-without-claude-data.md)).

## Terms used here

- **Fine-tuning with LoRA:** instead of touching the model's billions of
  weights, a pair of small matrices is trained next to each chosen matrix
  (here, 52.3 million parameters, rank 32). The result is a 105 MB "adapter".
- **QAT** (quantization-aware training): Google trained this checkpoint with the
  **Q4_0** format in mind, which stores each weight in 4 bits (a number from
  0 to 15 times a scale per block of 32 weights), so that it loses little in
  that format.
- **GGUF:** the file format of llama.cpp and Ollama.
- **Checkpoint:** the adapter saved in the middle of the training, every 40
  steps, for comparison.

## Pieces

| file | what it does |
|---|---|
| `surr_common.py` | the request surr sends to the LLM (factory prompts, `systemPrompt`, `userMessage`) and the probe's judging, in Python |
| `check_prompts.py` | proves that `surr_common.py` builds requests identical to those of `surr-probe-llm` (fake server in the OpenAI format) |
| `generate_texts.py` | asks gemma4:12b (Ollama) for clean texts by category, tone, length and phenomenon; rejects what breaks the writing rules |
| `speech.py` | turns a clean text into raw speech; `venv/bin/python speech.py <textos.jsonl> 10` shows examples |
| `label_b.py` | gemma4:12b applies the other factory prompts (clean, formal, bullets, short, english) to new speech, with a filter |
| `assemble.py` | puts everything together into `treino.jsonl` and `validacao.jsonl`, rejecting whatever resembles any evaluation case |
| `balance.py` | checks, before training, the speech length against that of the cases and, for each spoken command, how many examples convert it and how many mention the symbol as a word |
| `train.py` | LoRA on Gemma 4 E2B on an RTX 3060 (12 GB); `--check` proves the packing |
| `export.py` | converts the adapter to GGUF (llama.cpp's `--lora`) and, with `--merge`, merges and quantizes with llama.cpp's converter and quantizer (for comparison) |
| `merge_q4_0.py` | writes the LoRA straight into the official Q4_0, with the QAT scales and stochastic rounding: the GGUF that goes to Ollama, with the size and speed of the original |
| `measure_gguf.sh` | measures a GGUF through surr's path: `llama-server` + `surr-probe-llm` on the evaluation sets; `LORA=` applies the adapter at run time |
| `eval_round.sh` | evaluates an adapter in one go: converts, measures the adapter at run time, writes it into the Q4_0 (`merge_q4_0.py`) and measures again |
| `long_gguf.sh` | the bench's long dictation (824 words, ~5 min of speech) through a GGUF, warm; `SERVER_ARGS=` passes options to `llama-server` |
| `measure_ollama.sh` | measures an Ollama model through surr's path (the probe's ollama profile) |
| `ollama_create.sh` | creates the model in Ollama from the GGUF, with the gemma4 chat format and context 8192; `CPU=1` keeps the model on the CPU only |
| `final.sh` | the final measurement by the bench's method (`tools/llm-bench`): Ollama on the GPU and on the CPU only, 2 rounds, long dictation, cold load, video memory and RAM |
| `cloud_eval.sh` | measures a cloud model (Haiku 5.5, as a reference) with the key kept outside the repository |
| `compare.py` | compares `surr-probe-llm` outputs case by case (hits by the strict rule, median, what changed) |
| `out/` | outputs of the measurements (one per model and set; the files already there keep their Portuguese names, such as `r2-lora-cpu-ditado-dev.txt`, and the scripts now write `<label>-<set>.txt`, and `<label>-long.txt` for the long dictation) |
| `PLAN.md` | the plan and diary of 2026-12-02, with each number at the moment it came out |

## Step by step

### 1. Environment (outside git)

Everything large lives in `~/.local/share/surr-finetune/`. The stored data
layout (folder, file and key names such as `dados/`, `treino.jsonl` and
`entrada`/`saida`) is kept in Portuguese for compatibility with the data already
generated.

| folder | what | size on 2026-12-02 |
|---|---|---|
| `venv/` | Python 3.12 (uv), torch 2.15 with CUDA 13.2, transformers 5.25, peft 0.22, num2words | 5.8 GB |
| `hf/` | the `google/gemma-4-E2B-it-qat-q4_0-unquantized` checkpoint | 9.6 GB |
| `llamacpp/` | official llama.cpp b12923 binaries (CPU and CUDA, SHA-256 checked) and the source of the same release (`convert_hf_to_gguf.py`) | 329 MB |
| `gguf/base/` | Google's official Q4_0 GGUF (`gemma-4-E2B_q4_0-it.gguf`) and the S5-nano | 5.8 GB |
| `dados/` | `textos.jsonl` (3,212 texts), `rotulos_b.jsonl`, and `r2/`, `r3/` with `treino.jsonl` and `validacao.jsonl` | 36 MB |
| `runs/` | the adapters of each round and each checkpoint | 2.8 GB |
| `gguf/r2/` | **the chosen model**: `model-Q4_0-qat.gguf` (3.3 GB) and `lora-f16.gguf` (105 MB) | 3.3 GB |
| `logs/` | the log of each stage | 1.5 MB |

Training needs the whole card: take gemma4:12b off Ollama first
(`ollama stop gemma4:12b-it-qat`). A dictation in the meantime reloads the
model and competes for the memory.

### 2. Clean texts (`generate_texts.py`)

gemma4:12b, through Ollama, writes texts in the output format of "Natural
dictation". Each batch draws a category (request to a programming assistant,
work or personal message, email, note, list, schedule, finance, progress
report, step by step, long text), a tone, a length, phenomena (numbers, dates,
lists, technical terms, punctuation as a subject…) and a subject that the model
itself listed beforehand. The program rejects what breaks the writing rules:
a numbered list on a single line, a list without an opening sentence and
values outside the format. It ran with `--parallel 3 --seed 1` and was stopped
at 3,212 texts (`--n` is only the target: the program resumes where it
stopped).

The generator copies the examples in the request (the same phone number, the
same date, "17h00" in place of "17h"): `speech.py` draws those values again
([gotcha](../../docs/learning/gotcha-data-generator-copies-prompt.md)).

### 3. The raw speech (`speech.py`)

It undoes the writing by following the prompt's rules backwards. Numbers, times,
dates, money and phone numbers come back spelled out, or stay in digits as
Whisper sometimes delivers them. Lists become a spoken enumeration.
Punctuation disappears, comes out with errors or becomes a command ("vírgula",
"nova linha"; that is, comma, new line). Hesitations, stuttering and restarts
come in, along with self-corrections ("três, quer dizer, quatro"; three, I
mean, four), homophones ("mais" in place of "mas") and Vocabulary terms
misspelled ("g tran"). What the speech loses for good (quotation marks that
were not dictated, for example) the clean text loses too, so the label never
asks for guesswork.

### 4. The other prompts (`label_b.py`)

Training only "Natural dictation" would teach the model to ignore the system
prompt. gemma4:12b applies the other factory prompts (clean, formal, bullets,
short, english) to new speech, and only what passes an automatic filter is
kept (length guard, language, no Markdown, no preamble, with the words of the
text). It ran with `--n 2500 --parallel 1`: 1,314 labels used.

### 5. The training set (`assemble.py`)

Each text becomes 4 different speeches (2, since r3, if the text talks about
punctuation). Long dictations are added (300 to 750 words, several texts
together) and, in r3, short dictations of one or two sentences. **No example
similar to an evaluation case goes in**: 5-character n-grams, Jaccard ≥ 0.5
against the input of every case in the four sets of `tools/eval/`. The output
is `treino.jsonl` and 300 validation examples.

After assembling, check the balance with `balance.py`: the validation loss
does not reveal an unbalanced set
([gotcha](../../docs/learning/gotcha-training-data-balance.md)).

### 6. The training (`train.py`)

LoRA in bf16 with a custom loop. Values used in the rounds:

- rank 32, alpha 64, no dropout;
- targets: attention (q, k, v, o), MLP (gate, up, down) and the two per-layer
  embedding pieces (`per_layer_input_gate`, `per_layer_projection`) of all the
  text layers;
- learning rate 2e-4 with 15 warmup steps;
- accumulation of 4 packed sequences, of up to 6,144 tokens each;
- 1 epoch (2 in r1);
- validation and a saved checkpoint every 40 steps.

It runs at ~810 tokens/s with a peak of 8.0 GiB of video memory: 80.5 min in r2
and 87.9 min in r3. `--check` proves that each packed example has the same
loss as the isolated request. How everything fits on a 12 GB card is in the
section [How training fits on an RTX 3060](#how-training-fits-on-an-rtx-3060).

### 7. From the adapter to Ollama

1. `export.py --adapter runs/r2/final --output gguf/r2` converts the adapter
   into `lora-f16.gguf`, which `llama-server --lora` applies at run time on top
   of the official Q4_0. It is the quality reference.
2. `merge_q4_0.py --adapter runs/r2/final --output gguf/r2/model-Q4_0-qat.gguf`
   writes the tuning into the official Q4_0. **Why not merge and quantize
   again:** the QAT weights are exactly on the Q4_0 grid, the LoRA change is
   smaller than half a step, and the rounding puts each weight back in place
   (the tuning vanishes: 39/53, the same as the model without tuning).
   `merge_q4_0.py` keeps the QAT scales and moves a weight up or down one step
   with a probability equal to the fraction of the change (stochastic
   rounding). On average, each weight receives the whole change. In r2, 3.40%
   of the weights changed step
   ([gotcha](../../docs/learning/gotcha-lora-merged-into-qat-model.md)).
3. `ollama_create.sh gguf/r2/model-Q4_0-qat.gguf surr-ditado:e2b` creates the
   model in Ollama: gemma4 chat format, temperature 0 and a context of 8192 in
   the model itself (`/v1` ignores the request's `num_ctx`). Ollama 0.40.19
   refuses a separate adapter (`ADAPTER`), hence step 2.

### 8. Publishing on Hugging Face

Since 0.6, the model is at
[`Daniel178452/surr-ditado-e2b`](https://huggingface.co/Daniel178452/surr-ditado-e2b),
and the button on the Post-processing page downloads from there
(`postProcessModels` in the catalog, with the revision, the size and the
SHA-256). The published folder lives outside git, in
`~/surr-modelos/surr-ditado-e2b/`:

| file | from where |
|---|---|
| `surr-ditado-e2b-Q4_0.gguf` | `gguf/r2/model-Q4_0-qat.gguf`, by hard link (the same file) |
| `README.md` and `Modelfile` | [`publication/`](publication/), versioned here: the model page and the Ollama recipe |
| `README.pt-BR.md` | `publication/`: the same page in Brazilian Portuguese, linked from the language switcher at the top of both |
| `template`, `params`, `system` | `publication/`: the same recipe for `ollama run hf.co/…` and the Hub's "Use this model" button |
| `NOTICE` | `publication/`: the Gemma 4 modification notice that Apache 2.0 asks for |
| `assets/` | `publication/assets/`: the page's images (`*.pt-BR.svg` for the Portuguese page) |
| `LICENSE` | the Apache 2.0 text |
| `SHA256SUMS` | `sha256sum surr-ditado-e2b-Q4_0.gguf` |

**The images** come from `publication/draw.py` (banner, results chart and
diagram, in SVG, in English and in Brazilian Portuguese, with the real example from `publication/example.json`) and
from a capture of surr: `surr-snapshot --theme dark --samples --no-notice
--shortcut Pause --pages postprocess --size 1000x1500`, inside `unshare -rn`
(no network, so the section shows the "Download and install in Ollama" button,
not "Installed") and `xvfb-run` with `QT_QPA_PLATFORM=xcb`, cropped to the top
1000×1075, with corners and shadow by ImageMagick. The Hub page's column is
~600 px: the chart and the diagram are drawn 880 wide, in portrait.

**The Hub recipe** (`template`, `params`, `system`) is the Gemma 4 format in
Go, temperature 0, a context of 8192 and the Natural dictation prompt. The
`template` reproduces what Ollama 0.40.19's `RENDERER gemma4` builds for text
messages (`model/renderers/gemma4.go`: no thinking, `emptyBlockOnNothink` only
applies to `gemma4-large`), and llama-server's runner strips the leading
`<bos>`, because the Gemma 4 tokenizer already adds it. The `system` is
`kNaturalDictation` from `PromptLibrary.cpp`, with no line break at the end.
The proof is `publication/check-ollama.sh`: on an isolated Ollama, CPU only,
it creates the model from the `Modelfile` and from the three files (or from
`ollama pull hf.co/…`, with `--hf`), runs the 129 dictation, dev and other
prompts cases on each and compares the answers and the tokens of each request.
On 2026-12-02: identical on all 129, and the recipe run twice was too
(control).

The Hub's `Modelfile` keeps the Portuguese comments of the first publication
(the recipe is the same as `publication/Modelfile`): it is the file that was
measured, so the English pass of 2026-12-06 did not replace it. To publish again (one commit with what changed in the folder):

```sh
P=~/.local/share/surr-finetune/venv/bin/python
$P -I -c 'import sys; from huggingface_hub import HfApi; a = HfApi(); a.create_repo(sys.argv[1], exist_ok=True); print(a.upload_folder(repo_id=sys.argv[1], folder_path=sys.argv[2], commit_message=sys.argv[3]))' \
  Daniel178452/surr-ditado-e2b ~/surr-modelos/surr-ditado-e2b "Update the model page"
```

Before publishing a new page, validate the metadata on the Hub
(`ModelCard(text).validate()`) and then look at the published page in a
capture ([gotcha](../../docs/learning/gotcha-hugging-face-pages.md)).
The new revision goes into the catalog (the `revision` of the
`surr-ditado-e2b` entry), and the repository's `surr-<version>` tag marks the
one each surr version downloads.

## How it is tested

### The sets

They live in `tools/eval/`, each case with the raw speech, the case's
Vocabulary and Replacements, and what the answer must contain, must not
contain or has to be exactly:

| set | cases | what for |
|---|---|---|
| `dictation.json` | 53 | the one in the README table and the bench; it was used to find failures in r1 |
| `dictation-dev.json` | 50 | guides the data adjustments; it can be looked at freely |
| `dictation-test.json` | 50 | **blind**: only for the final measurement, once, on the chosen model |
| `post-processing.json` | 26 | the other factory prompts (clean, formal, bullets, short, english) |

The dev and test sets were written by Claude on 2026-12-02, harder than
`dictation.json`. They serve only to measure: `assemble.py` rejects any
training example similar to them.

### The measurement path

Every measurement goes through `surr-probe-llm`, surr's probe. It builds the
same request the daemon sends (system prompt with each case's Vocabulary and
Replacements), cleans the answer the same way and applies the same length
guard: an empty answer, smaller than 0.3 or larger than 3 times the input
makes surr paste the original. `check_prompts.py` proved that the Python copy
(`surr_common.py`), used in the training, builds identical requests: 179
requests, none different. One request at a time, as surr does.

- `measure_gguf.sh cpu <file.gguf> <label> <sets…>` starts a b12923
  `llama-server` (6 threads, context 8192) and measures; `LORA=` applies the
  adapter on top. The RAM peak comes out at the end.
- `eval_round.sh runs/r2/final r2` measures the adapter and the Q4_0 with the
  tuning written in on the usual sets (the test set stays out); `LORA_ONLY=1`
  measures only the adapter, to compare checkpoints.
- `measure_ollama.sh <model> <label> <sets…>` measures an Ollama model.
- `final.sh <model-Q4_0-qat.gguf>` repeats the bench's method
  (`tools/llm-bench`) on the chosen model.
- `cloud_eval.sh` measures Haiku 5.5 with the key read from a file outside the
  repository.
- `python3 -I compare.py <outputs…>` puts the outputs side by side.

### The count

A case counts as right when the **model's own answer** passes. If the model
fails and surr pastes the original, the probe marks ✔ when the original passes.
That only counts as a hit in the empty case, where returning empty is the
right thing. It is the same rule as the bench's `analyze.py`. The time median
does not include the first request, which reads the whole system prompt.

### Choosing the model and the blind test

Between checkpoints of the same training, 1 or 2 cases come and go. Writing
into the Q4_0 changes 0 to 2 more, and the validation loss does not follow the
hits. For that reason, the rule was written in the diary before seeing r3:

- the GGUF that goes to Ollama with the highest dictation + dev sum wins;
- on a tie, `post-processing.json` decides, and then the newest round;
- only the chosen one is measured on the blind test, once
  ([decision](../../docs/learning/decision-finetuned-model-selection.md)).

## The rounds

| round | data | training | written into the Q4_0: dictation / dev / other prompts |
|---|---|---|---|
| short | 1,213 examples | 13 steps | 46 / 44 / - |
| r1 | 1,429 texts × 4 speeches (5,314 after rejections and validation) + 287 B labels = 5,601 | 2 epochs, 112 steps, 55 min | 51 / 47 / 26 |
| **r2** | 3,212 texts × 4 speeches and 242 long ones (12,550 after rejections and validation) + 1,314 B labels = 13,864 | 1 epoch, 165 steps, 80.5 min | **52 / 49 / 26** |
| r3 | r2 + 3,937 short ones and the dictated "!" (16,355 of the dictation) + 1,314 B labels = 17,669 | 1 epoch, 181 steps, 87.9 min | 52 / 48 / 26 |

- **r1 → r2:** r1's failure table became changes in the data:
  - a dictated "nova linha" (new line) went from 1 example to 336 (`balance.py`);
  - each occurrence of a Vocabulary term comes out wrong in a different way;
  - action self-correction ("cancela, quer dizer, pausa"; cancel, I mean, pause)
    appears more;
  - "mas" heard as "mais" went from 65 to ~270 examples;
  - a similar-sounding brand and punctuation as a subject came in;
  - "17h00" was normalized.
- **r2 → r3:** the training speech had a median of 36 words and the cases', 9;
  and "ponto de exclamação" (exclamation mark) showed up more as a word than as
  a command. r3 fixed both. It solved the targeted case but did not change the
  total.

The details of each round, with the failures case by case, are in
[PLAN.md](PLAN.md) and in §21 of the findings.

## Result

The chosen one is **r2 written into the Q4_0** (`gguf/r2/model-Q4_0-qat.gguf`,
`surr-ditado:e2b` on Ollama): 101 of 103 on dictation + dev, against 100 for
r3.

- **Blind test:** 45/50, the same through `llama-server` on the CPU and through
  Ollama on the GPU, case by case. Haiku 5.5 gets 46 and gemma4:12b, 45. The
  five errors:
  - `tst-auto-frase-nova`: did not undo the correction that already came
    punctuated ("Quero pagar no cartão. Na verdade, quero pagar no pix."; I
    want to pay by card. Actually, I want to pay with pix.);
  - `tst-mantem-nao`: deleted the "não," from "você aceita um café? não, pra
    mim já deu" (would you like a coffee? no, I'm good);
  - `tst-homofono-por-que`: wrote "porque" in place of "por que";
  - `tst-longo`: kept "gateway, ou melhor, no proxy"; all three models miss
    this case;
  - `tst-cmd-nova-linha`: returned "Olá, Rita.\nAbraço.", without the middle
    line. surr's length guard pasted the original.
- **By the bench's method** (`final.sh`, Ollama 0.40.19):

  | where | dictation (2 rounds) | other prompts | short dictation time (median, p90) | first call |
  |---|---|---|---|---|
  | on the card | 52/53 in both | 26/26 | 0.17 s and 0.22 s | 3.5 s |
  | CPU only | 52/53 in both | 26/26 | 1.02 s and 1.55 s | 14.6 s |

  The case that fails is always `homofono-mas` ("Eu tentei mais não
  consegui"; I tried but I couldn't), which the E2B without tuning also misses.
- **~5 min dictation** (824 words): 7.7 s on the card and 67 s on the CPU, with
  the text through to the end in both.
- **Memory:** +1.6 GiB of video memory, against 7.6 GiB for gemma4:12b; CPU
  only, 3.5 GiB of RAM, against 8.1 GiB for nemotron-3.5-bolt. The official
  gemma4 models on Ollama also carry the image and audio encoders; this GGUF
  is text only.
- **Cold load on the CPU:** the first dictation with the model out of memory
  took 12.9 s, within surr's 30 s timeout, and the following ones 1.2 to
  1.3 s. nemotron-3.5-bolt takes 51 s and pastes the original.

## Using it in surr

Since 0.6, surr installs the model by itself: **Settings →
Post-processing → Ollama (local) → Model trained for surr → Download and
install in Ollama** ([step 8](#8-publishing-on-hugging-face)). To download by
hand, the [model page](https://huggingface.co/Daniel178452/surr-ditado-e2b)
has the GGUF and the `Modelfile`. Up to 0.5 the model was not distributed: the
file is 3.3 GB and only existed on the machine where it was trained.

To recreate it, follow [How to reproduce](#how-to-reproduce). With the GGUF in
hand:

```sh
tools/finetune/ollama_create.sh ~/.local/share/surr-finetune/gguf/r2/model-Q4_0-qat.gguf surr-ditado:e2b
# CPU only, even with a video card:
CPU=1 tools/finetune/ollama_create.sh ~/.local/share/surr-finetune/gguf/r2/model-Q4_0-qat.gguf surr-ditado:e2b-cpu
```

Under **Settings → Post-processing**, choose **Ollama (local)**, type
`surr-ditado:e2b` and use **Test**. It was trained for the **Natural
dictation** prompt and for the other factory prompts. A prompt written by you
was not measured.

- **CPU only**, keep the model always loaded
  (`OLLAMA_KEEP_ALIVE=-1`, as in the main README). The cold load fits in the
  30 s, but delays the first dictation.
- **Long dictation on the CPU:** 5 min of speech takes 67 s. By proportion,
  up to about 2 minutes fit in the default 30 s; this was not measured. For
  longer dictations, raise the timeout in **Post-processing** (120 s covers the
  5 min).
- To go back, type the previous model (for example `gemma4:12b-it-qat`). To
  remove the fine-tuned one from Ollama: `ollama rm surr-ditado:e2b`.

## Limitations and what did not work

- **It sometimes deletes content:** two of the five errors on the blind test
  remove text (a "não", a line). The length guard only catches a large loss.
- **`homofono-mas`** ("eu tentei mais não consegui") fails across the whole r2
  and in the model without tuning; "Eu tentei mais, não consegui" is also
  grammatical.
- **Merging the LoRA and requantizing to Q4_0** erases the tuning. Merged into
  Q4_K_M through Q8_0, the short adapter tied or lost up to 2 cases on dev
  against `merge_q4_0.py`, in larger files; Q8_0 took 1.60 s per dictation,
  against 1.02 s.
- **A separate adapter on Ollama 0.40.19:** refused.
- **Speculative decoding by n-grams** made long dictation 1.5 to 2 times
  slower on the CPU
  ([failed approach](../../docs/learning/failed-ngram-speculation-on-cpu.md)).
- **Other bases researched** (2026-12-02):
  - S5-nano (Qwen3.5-4B in pt-BR): 45/53 and 41/50 without tuning, but ~3 s
    per dictation on the CPU;
  - Microsoft Aion 2.3B: the GGUF uses an architecture that neither llama.cpp
    b12923 nor Ollama load;
  - Qwen3.5-2B: hybrid architecture, which rereads the prompt at each dictation
    on the CPU;
  - LFM3-1.7B: its own license;
  - Gemma 4 E4B: 47/53 without tuning and ~2 times the E2B's time, the second
    candidate if the E2B was not enough.
- **Each round costs ~1h30 of card time** and the everyday model stays off it
  during that time.

## How to reproduce

With `build-dev` built (`cmake --build build-dev`, at the repository root) and
the environment from step 1, from the data folder:

```sh
cd ~/.local/share/surr-finetune
R=~/desenvolvimento/projetos/cpp/surr/tools/finetune
E=~/desenvolvimento/projetos/cpp/surr/tools/eval
# data (gemma4:12b on Ollama; r2 used the first 3,212 texts)
python3 -I $R/generate_texts.py --n 10000 --output dados/textos.jsonl --parallel 3 --seed 1
venv/bin/python $R/label_b.py --texts dados/textos.jsonl --output dados/rotulos_b.jsonl --n 2500 --parallel 1
venv/bin/python $R/assemble.py --texts dados/textos.jsonl --labels-b dados/rotulos_b.jsonl \
    --output dados/r2 --variants 4 --long 250 --seed 2
python3 -I $R/balance.py dados/r2                         # length and balance
# training (take gemma4:12b off the card first: ollama stop gemma4:12b-it-qat)
venv/bin/python $R/train.py --data dados/r2 --check      # the packing proof
venv/bin/python $R/train.py --data dados/r2 --output runs/r2 --epochs 1 --val-every 40 --save-every 40 --seed 2
# evaluation: adapter and written Q4_0, on the CPU (gguf/r2/lora-f16.gguf and model-Q4_0-qat.gguf)
$R/eval_round.sh runs/r2/final r2
LORA_ONLY=1 $R/eval_round.sh runs/r2/passo-40 r2p40 $E/dictation.json $E/dictation-dev.json
python3 -I $R/compare.py $R/out/r2-lora-cpu-dictation-dev.txt $R/out/r2-q4qat-cpu-dictation-dev.txt
# only on the chosen one, once: the blind test
$R/measure_gguf.sh cpu gguf/r2/model-Q4_0-qat.gguf r2-q4qat-cpu $E/dictation-test.json
# the final measurement and the model on Ollama (surr-ditado:e2b)
$R/final.sh "$PWD/gguf/r2/model-Q4_0-qat.gguf"
```

r3 used the same path with `--short 4000 --seed 3` on `assemble.py` and
`--seed 3` on the training.

## How training fits on an RTX 3060

- E2B's per-layer embedding table (PLE, 2.35 B parameters, 4.7 GB in bf16)
  stays on the CPU: it is only a lookup, and the result goes to the card.
- Several speeches per sequence with the system prompt only once (the "Natural
  dictation" has 2,274 tokens). Each speech sees the prompt and itself, never
  its neighbors, including in the 512 sliding window, and its positions restart
  right after the prompt: it is exactly one isolated surr request. `--check`
  shows the loss of each packed example equal to that of the isolated request.
- The last 20 layers reuse K/V from the earlier ones; in them, only the
  positions that predict an answer token are computed.
- Loss only on the answer, with the output head (262,144 tokens) in chunks.

Details and measurements: [training gotcha on the 3060](../../docs/learning/gotcha-training-gemma4-e2b-on-3060.md).
