---
license: cc-by-4.0
language:
{{languages}}
base_model: moondream/parakeet-ultra
base_model_relation: quantized
library_name: transcribe.cpp
pipeline_tag: automatic-speech-recognition
tags:
  - gguf
  - transcribe.cpp
  - parakeet
  - fastconformer
  - tdt
  - asr
  - speech-to-text
  - pt-br
  - surr
---

**English** · [Português (Brasil)](https://huggingface.co/{{repo}}/blob/main/README.pt-BR.md)

<p align="center">
  <img src="{{badge}}" alt="Parakeet Ultra: NVIDIA's Parakeet v3, post-trained by Moondream, in GGUF, copied for surr" width="100%">
</p>

<p align="center">
  <a href="https://github.com/DanielFreitasDev/surr"><img alt="surr project on GitHub" src="https://img.shields.io/badge/project-surr-7c5cff?logo=github&logoColor=white"></a>
  <a href="https://huggingface.co/moondream/parakeet-ultra"><img alt="Original model by Moondream" src="https://img.shields.io/badge/original-Moondream_Parakeet_Ultra-555"></a>
  <a href="https://huggingface.co/{{repo}}/blob/main/LICENSE"><img alt="CC-BY 4.0 license" src="https://img.shields.io/badge/license-CC--BY_4.0-2ea44f"></a>
  <a href="https://github.com/handy-computer/transcribe.cpp"><img alt="GGUF format for transcribe.cpp" src="https://img.shields.io/badge/GGUF-transcribe.cpp-1fd1c1"></a>
  <a href="https://github.com/DanielFreitasDev/surr#-local-models"><img alt="Word error rate in Brazilian Portuguese: 12.95%" src="https://img.shields.io/badge/pt--BR_WER-12.95%25-b57cff"></a>
</p>

# Parakeet Ultra in GGUF

The model [surr](https://github.com/DanielFreitasDev/surr) recommends for those
without a graphics card: Moondream's [Parakeet Ultra](https://huggingface.co/moondream/parakeet-ultra),
a post-trained version of NVIDIA's Parakeet TDT 0.6B v3,
converted to GGUF by [handy-computer](https://huggingface.co/handy-computer)
to run on [transcribe.cpp](https://github.com/handy-computer/transcribe.cpp).
It transcribes 25 European languages, Portuguese among them, on your own computer,
with no internet.

{{copy_notice}}

## Highlights

- **The lowest error in Brazilian Portuguese in surr's catalog:** 12.95% averaged
  over three sets, ahead of Whisper Large v3 (13.00%) and the Turbo (13.51%).
- **Fast even without a graphics card:** 0.66 s for 10 s of speech on the CPU alone,
  15 times faster than Whisper Turbo; 0.13 s on an RTX 3060.
- **Better than the original Parakeet v3** in every group Moondream measured:
  on FLEURS in Portuguese, 3.96% against 4.65%.
- **Long audio:** a small voice-detection head cuts long recordings at the
  pauses, into segments of up to 30 s.

## Files

{{files}}

- `SHA256SUMS`: the checksum above, to verify with `sha256sum -c`.
- `LICENSE`: the CC-BY 4.0 license, copied from the origin.
- `NOTICE`: handy-computer's notice about the GGUF conversion.
- `ORIGIN.md`: the origin's page at the copied revision, unchanged, with Moondream's
  original model card.

## How to use

### In surr

{{in_surr}}

### In transcribe.cpp

These files are for [transcribe.cpp](https://github.com/handy-computer/transcribe.cpp).
NeMo and Photon use other formats.

```bash
git clone https://github.com/handy-computer/transcribe.cpp
cd transcribe.cpp
# with a graphics card, add -DTRANSCRIBE_VULKAN=ON to the first cmake
cmake -B build && cmake --build build -j
# the engine reads 16 kHz mono WAV
ffmpeg -i input.mp3 -ar 16000 -ac 1 input.wav
build/bin/transcribe-cli -m parakeet-ultra-Q8_0.gguf input.wav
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
| **Parakeet Ultra, Q8_0 (this file)** | transcribe.cpp | 3.84% | 15.43% | 19.59% | **12.95%** |
| Whisper Large v3, unquantized | whisper.cpp | 3.42% | 15.03% | 20.54% | 13.00% |
| Whisper Large v3 Turbo, Q8_0 | whisper.cpp | 3.58% | 15.42% | 21.52% | 13.51% |
| Parakeet TDT 0.6B v3, Q8_0 | transcribe.cpp | 4.15% | 15.78% | 21.00% | 13.64% |

Through `surr-engine`, surr's engine, the first 200 FLEURS segments scored
3.18% with this file on Vulkan, against 3.15% on the bench through CUDA.

### Speed

Measured by surr with this file:

| Machine | Load | 10 s of speech | 5 min of speech |
|---|---:|---:|---:|
| RTX 3060 12 GB (Vulkan) | 0.5 to 0.6 s | 0.13 s | 5.2 s |
| Ryzen 5 4600G, CPU only (6 cores) | 0.35 s | 0.66 s | 27.7 s |

### By Moondream and handy-computer

Moondream compared Ultra with the original Parakeet v3, on the same scoring
(WER, %):

| Set | Parakeet TDT 0.6B v3 | Parakeet Ultra |
|---|---:|---:|
| Open ASR Leaderboard, 7 English sets | 6.26 | **5.80** |
| FLEURS, 25 languages | 11.62 | **9.55** |
| FLEURS, Portuguese | 4.65 | **3.96** |
| Business speech (AA-WER style) | 6.15 | **5.79** |
| Background noise, 9 MUSAN conditions | 6.72 | **5.82** |
| TED-LIUM, full talks | 2.71 | **1.94** |

handy-computer measured this Q8_0 through transcribe.cpp: 1.80% on LibriSpeech
test-clean and 4.16% on FLEURS in Portuguese, with its own punctuator (which gives
slightly higher numbers than Moondream's). In speed, 23 times real time on
Vulkan and 13 times on the CPU of a Ryzen 7 4750U.

## Model details

### Description

Parakeet TDT 0.6B v3 is NVIDIA's multilingual speech recognizer: a
FastConformer encoder with a TDT transducer decoder, which predicts each
token together with its duration. Moondream post-trained this model without changing
the architecture, the vocabulary or the size, and added a small voice-detection
head to the encoder. It cuts long recordings at the pauses, into segments of up
to 30 s, without an external detector.

| Technical sheet | |
|---|---|
| **Developed by** | NVIDIA (Parakeet TDT 0.6B v3); post-training by Moondream |
| **Converted to GGUF by** | handy-computer, from `moondream/parakeet-ultra` at commit `73175eb`, checked against kestrel 0.9.1 (Photon's engine) |
| **Type** | automatic speech recognition (ASR): FastConformer with TDT transducer |
| **Input** | 16 kHz mono audio |
| **Output** | text with punctuation and capitalization, timestamps per token |
| **Languages** | 25 European languages, with automatic detection |
| **Parameters** | 0.6 billion |
| **Quantization** | Q8_0 (8 bits) |
| **License** | CC-BY 4.0 |

It does not translate and does not transcribe in real time (streaming).

### Sources

- Original model: [moondream/parakeet-ultra](https://huggingface.co/moondream/parakeet-ultra)
- Base model: [nvidia/parakeet-tdt-0.6b-v3](https://huggingface.co/nvidia/parakeet-tdt-0.6b-v3)
- Conversion: [handy-computer/parakeet-ultra-gguf](https://huggingface.co/handy-computer/parakeet-ultra-gguf/tree/{{origin_revision}}), revision `{{origin_revision_short}}`
- Moondream announcement: [Introducing Parakeet Redux and Ultra](https://moondream.ai/blog/introducing-parakeet-redux-and-ultra)
- Engine: [transcribe.cpp](https://github.com/handy-computer/transcribe.cpp)

## Uses

**Direct use:** dictation and transcription of audio and video on your computer,
with no internet, in the model's 25 languages, including on computers without a
graphics card; subtitles (`.srt` and `.vtt`).

**Out of scope:** languages outside the list; translation; live transcription
(streaming); high-stakes decisions without human review, where a transcription
error becomes an outcome error.

## Risks, biases and limitations

- **European Portuguese in training:** NVIDIA warns that Parakeet v3 was
  trained on European Portuguese, while most tests use Brazilian. Even so, this
  model had the lowest error in Brazilian Portuguese on surr's bench.
- **Spontaneous speech errs more:** 3.84% on FLEURS (read), 15 to 20% on MuPe and
  CORAA (conversation).
- **Uneven performance across languages:** on FLEURS, from 2% in Italian to 32%
  in Greek.

**Recommendations:** review the text before using it for anything important.

## Origin and license

- **License:** [CC-BY 4.0](LICENSE), that of `moondream/parakeet-ultra` and of
  `nvidia/parakeet-tdt-0.6b-v3`. It allows copying and redistributing with
  attribution, which is what this page does.
- **Credits:** Parakeet TDT 0.6B v3 by NVIDIA; post-training by Moondream;
  conversion and quantization by handy-computer ([`NOTICE`](NOTICE)); unchanged
  copy by the surr project.

## References

- Moondream, [Parakeet Ultra](https://huggingface.co/moondream/parakeet-ultra) and the [announcement](https://moondream.ai/blog/introducing-parakeet-redux-and-ultra).
- NVIDIA, [Parakeet TDT 0.6B v3 technical report](https://arxiv.org/abs/2509.14128).
- [Efficient Sequence Transduction by Jointly Predicting Tokens and Durations](https://arxiv.org/abs/2304.06795) (the TDT decoder).
- [Fast Conformer with Linearly Scalable Attention for Efficient Speech Recognition](https://arxiv.org/abs/2305.05084) (the encoder).

## About this copy

Maintained by the account [{{account}}](https://huggingface.co/{{account}}) for the
[surr](https://github.com/DanielFreitasDev/surr) project (GPL-3.0). The other surr
models are in the [surr collection]({{collection}}). Questions and problems:
[surr issues on GitHub](https://github.com/DanielFreitasDev/surr/issues) or the
**Community** tab of this page.
