---
license: apache-2.0
language:
{{languages}}
base_model: openai/whisper-large-v3
base_model_relation: quantized
library_name: transcribe.cpp
pipeline_tag: automatic-speech-recognition
tags:
  - gguf
  - transcribe.cpp
  - whisper
  - asr
  - speech-to-text
  - speech-translation
  - pt-br
  - surr
---

**English** · [Português (Brasil)](https://huggingface.co/{{repo}}/blob/main/README.pt-BR.md)

<p align="center">
  <img src="{{badge}}" alt="Whisper Large v3: OpenAI's speech recognition, in GGUF, copied for surr" width="100%">
</p>

<p align="center">
  <a href="https://github.com/DanielFreitasDev/surr"><img alt="surr project on GitHub" src="https://img.shields.io/badge/project-surr-7c5cff?logo=github&logoColor=white"></a>
  <a href="https://huggingface.co/openai/whisper-large-v3"><img alt="Original model by OpenAI" src="https://img.shields.io/badge/original-OpenAI_Whisper-555"></a>
  <a href="https://huggingface.co/{{repo}}/blob/main/LICENSE"><img alt="Apache 2.0 license" src="https://img.shields.io/badge/license-Apache_2.0-2ea44f"></a>
  <a href="https://github.com/handy-computer/transcribe.cpp"><img alt="GGUF format for transcribe.cpp" src="https://img.shields.io/badge/GGUF-transcribe.cpp-1fd1c1"></a>
  <a href="https://github.com/DanielFreitasDev/surr#-local-models"><img alt="Word error rate in Brazilian Portuguese: 13.00%" src="https://img.shields.io/badge/pt--BR_WER-13.00%25-b57cff"></a>
</p>

# Whisper Large v3 in GGUF

Whisper's highest accuracy in the **Local** mode of
[surr](https://github.com/DanielFreitasDev/surr), the voice dictation app for KDE
Plasma: OpenAI's [Whisper Large v3](https://huggingface.co/openai/whisper-large-v3),
converted to GGUF by [handy-computer](https://huggingface.co/handy-computer)
to run on [transcribe.cpp](https://github.com/handy-computer/transcribe.cpp).
It transcribes speech in 100 languages and translates speech from any of them
into English, on your own computer, with no internet.

{{copy_notice}}

## Highlights

- **The most accurate Whisper:** 13.00% error in Brazilian Portuguese, averaged
  over three sets measured by surr (the Turbo gets 13.51%).
- **It translates:** speech in any supported language becomes English text. The
  Turbo does not do this.
- **For a graphics card:** 1.55 billion parameters, 1.67 GB in Q8_0. On the
  CPU, it is slower than the speech itself.

## Files

{{files}}

- `SHA256SUMS`: the checksum above, to verify with `sha256sum -c`.
- `LICENSE`: the Apache 2.0 license, copied from the origin.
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
build/bin/transcribe-cli -m whisper-large-v3-Q8_0.gguf input.wav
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
| **Whisper Large v3, unquantized** | whisper.cpp | 3.42% | 15.03% | 20.54% | **13.00%** |
| Whisper Large v3 Turbo, Q8_0 | whisper.cpp | 3.58% | 15.42% | 21.52% | 13.51% |
| Parakeet Ultra, Q8_0 | transcribe.cpp | 3.84% | 15.43% | 19.59% | 12.95% |
| Qwen3-ASR 1.7B, Q8_0 | transcribe.cpp | 4.09% | 17.32% | 19.50% | 13.64% |

The Large v3 number is for the unquantized model, through whisper.cpp. The Q8_0
here did not go through this bench; on LibriSpeech, in English, 8-bit
quantization changes the error by 0.01 point (below).

### In English, and speed

Measured by handy-computer on LibriSpeech test-clean (2,620 sentences), through
transcribe.cpp: **1.82%** in Q8_0, against 1.81% unquantized. OpenAI reports
2.01% on the same set. In speed, handy-computer measured 2.1 times real
time on Vulkan and 0.6 times on the CPU of a Ryzen 7 4750U (higher is
faster): without a graphics card, transcribing takes longer than the speech itself.

## Model details

### Description

Whisper is OpenAI's speech recognizer, introduced in the paper
*Robust Speech Recognition via Large-Scale Weak Supervision* (Radford et al.,
2022). Large v3 has the architecture of Large and Large v2, with two differences:
128 mel bins at the input, instead of 80, and a language token for Cantonese.
It was trained on 1 million hours of weakly labeled audio and 4 million
hours labeled by Large v2, and errs 10% to 20% less than Large v2.

| Technical sheet | |
|---|---|
| **Developed by** | OpenAI |
| **Converted to GGUF by** | handy-computer, from `openai/whisper-large-v3` at commit `06f233f`, checked against transformers |
| **Type** | automatic speech recognition (ASR) and speech translation: encoder-decoder transformer |
| **Input** | 16 kHz mono audio; 128 mel bins, 30 s windows |
| **Output** | text with punctuation and capitalization, timestamps per segment |
| **Languages** | 100, with automatic language detection; translation into English |
| **Parameters** | 1.55 billion |
| **Quantization** | Q8_0 (8 bits) |
| **License** | Apache 2.0 |

### Sources

- Original model: [openai/whisper-large-v3](https://huggingface.co/openai/whisper-large-v3)
- Conversion: [handy-computer/whisper-large-v3-gguf](https://huggingface.co/handy-computer/whisper-large-v3-gguf/tree/{{origin_revision}}), revision `{{origin_revision_short}}`
- Paper: [arXiv:2212.04356](https://arxiv.org/abs/2212.04356)
- Engine: [transcribe.cpp](https://github.com/handy-computer/transcribe.cpp)

## Uses

**Direct use:** transcription of audio and video on your computer, with no
internet, when accuracy matters more than speed; translation of speech into
English.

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

**Recommendations:** review the text before using it for anything important. For
everyday dictation, the [Turbo](https://huggingface.co/{{account}}/whisper-large-v3-turbo-gguf)
or [Parakeet Ultra](https://huggingface.co/{{account}}/parakeet-ultra-gguf)
respond much faster.

## Origin and license

- **License:** [Apache 2.0](LICENSE), that of `openai/whisper-large-v3`.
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
models are in the [surr collection]({{collection}}). Questions and problems:
[surr issues on GitHub](https://github.com/DanielFreitasDev/surr/issues) or the
**Community** tab of this page.
