# Fine-tuning a small LLM for post-processing (plan and diary)

Request from Daniel (2026-12-02): a small, fast model that runs on the CPU,
with post-processing as good as Claude Haiku 5.5's (53/53 on
`tools/eval/dictation.json`). If needed, fine-tuning on the RTX 3060 of his
machine. gemma4:12b (52/53) takes ~8 GB of video memory, and that is what he
wants to avoid.

## Constraints

- **No text from Claude goes into the training.** Anthropic's Usage Policy
  (in force since 12/11/2026) forbids "use outputs to train an AI model
  (e.g. model distillation) without prior authorization". It applies to Haiku
  through the API and to Claude Code itself. Claude writes the programs and
  evaluates; the data comes from local open models (Gemma 4, Apache 2.0) and
  from program transformations. The Anthropic key is used only to measure
  Haiku as a reference.
- **The evaluation cases never go into the training:** `dictation.json` (53),
  `post-processing.json` (26), `dictation-dev.json` (50, may guide
  adjustments) and `dictation-test.json` (50, only for the final measurement;
  nobody adjusts data while looking at it). The generator rejects samples
  similar to any case.
- The surr in use does not change: the new model enters through Ollama, with the
  usual prompt and path (`surr-probe-llm`). Training requires taking
  gemma4:12b off the card; in the meantime, a dictation with it may come out
  slower.
- Weights, full data and environment stay outside git, in
  `~/.local/share/surr-finetune/` (venv, hf, data, outputs). In git stay the
  programs, the plan, the evaluation cases and the measurements.

## Phases

1. **Base and tools.** Gemma 4 E2B (Apache 2.0, 39/53 without tuning, 1.1 s
   on the CPU; sliding-window attention, so the prompt cache works on
   Ollama). Starting point: `google/gemma-4-E2B-it-qat-q4_0-unquantized`, the
   QAT checkpoint, to quantize to Q4_0 without losing the QAT gain. Python 3.12
   (uv), torch 2.15+cu132, transformers 5.25, peft 0.22. llama.cpp b12923
   (conversion and quantization).
2. **Quick evaluation in Python** (`avalia.py`): same chat format, same probe
   rules (`must_contain`, `must_not_contain`, exact, language, length guard
   0.3 to 3.0). The official measurement remains `surr-probe-llm` through
   Ollama.
3. **Data** (`generate_texts.py`, `speech.py`, `assemble.py`):
   - A: gemma4:12b writes clean texts already in the prompt's output format;
     the program turns them into raw speech (numbers and dates spelled out,
     punctuation spoken or lost, lowercase, hesitations, stuttering, inserted
     self-corrections, homophones, misspelled Vocabulary terms). The label is
     exact by construction.
   - B: for the other factory prompts (clean, formal, bullets, short,
     english), gemma4:12b labels the speech from A, with an automatic filter.
4. **Training** (`train.py`): LoRA in bf16, custom loop; the per-layer
   embedding table (PLE, ~2.3 B parameters) stays on the CPU; loss only on the
   answers; several speeches per sequence with the prompt only once (the prompt
   has ~2,300 tokens and would dominate the cost).
5. **Export**: merge the LoRA, GGUF (Q4_0 and Q8_0), `ollama create` with the
   gemma4:e2b Modelfile.
6. **Measurement**: `surr-probe-llm` on the four sets, GPU and CPU (latency,
   RAM by RSS), long dictation; Haiku 5.5 on the new sets for comparison.
7. **Delivery**: documentation (this folder's README, ENVIRONMENT-FINDINGS,
   `docs/learning/`), commit, push; suggest the model on the page only if it
   wins.

## Diary

- 2026-12-02 08:30 — request received; Anthropic key stored in
  `$XDG_RUNTIME_DIR/surr-finetune/key` (tmpfs, 0600, outside git).
- 2026-12-02 — distillation clause checked on the Usage Policy page; plan
  redone without Claude data. Survey of bases: Gemma 4 E2B/E4B (Apache 2.0),
  Qwen3.5-2B (hybrid, rereads the prompt on the CPU), LFM3-1.7B (its own
  license). Environment ready; E2B QAT downloaded; llama.cpp b12923 downloaded
  (SHA-256 checked) and source cloned for `convert_hf_to_gguf.py`.
