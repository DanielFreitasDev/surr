---
license: cc-by-4.0
language:
{{languages}}
base_model: nvidia/parakeet-tdt-0.6b-v3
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
  <img src="{{badge}}" alt="Parakeet TDT 0.6B v3: NVIDIA's speech recognition, in GGUF, copied for surr" width="100%">
</p>

<p align="center">
  <a href="https://github.com/DanielFreitasDev/surr"><img alt="surr project on GitHub" src="https://img.shields.io/badge/project-surr-7c5cff?logo=github&logoColor=white"></a>
  <a href="https://huggingface.co/nvidia/parakeet-tdt-0.6b-v3"><img alt="Original model by NVIDIA" src="https://img.shields.io/badge/original-NVIDIA_Parakeet-555"></a>
  <a href="https://huggingface.co/{{repo}}/blob/main/LICENSE"><img alt="CC-BY 4.0 license" src="https://img.shields.io/badge/license-CC--BY_4.0-2ea44f"></a>
  <a href="https://github.com/handy-computer/transcribe.cpp"><img alt="GGUF format for transcribe.cpp" src="https://img.shields.io/badge/GGUF-transcribe.cpp-1fd1c1"></a>
  <a href="https://github.com/DanielFreitasDev/surr#-local-models"><img alt="Word error rate in Brazilian Portuguese: 13.64%" src="https://img.shields.io/badge/pt--BR_WER-13.64%25-b57cff"></a>
</p>

# Parakeet TDT 0.6B v3 in GGUF

