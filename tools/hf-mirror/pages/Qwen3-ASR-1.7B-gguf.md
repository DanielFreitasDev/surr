---
license: apache-2.0
language:
{{languages}}
base_model: Qwen/Qwen3-ASR-1.7B
base_model_relation: quantized
library_name: transcribe.cpp
pipeline_tag: automatic-speech-recognition
tags:
  - gguf
  - transcribe.cpp
  - qwen3
  - qwen3-asr
  - asr
  - speech-to-text
  - pt-br
  - surr
---

**English** · [Português (Brasil)](https://huggingface.co/{{repo}}/blob/main/README.pt-BR.md)

<p align="center">
  <img src="{{badge}}" alt="Qwen3-ASR 1.7B: Alibaba's (Qwen) speech recognition, in GGUF, copied for surr" width="100%">
</p>

<p align="center">
  <a href="https://github.com/DanielFreitasDev/surr"><img alt="surr project on GitHub" src="https://img.shields.io/badge/project-surr-7c5cff?logo=github&logoColor=white"></a>
  <a href="https://huggingface.co/Qwen/Qwen3-ASR-1.7B"><img alt="Original model by Qwen" src="https://img.shields.io/badge/original-Qwen3--ASR-555"></a>
  <a href="https://huggingface.co/{{repo}}/blob/main/LICENSE"><img alt="Apache 2.0 license" src="https://img.shields.io/badge/license-Apache_2.0-2ea44f"></a>
  <a href="https://github.com/handy-computer/transcribe.cpp"><img alt="GGUF format for transcribe.cpp" src="https://img.shields.io/badge/GGUF-transcribe.cpp-1fd1c1"></a>
  <a href="https://github.com/DanielFreitasDev/surr#-local-models"><img alt="Word error rate in Brazilian Portuguese: 13.64%" src="https://img.shields.io/badge/pt--BR_WER-13.64%25-b57cff"></a>
</p>

# Qwen3-ASR 1.7B in GGUF

[Qwen3-ASR 1.7B](https://huggingface.co/Qwen/Qwen3-ASR-1.7B), from Alibaba's Qwen
team, converted to GGUF by [handy-computer](https://huggingface.co/handy-computer)
to run on [transcribe.cpp](https://github.com/handy-computer/transcribe.cpp), in the
**Local** mode of [surr](https://github.com/DanielFreitasDev/surr), the voice
dictation app for KDE Plasma. An audio model with an LLM inside: it transcribes 30
languages and 22 Chinese dialects on your own computer, with no internet.

{{copy_notice}}

## Highlights

- **A different way of listening:** an audio encoder feeds a Qwen3 LLM, instead of
  Whisper's encoder-decoder or Parakeet's transducer.
- **Spontaneous speech:** 19.50% error on CORAA (conversational Brazilian
  Portuguese), the lowest on surr's bench for that set.
- **30 languages and 22 Chinese dialects**, with automatic language detection.
- **Heavy:** 2.19 GB in Q8_0. In surr it is the fallback, for those who have a
  graphics card.

## Files

{{files}}

- `SHA256SUMS`: the checksum above, to verify with `sha256sum -c`.
- `LICENSE`: the Apache 2.0 license, copied from the origin.
- `NOTICE`: handy-computer's notice about the GGUF conversion.
- `ORIGIN.md`: the origin's page at the copied revision, unchanged, with Qwen's
  original model card.

## How to use

### In surr

{{in_surr}}

### In transcribe.cpp

These files are for [transcribe.cpp](https://github.com/handy-computer/transcribe.cpp).
The `qwen-asr` package and vLLM use the original weights.

```bash
git clone https://github.com/handy-computer/transcribe.cpp
cd transcribe.cpp
# with a graphics card, add -DTRANSCRIBE_VULKAN=ON to the first cmake
cmake -B build && cmake --build build -j
# the engine reads 16 kHz mono WAV
ffmpeg -i input.mp3 -ar 16000 -ac 1 input.wav
build/bin/transcribe-cli -m Qwen3-ASR-1.7B-Q8_0.gguf input.wav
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
| **Qwen3-ASR 1.7B, Q8_0 (this file)** | transcribe.cpp | 4.09% | 17.32% | **19.50%** | **13.64%** |
| Parakeet Ultra, Q8_0 | transcribe.cpp | 3.84% | 15.43% | 19.59% | 12.95% |
| Whisper Large v3, unquantized | whisper.cpp | 3.42% | 15.03% | 20.54% | 13.00% |
| Whisper Large v3 Turbo, Q8_0 | whisper.cpp | 3.58% | 15.42% | 21.52% | 13.51% |

### In English, and speed

Measured by handy-computer on LibriSpeech test-clean (2,620 sentences), through
transcribe.cpp: **1.61%** in Q8_0, against 1.62% in BF16. In speed, 3.8 times
real time on Vulkan and 2 times on the CPU of a Ryzen 7 4750U (higher is
faster).

## Model details

### Description

The Qwen3-ASR family (1.7B and 0.6B) is born from Qwen3-Omni and recognizes the
language and speech in 30 languages and 22 Chinese dialects. Qwen reports that the
1.7B reaches the state of the art among open speech recognition models and
competes with the best commercial APIs. Inside, a bidirectional audio encoder
feeds a causal Qwen3 LLM with audio tokens.

| Technical sheet | |
|---|---|
| **Developed by** | Qwen team, Alibaba |
| **Converted to GGUF by** | handy-computer, from `Qwen/Qwen3-ASR-1.7B` at commit `7278e1e`, checked against `qwen_asr` 0.0.6 |
| **Type** | automatic speech recognition (ASR): audio encoder and Qwen3 LLM |
| **Input** | 16 kHz mono audio |
| **Output** | text in the language of the speech |
| **Languages** | 30, and 22 Chinese dialects, with automatic detection |
| **Parameters** | 1.7 billion in the LLM, 2 billion with the encoder |
| **Quantization** | Q8_0 (8 bits) |
| **License** | Apache 2.0 |

Through transcribe.cpp, it does not yet accept a language hint, does not give
timestamps and does not transcribe in real time (streaming).

### Sources

- Original model: [Qwen/Qwen3-ASR-1.7B](https://huggingface.co/Qwen/Qwen3-ASR-1.7B)
- Conversion: [handy-computer/Qwen3-ASR-1.7B-gguf](https://huggingface.co/handy-computer/Qwen3-ASR-1.7B-gguf/tree/{{origin_revision}}), revision `{{origin_revision_short}}`
- Technical report: [arXiv:2601.21337](https://arxiv.org/abs/2601.21337)
- Engine: [transcribe.cpp](https://github.com/handy-computer/transcribe.cpp)

## Uses

**Direct use:** transcribing audio and video on your computer, with no internet,
with a graphics card; spontaneous speech, where it had the lowest error on
surr's bench (CORAA); languages the other catalog models do not cover, such as
Chinese and its dialects.

**Out of scope:** computers without a graphics card, for dictation (it gets
slow); translation; high-stakes decisions without human review, where a
transcription error becomes an outcome error.

## Risks, biases and limitations

- **It errs more on read speech and on MuPe:** 4.09% on FLEURS and 17.32% on MuPe,
  against Parakeet Ultra's 3.84% and 15.43%.
- **No timestamps through transcribe.cpp,** which does not yet compute them for
  this model.
- **Uneven performance across languages and accents**, as in every speech
  recognizer.

**Recommendations:** review the text before using it for anything important. For
dictating in Portuguese, Parakeet Ultra or Whisper Turbo respond faster.

## Origin and license

- **License:** [Apache 2.0](LICENSE), that of `Qwen/Qwen3-ASR-1.7B`.
- **Credits:** model by the Qwen team (Alibaba); conversion and quantization by
  handy-computer ([`NOTICE`](NOTICE)); unchanged copy by the surr project.

## Citation

```bibtex
@article{Qwen3-ASR,
  title={Qwen3-ASR Technical Report},
  author={Xian Shi, Xiong Wang, Zhifang Guo, Yongqi Wang, Pei Zhang, Xinyu Zhang, Zishan Guo, Hongkun Hao, Yu Xi, Baosong Yang, Jin Xu, Jingren Zhou, Junyang Lin},
  journal={arXiv preprint arXiv:2601.21337},
  year={2026}
}
```

## About this copy

Maintained by the account [{{account}}](https://huggingface.co/{{account}}) for the
[surr](https://github.com/DanielFreitasDev/surr) project (GPL-3.0). The other surr
models are in the [surr collection]({{collection}}). Questions and problems:
[surr issues on GitHub](https://github.com/DanielFreitasDev/surr/issues) or the
**Community** tab of this page.
