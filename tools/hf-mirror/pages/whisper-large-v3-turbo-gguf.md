---
license: mit
language:
{{languages}}
base_model: openai/whisper-large-v3-turbo
base_model_relation: quantized
library_name: transcribe.cpp
pipeline_tag: automatic-speech-recognition
tags:
  - gguf
  - transcribe.cpp
  - whisper
  - asr
  - speech-to-text
  - pt-br
  - surr
---

**English** · [Português (Brasil)](https://huggingface.co/{{repo}}/blob/main/README.pt-BR.md)

<p align="center">
  <img src="{{badge}}" alt="Whisper Large v3 Turbo: OpenAI's speech recognition, in GGUF, copied for surr" width="100%">
</p>

<p align="center">
  <a href="https://github.com/DanielFreitasDev/surr"><img alt="surr project on GitHub" src="https://img.shields.io/badge/project-surr-7c5cff?logo=github&logoColor=white"></a>
  <a href="https://huggingface.co/openai/whisper-large-v3-turbo"><img alt="Original model by OpenAI" src="https://img.shields.io/badge/original-OpenAI_Whisper-555"></a>
  <a href="https://huggingface.co/{{repo}}/blob/main/LICENSE"><img alt="MIT license" src="https://img.shields.io/badge/license-MIT-2ea44f"></a>
  <a href="https://github.com/handy-computer/transcribe.cpp"><img alt="GGUF format for transcribe.cpp" src="https://img.shields.io/badge/GGUF-transcribe.cpp-1fd1c1"></a>
  <a href="https://github.com/DanielFreitasDev/surr#-local-models"><img alt="Word error rate in Brazilian Portuguese: 13.51%" src="https://img.shields.io/badge/pt--BR_WER-13.51%25-b57cff"></a>
</p>

# Whisper Large v3 Turbo in GGUF

The default model of the **Local** mode of [surr](https://github.com/DanielFreitasDev/surr),
the voice dictation app for KDE Plasma: OpenAI's
[Whisper Large v3 Turbo](https://huggingface.co/openai/whisper-large-v3-turbo),
converted to GGUF by [handy-computer](https://huggingface.co/handy-computer)
to run on [transcribe.cpp](https://github.com/handy-computer/transcribe.cpp).
It transcribes speech in 100 languages on your own computer, with no internet, and
is one of the best in Brazilian Portuguese.

{{copy_notice}}

## Highlights

- **Almost the quality of Large v3, much faster:** the same encoder, with the
  decoder cut from 32 to 4 layers (809 million parameters, against 1.55
  billion).
- **13.51% error in Brazilian Portuguese**, averaged over three speech sets
  measured by surr. The full Large v3 gets 13.00%.
- **Fast on a graphics card:** 341 ms to transcribe 10 s of speech on an RTX 3060.
- **Two sizes:** Q8_0 (886 MB) and Q5_K_M (620 MB), with practically the same error.

## Files

{{files}}

- `SHA256SUMS`: the checksums above, to verify with `sha256sum -c`.
- `LICENSE`: OpenAI's MIT license, copied from the origin.
- `NOTICE`: handy-computer's notice about the GGUF conversion.
- `ORIGIN.md`: the origin's page at the copied revision, unchanged, with OpenAI's
  original model card.

## How to use

### In surr

{{in_surr}}

### In transcribe.cpp

These files are for [transcribe.cpp](https://github.com/handy-computer/transcribe.cpp).
whisper.cpp uses another format (the `ggml-*.bin` files) and does not open them.

```bash
git clone https://github.com/handy-computer/transcribe.cpp
cd transcribe.cpp
# with a graphics card, add -DTRANSCRIBE_VULKAN=ON to the first cmake
cmake -B build && cmake --build build -j
# the engine reads 16 kHz mono WAV
ffmpeg -i input.mp3 -ar 16000 -ac 1 input.wav
build/bin/transcribe-cli -m whisper-large-v3-turbo-Q8_0.gguf input.wav
```

### Download

{{download}}

## Performance

### In Brazilian Portuguese

Word error rate (WER: lower is better), measured by surr on 2026-11-30 on an
RTX 3060, on three Brazilian Portuguese speech sets: FLEURS (919 read
sentences), MuPe and CORAA (1,500 spontaneous speech segments each).

| Model | Engine | FLEURS | MuPe | CORAA | Average |
|---|---|---:|---:|---:|---:|
| **Whisper Large v3 Turbo, Q8_0** | whisper.cpp | 3.58% | 15.42% | 21.52% | **13.51%** |
| **Whisper Large v3 Turbo, Q5_K** | whisper.cpp | 3.62% | 15.46% | 21.50% | **13.53%** |
| Whisper Large v3 Turbo, unquantized | whisper.cpp | 3.56% | 15.25% | 21.58% | 13.46% |
| Whisper Large v3, unquantized | whisper.cpp | 3.42% | 15.03% | 20.54% | 13.00% |
| Parakeet Ultra, Q8_0 | transcribe.cpp | 3.84% | 15.43% | 19.59% | 12.95% |

The Turbo numbers come from whisper.cpp, with the same model at the same
quantizations, in its own format. With this GGUF, through transcribe.cpp, the
first 200 FLEURS segments scored 3.30%, against whisper.cpp's 3.03% with beam
search of 5. The difference comes from transcribe.cpp's greedy search.

### Speed

Measured by surr, with Q8_0 already loaded:

| Machine | Load | 10 s of speech | 5 min of speech |
|---|---:|---:|---:|
| RTX 3060 12 GB (Vulkan) | 0.7 to 1.2 s | 0.34 s | 6.9 s |
| Ryzen 5 4600G, CPU only (6 cores) | 0.06 s | 10.3 s | - |

Without a graphics card, prefer [Parakeet Ultra](https://huggingface.co/{{account}}/parakeet-ultra-gguf):
15 times faster on the CPU, with equal or lower error in Portuguese.

### In English

Measured by handy-computer on LibriSpeech test-clean (2,620 sentences), through
transcribe.cpp: **2.00%** in Q8_0 and in Q5_K_M. OpenAI reports 2.10% on the same
set. In speed, handy-computer measured 3.4 times real time on Vulkan
and 0.8 times on the CPU of a Ryzen 7 4750U (higher is faster).

## Model details

### Description

Whisper is OpenAI's speech recognizer, introduced in the paper
*Robust Speech Recognition via Large-Scale Weak Supervision* (Radford et al.,
2022) and trained on more than 5 million hours of labeled audio. Large v3
Turbo is Large v3 pruned and fine-tuned again: the same encoder, with the
decoder cut from 32 to 4 layers. It is much faster, with a small loss of
quality.

| Technical sheet | |
|---|---|
| **Developed by** | OpenAI |
| **Converted to GGUF by** | handy-computer, from `openai/whisper-large-v3-turbo` at commit `41f01f3`, checked against transformers |
| **Type** | automatic speech recognition (ASR): encoder-decoder transformer |
| **Input** | 16 kHz mono audio; 128 mel bins, 30 s windows |
| **Output** | text with punctuation and capitalization, timestamps per segment |
| **Languages** | 100, with automatic language detection |
| **Parameters** | 809 million |
| **Quantization** | Q8_0 (8 bits) and Q5_K_M (5 bits) |
| **License** | MIT |

The Turbo does not translate: it was fine-tuned on transcription only. To
translate speech into English, use [Whisper Large v3](https://huggingface.co/{{account}}/whisper-large-v3-gguf).

### Sources

- Original model: [openai/whisper-large-v3-turbo](https://huggingface.co/openai/whisper-large-v3-turbo)
- Conversion: [handy-computer/whisper-large-v3-turbo-gguf](https://huggingface.co/handy-computer/whisper-large-v3-turbo-gguf/tree/{{origin_revision}}), revision `{{origin_revision_short}}`
- Paper: [arXiv:2212.04356](https://arxiv.org/abs/2212.04356)
- Why the Turbo: [OpenAI discussion](https://github.com/openai/whisper/discussions/2363)
- Engine: [transcribe.cpp](https://github.com/handy-computer/transcribe.cpp)

## Uses

**Direct use:** dictation and transcription of audio and video on your computer,
with no internet: messages, documents, meeting minutes, subtitles (`.srt` and
`.vtt`).

**Out of scope**, as OpenAI says: transcribing people recorded without
consent; classifying people or inferring traits about them; high-stakes
decisions without human review, where a transcription error becomes an outcome
error.

## Risks, biases and limitations

From OpenAI's original page, in short:

- **Hallucination:** trained on large-scale noisy data, the model sometimes
  writes words nobody said, especially on short segments, in silence or with
  noise.
- **Uneven performance:** it errs more in languages with little training data and
  varies with the speaker's accent, dialect, gender, age and other traits.
- **Repetition:** the sequence-to-sequence architecture can repeat passages.

**Recommendations:** review the text before using it for anything important.
Without a graphics card, use Parakeet Ultra.

## Origin and license

- **License:** [MIT](LICENSE), that of `openai/whisper-large-v3-turbo`. At the
  copied revision, the origin's page said Apache 2.0; handy-computer corrected it
  to MIT on 2026-10-16.
- **Credits:** model by OpenAI; conversion and quantization by handy-computer
  ([`NOTICE`](NOTICE)); unchanged copy by the surr project.

## Citation

```bibtex
@misc{radford2022whisper,
  doi = {10.48550/ARXIV.2212.04356},
  url = {https://arxiv.org/abs/2212.04356},
  author = {Radford, Alec and Kim, Jong Wook and Xu, Tao and Brockman, Greg and McLeavey, Christine and Sutskever, Ilya},
  title = {Robust Speech Recognition via Large-Scale Weak Supervision},
  publisher = {arXiv},
  year = {2022},
  copyright = {arXiv.org perpetual, non-exclusive license}
}
```

## About this copy

Maintained by the account [{{account}}](https://huggingface.co/{{account}}) for the
[surr](https://github.com/DanielFreitasDev/surr) project (GPL-3.0). The other surr
models are in the [surr collection]({{collection}}). Questions and
problems: [surr issues on GitHub](https://github.com/DanielFreitasDev/surr/issues)
or the **Community** tab of this page.