NVIDIA's [Parakeet TDT 0.6B v3](https://huggingface.co/nvidia/parakeet-tdt-0.6b-v3),
converted to GGUF by [handy-computer](https://huggingface.co/handy-computer)
to run on [transcribe.cpp](https://github.com/handy-computer/transcribe.cpp), in the
**Local** mode of [surr](https://github.com/DanielFreitasDev/surr), the voice
dictation app for KDE Plasma. It transcribes 25 European languages, Portuguese among
them, on your own computer, with no internet, and is fast even without a graphics
card.

{{copy_notice}}

## Highlights

- **25 European languages**, with automatic language detection, punctuation and
  capitalization.
- **Light and fast:** 0.6 billion parameters, 740 MB in Q8_0; handy-computer
  measured 7.5 times real time on the CPU of a Ryzen 7 4750U.
- **13.64% error in Brazilian Portuguese**, averaged over three sets measured
  by surr.
- **Prefer the newer one?** Moondream's [Parakeet Ultra](https://huggingface.co/{{account}}/parakeet-ultra-gguf)
  is this same model post-trained: same size, lower error.

## Files

{{files}}

- `SHA256SUMS`: the checksum above, to verify with `sha256sum -c`.
- `LICENSE`: the CC-BY 4.0 license, copied from the origin.
- `NOTICE`: handy-computer's notice about the GGUF conversion.
- `ORIGIN.md`: the origin's page at the copied revision, unchanged, with NVIDIA's
  original model card.

## How to use

### In surr

{{in_surr}}

### In transcribe.cpp

These files are for [transcribe.cpp](https://github.com/handy-computer/transcribe.cpp).
NVIDIA's NeMo uses another format.

```bash
git clone https://github.com/handy-computer/transcribe.cpp
cd transcribe.cpp
# with a graphics card, add -DTRANSCRIBE_VULKAN=ON to the first cmake
cmake -B build && cmake --build build -j
# the engine reads 16 kHz mono WAV
ffmpeg -i input.mp3 -ar 16000 -ac 1 input.wav
build/bin/transcribe-cli -m parakeet-tdt-0.6b-v3-Q8_0.gguf input.wav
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
| **Parakeet TDT 0.6B v3, Q8_0 (this file)** | transcribe.cpp | 4.15% | 15.78% | 21.00% | **13.64%** |
| Parakeet Ultra, Q8_0 | transcribe.cpp | 3.84% | 15.43% | 19.59% | 12.95% |
| Whisper Large v3 Turbo, Q8_0 | whisper.cpp | 3.58% | 15.42% | 21.52% | 13.51% |
| Qwen3-ASR 1.7B, Q8_0 | transcribe.cpp | 4.09% | 17.32% | 19.50% | 13.64% |

### By NVIDIA and handy-computer

NVIDIA reports, with greedy decoding and no external language model
(WER without punctuation and capitalization): **4.76%** on FLEURS in Portuguese, 7.50% on MLS and
3.96% on CoVoST; averaged over the 25 languages, 11.97% on FLEURS.

handy-computer measured this Q8_0 through transcribe.cpp: 1.94% on LibriSpeech
test-clean, against 1.95% unquantized (NVIDIA reports 1.93%). In speed,
12.5 times real time on Vulkan and 7.5 times on the CPU of a Ryzen 7
4750U (higher is faster).

## Model details

### Description

Parakeet TDT 0.6B v3 extends v2, which was English only, to 25 European
languages. It is a FastConformer encoder with a TDT transducer decoder, which
predicts each token together with its duration. NVIDIA trained it with NeMo: it started
from a CTC model pretrained on the Granary dataset, ran 150 thousand steps on 128
A100 GPUs and fine-tuned for another 5 thousand steps with about 7,500 hours of
human-transcribed speech. The vocabulary has 8,192 tokens, shared by the 25 languages.

| Technical sheet | |
|---|---|
| **Developed by** | NVIDIA |
| **Converted to GGUF by** | handy-computer, from `nvidia/parakeet-tdt-0.6b-v3` at commit `6d590f7`, checked against NeMo |
| **Type** | automatic speech recognition (ASR): FastConformer with TDT transducer |
| **Input** | 16 kHz mono audio |
| **Output** | text with punctuation and capitalization, timestamps per token |
| **Languages** | 25 European languages, with automatic detection |
| **Parameters** | 0.6 billion |
| **Quantization** | Q8_0 (8 bits) |
| **License** | CC-BY 4.0 |

It does not translate and does not transcribe in real time (streaming).

### Sources

- Original model: [nvidia/parakeet-tdt-0.6b-v3](https://huggingface.co/nvidia/parakeet-tdt-0.6b-v3)
- Conversion: [handy-computer/parakeet-tdt-0.6b-v3-gguf](https://huggingface.co/handy-computer/parakeet-tdt-0.6b-v3-gguf/tree/{{origin_revision}}), revision `{{origin_revision_short}}`
- Technical report: [arXiv:2509.14128](https://arxiv.org/abs/2509.14128)
- Engine: [transcribe.cpp](https://github.com/handy-computer/transcribe.cpp)

## Uses

**Direct use:** dictation and transcription of audio and video on your computer,
with no internet, in the model's 25 languages, including without a graphics card;
subtitles (`.srt` and `.vtt`).

**Out of scope:** languages outside the list; translation; live transcription
(streaming); high-stakes decisions without human review, where a transcription
error becomes an outcome error.

## Risks, biases and limitations

- **European Portuguese in training:** NVIDIA warns that training used
  European Portuguese, while most tests use Brazilian; part of the
  difference in the Portuguese numbers comes from that.
- **Spontaneous speech errs more:** 4.15% on FLEURS (read), 15.8% on MuPe and 21% on
  CORAA (conversation).
- **Uneven performance across languages:** on FLEURS, from 3% in Italian to 24% in
  Slovenian, by NVIDIA's numbers.

**Recommendations:** review the text before using it for anything important. For
Portuguese, Parakeet Ultra errs less at the same cost.

## Origin and license

- **License:** [CC-BY 4.0](LICENSE), that of `nvidia/parakeet-tdt-0.6b-v3`. It
  allows copying and redistributing with attribution, which is what this page does.
- **Credits:** model by NVIDIA; conversion and quantization by handy-computer
  ([`NOTICE`](NOTICE)); unchanged copy by the surr project.

## References

- NVIDIA, [Parakeet TDT 0.6B v3 technical report](https://arxiv.org/abs/2509.14128).
- [Granary: Speech Recognition and Translation Dataset in 25 European Languages](https://arxiv.org/abs/2505.13404).
- [Efficient Sequence Transduction by Jointly Predicting Tokens and Durations](https://arxiv.org/abs/2304.06795) (the TDT decoder).
- [Fast Conformer with Linearly Scalable Attention for Efficient Speech Recognition](https://arxiv.org/abs/2305.05084) (the encoder).
- [NVIDIA NeMo](https://github.com/NVIDIA/NeMo).

## About this copy

Maintained by the account [{{account}}](https://huggingface.co/{{account}}) for the
[surr](https://github.com/DanielFreitasDev/surr) project (GPL-3.0). The other surr
models are in the [surr collection]({{collection}}). Questions and problems:
[surr issues on GitHub](https://github.com/DanielFreitasDev/surr/issues) or the
**Community** tab of this page.