- 2026-12-02 08:50 — `check_prompts.py`: `surr_common.py` builds requests
  identical to the probe's (179 requests, 0 different). New sets
  `dictation-dev.json` and `dictation-test.json` (50 cases each, harder).
  Haiku 5.5: dev 47/50, test 46/50 (~650 ms).
- 2026-12-02 09:00 — Ollama with `OLLAMA_NUM_PARALLEL=4` (override in
  `/etc/systemd/system/ollama.service.d/`, original saved in
  `$XDG_RUNTIME_DIR/surr-finetune/`): **temporary, undo at the end**. The
  generator uses 3 slots and leaves 1 for Daniel's dictation.
- 2026-12-02 09:10 — bases on the CPU through llama.cpp b12923
  (`measure_gguf.sh`): Gemma 4 E2B QAT 40/53 and 29/50 (1.2 s and 1.4 s);
  S5-nano (Qwen3.5-4B pt-BR) 45/53 and 41/50, but 5.3 s and 4.3 s: outside the
  speed goal. Microsoft Aion 2.3B was left out: its GGUF uses the "aion"
  architecture, which llama.cpp b12923 and Ollama do not load.
- 2026-12-02 09:30 — `speech.py` reviewed on the real texts: the generator
  copies examples from the rules (the phone number (11) 98765-4321 in 2.4% of
  the texts, the date 22/10/2026), writes times with a zero ("09h15"),
  sometimes a numbered list on a single line and an "X, quer dizer, Y" that is
  ambiguous between explanation and self-correction. The phone number and the
  date are drawn again, the time loses the zero and the last two cases are
  rejected. Hesitation "é" only between commas (without them, "a parede é
  dele" becomes a verb and the label is wrong).
- 2026-12-02 09:35 — `train.py --check`: loss of each example inside the packed
  sequence equal to the isolated request's (means 0.0981/0.0944,
  0.1068/0.1075, 0.0463/0.0422, 0.0814/0.0814, 0.2705/0.2689; difference of
  the size of the bf16 rounding). Short training: LoRA r=32 (52.3 M
  parameters), 845 tokens/s, peak of 7.9 GiB with sequences of 6,144 tokens.
- 2026-12-02 09:40 — short training (1,213 examples, 13 steps): validation
  0.184 → 0.044. Export: `export.py` merges the LoRA, converts with b12923's
  `convert_hf_to_gguf.py` and quantizes with the official GGUF's types (Q4_0 on
  the layers, Q6_K on the two embedding tables; only the PLE projection is left
  in BF16, 26 MiB, which `llama-quantize` does not touch). Control: the
  original model through our path gets 41/53, the official GGUF 40/53; the
  conversion loses no quality.
- 2026-12-02 09:45 — `speech.py`: self-correction with two values swapped in the
  repeated sentence ("oito gigas e dois núcleos, quer dizer, dezesseis gigas e
  quatro núcleos"; eight gigs and two cores, I mean, sixteen gigs and four
  cores) and elliptical restart ("vou abrir o chamado pra infra, na verdade,
  vou abrir pra segurança"; I'll open the ticket for infra, actually, I'll open
  it for security); glued phone number ("85998124567"); stuttering does not
  repeat an emphasis word ("muito, muito" stays in the text).
- 2026-12-02 09:55 — **the LoRA merged into Q4_0 is lost.** The short training
  gave 41/53 merged and requantized to Q4_0 (the same as the model without
  tuning), 48/53 merged into Q8_0 and 48/53 as a run-time adapter on the
  official Q4_0 (`llama-server --lora`); on dev, 34/50, 44/50 and 45/50 (without
  tuning, 29/50). The QAT weights are on the Q4_0 grid, and the rounding puts
  them back in place. On the other prompts (`post-processing.json`), 25/26 with
  the adapter, 24/26 without tuning.
