---
name: N-gram speculative decoding does not speed up long dictation on the CPU
description: on llama-server b12923, ngram-simple made the 824-word dictation 1.5 to 2 times slower on the CPU (72 s → 112 s and 155 s) and ngram-mod changed nothing; the answer's punctuation and capital letters break the sequences that repeat the speech.
type: project
category: failed
date: 2026-12-02
---
**Idea:** post-processing rewrites the speech almost word for word, so the
answer repeats long stretches of the input. llama.cpp's n-gram speculative
decoding looks for the last generated tokens in the context and proposes the
following ones for free; with the draft accepted, the model checks several
tokens in a single pass. On paper, it would shorten the ~70 s of long dictation
on the CPU.

**Measurement** (2026-12-02, Ryzen 5 4600G, 6 threads, llama-server b12923,
Gemma 4 E2B fine-tuned in r1, Q4_0, `tools/llm-bench/long-dictation.txt` with
824 words, warm model, `tools/finetune/long_gguf.sh` with
`SERVER_ARGS="--spec-type …"`):

```
no speculation                              72.8 s
ngram-simple, size-n 4, size-m 24          155.0 s
ngram-simple, size-n 2, size-m 16          111.5 s
ngram-mod (defaults)                        72.7 s
```

The four texts came out identical (temperature 0), so the loss is only in time.

**Why it did not work:** the speech arrives without punctuation and in
lowercase, and the answer puts a comma, period and capital letter every few
words. After each sign, the last n generated tokens do not exist in the input,
and when the draft exists, it is wrong right at the next sign. On the CPU,
checking a draft batch costs almost the same as generating each token, so a
rejected draft is time thrown away. `ngram-mod` with the defaults (a minimum of
48 draft tokens) almost never fires.

**Applicability:** it holds for the CPU and for this kind of task (rewriting raw
speech). On the GPU, where checking a batch is almost free, the result may be
different, and it was not measured. For long dictation on the CPU, what solves
it is the post-processing deadline (`PostProcess/timeoutSeconds`), not
speculation.