- 2026-12-02 10:00 — Ollama 0.40.19 refuses `ADAPTER` ("LoRA adapters are no
  longer supported"). Through Ollama, the tuning has to come merged; under
  test, merging and quantizing to Q4_K_M, Q5_K_M and Q6_K. Training r1: 1,429
  texts × 4 speeches = 5,601 examples + 287 B labels, 2 epochs (112 steps).
- 2026-12-02 10:00 — incident: editing `measure_gguf.sh` while it was running
  made bash read the new file halfway and overwrite `fumaca-q4`'s dev output
  with an error. Measurement redone. A running script is not edited.
- 2026-12-02 10:15 — merges of the short adapter, on the CPU (dictation / dev /
  dev median): run-time adapter 48/53, 45/50, 1.22 s; Q4_K_M 47/53, 42/50,
  1.19 s; Q5_K_M 47/53, 43/50; Q6_K 47/53, 44/50, 1.33 s; Q8_0 48/53, 44/50,
  1.60 s. `merge_q4_0.py` (official Q4_0, QAT scales, stochastic rounding)
  46/53, 44/50, 1.02 s; the same with plain rounding, 40/53: the grid theory
  confirmed. Latencies with the CPU shared with the training; they serve to
  compare among themselves.
- 2026-12-02 10:19 — the connection to Claude Code dropped; the r1 training
  (launched with `nohup` in a subshell) kept going, Claude Code's own
  background measurement died. Long chains now always go through `nohup`.
- 2026-12-02 10:35 — **counting rule fixed**: the probe marks ✔ when the model
  fails and surr delivers the original; the bench only counts that as a hit in
  the empty case. `compare.py` now follows the same rule, and the numbers above
  this point, counted the old way, change by 0 to 2 cases (the control goes to
  39/53; the short adapter, to 47/53). Table recounted in
  `docs/learning/gotcha-lora-merged-into-qat-model.md`.
- 2026-12-02 10:35 — r1, step 40 (validation 0.0186): run-time adapter 51/53,
  48/50 (Haiku 5.5: 47/50), 26/26; the stochastic Q4_0 got the same cases right
  and wrong on dictation and dev. Failures: `cmd-linha` ("nova linha" was in
  1 of 5,601 examples), `termos-getran` ("g tran"), `dev-termos-vocabulario`
  (a brand that sounds like a common word) and `dev-cmd-assunto` ("?" at the
  end). `speech.py`: commands mode more frequent in text with paragraphs, half
  of the blank lines become "nova linha", dictated break between sentences, and
  a similar-sounding brand ("a Carol da Orbitta").
- 2026-12-02 10:45 — generator: "ponto de interrogação", "ponto de exclamação",
  "aspas" and "parênteses" as a subject (none of the 1,429 texts had them).
  `assemble.py --long` joins clean texts into dictations of 300 to 750 words:
  r1 only saw speech of up to 235 words, and the ~5 min dictation has 824.
- 2026-12-02 10:56 — r1 finished (55 min, validation 0.0093). Strict count,
  CPU: run-time adapter 50/53, 47/50, 26/26; stochastic Q4_0 51/53, 47/50,
  26/26; step 80, 50/53 and 48/50. Step 40 (51/53, 48/50) remains the best:
  the validation fell, the cases did not improve. The differences between
  checkpoints are 1 case that comes and goes (`homofono-mas`, `dev-auto-acao`,
  `dev-cmd-assunto`).
- 2026-12-02 11:07 — gemma4:12b-it-qat through Ollama on the GPU: dev 45/50,
  test 45/50 (Haiku 5.5: 47/50 and 46/50). The fine-tuned E2B already passes the
  12b on dev.
- 2026-12-02 11:14 — long dictation (824 words) on the CPU, warm: r1 stochastic
  Q4_0 72 s, adapter 78 s, E2B without tuning 69 s; all three reach the end. It
  goes past surr's default 30 s timeout (`PostProcess/timeoutSeconds`): on the
  CPU, long dictation needs a larger timeout. gemma4:12b on the GPU took
  27.9 s.
- 2026-12-02 11:25 — `speech.py` for r2: each occurrence of a Vocabulary term
  comes out wrong in a different way ("getran 21 e o g tran 160"); the action
  or word of the same class comes first in the self-correction 40% of the time
  (in r1, 52% were numbers and only 34 swapped an action with "quer dizer");
  "mas" becomes "mais" more often (65 → ~270 examples); a similar-sounding
  brand also in "o contrato da Orbitta" (0.8% → 3.4% of the examples).
  `train.py` warns how many examples did not fit in `--max-len`.
- 2026-12-02 11:27 — speculative decoding by n-grams on long dictation, CPU:
  without it 72.8 s; `ngram-simple` 155 s (n=4) and 112 s (n=2); `ngram-mod`
  72.7 s. Identical text in all four. Not usable on the CPU
  (`docs/learning/failed-ngram-speculation-on-cpu.md`).
- 2026-12-02 11:30 — r1 wrote "às 17h00" in the long dictation: ~1.5% of the
  generator's texts have a round hour with zeros (66 training outputs).
  `speech.py` normalizes to "17h" (rule 7). Through Ollama 0.40.19, CPU only
  (`CPU=1 ollama_create.sh`, context 8192 in the Modelfile), r1 loaded
  (3.6 GB) and got the same cases right as `llama-server`: 51/53, 47/50, 26/26.
- 2026-12-02 11:35 — r2 chain queued: with 3,200 texts (or at 12:05) for the
  generator and the labeler, take gemma4:12b off the card, assemble
  (`--variants 4 --long 250`), train 1 epoch with checkpoints every 40 steps,
  give gemma4:12b back and evaluate.
- 2026-12-02 12:00 — r2 started: 3,212 texts × 4 speeches + 242 long
  dictations + 1,314 B labels = 13,864 examples (959 thousand answer tokens,
  3 times r1), 1 epoch, 165 steps; no example went past `--max-len`. The
  generator and the labeler stopped; Ollama's override went back to the
  original (without `OLLAMA_NUM_PARALLEL=4`, checked with `cmp`), with the
  service restarted with no model loaded.
- 2026-12-02 12:40 — r2, adapter on the CPU: step 40 with 52/53 and 49/50,
  step 80 with 52/53 and 49/50. `cmd-linha`, `termos-getran`, `dev-cmd-assunto`
  and `dev-termos-vocabulario` passed. Coming and going between checkpoints:
  `homofono-mas` ("Eu tentei mais não consegui", wrong in both),
  `dev-auto-acao` and `dev-longo` ("ponto de exclamação" became a period at
  step 40).
- 2026-12-02 12:45 — two causes in the data. (1) The subject "ponto de
  exclamação" (a new generator phenomenon) left more examples with the
  expression as a word (160) than as a command (73). (2) The evaluation cases,
  like real dictations, have a median of 9 words; the training, 36, with only
  5.6% up to 12 words. r3: `assemble.py --short 4000` (a lone sentence, the
  shortest of three drawn: median of 11 words), text that talks about
  punctuation yields 2 speeches, in commands mode a short sentence gets a
  dictated "!" (521 commands against 119 words), 20 more action pairs in the
  self-correction. 17,669 examples; r3 starts when r2 frees the card. r2 stays
  as a reserve.
- 2026-12-02 13:42 — r2 evaluated (checkpoints 40 to 160 and final): 52/53 in
  all; dev 49/50 at steps 40 and 80, 50/50 from 120 on; final 26/26. Written
  into the stochastic Q4_0: 52/53, 49/50, 26/26 (`dev-auto-acao` failed again).
  `homofono-mas` fails at every r2 checkpoint.
- 2026-12-02 13:45 — **choice rule, written before seeing r3:** the candidate
  is the GGUF that goes to Ollama (stochastic Q4_0), not the adapter. The one
  with the most hits on dictation + dev (103 cases) wins; on a tie,
  `post-processing` (26); on a tie, the end of the newest round. Only the
  chosen one is measured on `dictation-test.json`, once, and the number is
  published as it comes out. The merge seed is not chosen by the cases.
- 2026-12-02 13:55 — r3, step 40 (validation 0.0244), adapter on the CPU: 51/53
  and 49/50. `dev-longo` passed (the dictated "!" is back). `termos-getran`
  ("GTAN 160") and `dev-cmd-parenteses-aspas` (the "abre parênteses" stayed
  written out) failed. Count: in r3, "abre parênteses" becomes "(" in 72
  examples and "parênteses" stays as a word in 73. r2 had 70 against 119 and
  got it right at every checkpoint, so the count alone does not explain the
  failure.
- 2026-12-02 14:06 — r3, step 80 (validation 0.0158): 52/53 and 48/50.
  `homofono-mas` passed ("Eu tentei, mas não consegui."). `termos-getran`,
  `dev-auto-acao` and `dev-cmd-assunto` ("?" at the end again) failed.
- 2026-12-02 14:25 — r3, step 120 (validation 0.0131): 52/53 and 50/50, the same
  numbers as r2 at step 120.
- 2026-12-02 14:58 — r3 finished (87.9 min; validation 0.0105 at step 160 and
  0.0098 at the end). Adapter: 52/53, 50/50, 26/26.
  Written into the stochastic Q4_0 (3.56% of the weights changed step):
  52/53, 48/50, 26/26, with `dev-auto-acao` ("Causa o pedido, quer dizer, só
  pausa o pedido.") and `dev-cmd-assunto` ("Tem ponto de interrogação demais
  nesse texto?"). r3's validation loss is not comparable with r2's: each round
  has its own validation set, and r3's includes short sentences.
- 2026-12-02 15:00 — **choice by the 13:45 rule: r2** (52 + 49 = 101, against
  52 + 48 = 100 for r3). Blind test on r2 written into the Q4_0, CPU,
  `llama-server`, measured once: **45/50** (Haiku 5.5: 46/50; gemma4:12b on the
  GPU: 45/50). Failures: `tst-auto-frase-nova` (did not undo the correction that
  already came punctuated), `tst-mantem-nao` (deleted the "não," of the
  answer), `tst-homofono-por-que` ("porque"), `tst-longo` (kept "gateway, ou
  melhor, no proxy"; all three models miss this case) and
  `tst-cmd-nova-linha`. In the latter the model deleted the middle line
  ("Olá, Rita.\nAbraço."), and surr's length guard delivered the original. Two
  of the five errors delete content; Haiku's and the 12b's are about format or
  correction.
- 2026-12-02 15:01 — `final.sh` received the GGUF with a relative path and
  changed folder before using it: the creation in Ollama failed, and the rest
  measured a nonexistent model (every request came back "model not found"). The
  outputs were deleted. Now the path is resolved before the folder change, and
  a failure in the creation stops the script.
- 2026-12-02 15:03 — final measurement (`final.sh`, Ollama 0.40.19, no training
  or other measurement; a background video process used ~0.4 core). GPU: 52/53
  in the 2 rounds, median 0.17 s, first call 3.5 s; 26/26; dev 49/50 and test
  45/50, with the same failures as `llama-server` case by case; long dictation
  7.7 s (824 → 800 words, through to the end); +1,675 MiB of video memory
  (gemma4:12b takes 7.6 GiB). CPU (second Ollama, 6 threads): 52/53 in the
  2 rounds, median 1.02 s, p90 1.55 s; 26/26 with a median of 1.9 s (each case
  swaps the prompt); long dictation 67 s; RSS of 3,629 MiB; first dictation
  with the model out of memory 12.9 s, within the 30 s timeout, and the
  following ones 1.2 to 1.3 s. The second Ollama's log went to
  `ollama-cpu-surr-ditado-e2b.log`; the campaign's `ollama-cpu.log` went back
  to the original.
- 2026-12-02 15:15 — `balance.py`: counts the speech length and, for each spoken
  command, how many examples convert it and how many mention the symbol as a
  word. Recounted with it: in r2, "ponto de exclamação" stayed as a word in 162
  examples (not 160) and "ponto de interrogação", in 133; in r3, "ponto de
  exclamação" stayed in 521 commands against 123 words (not 119). r1 had 5,601
  examples in total (5,314 of dictation + 287 B labels), and not 5,601 plus
  287, as the 10:00 entry says. Dictated "nova linha": 1 example in r1, 336 in
  r2 and 386 in r3.
