---
license: apache-2.0
language:
{{idiomas}}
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

<p align="center">
  <img src="{{faixa}}" alt="Qwen3-ASR 1.7B: reconhecimento de fala da Alibaba (Qwen), em GGUF, copiado para o surr" width="100%">
</p>

<p align="center">
  <a href="https://github.com/DanielFreitasDev/surr"><img alt="Projeto surr no GitHub" src="https://img.shields.io/badge/projeto-surr-7c5cff?logo=github&logoColor=white"></a>
  <a href="https://huggingface.co/Qwen/Qwen3-ASR-1.7B"><img alt="Modelo original da Qwen" src="https://img.shields.io/badge/original-Qwen3--ASR-555"></a>
  <a href="https://huggingface.co/{{repo}}/blob/main/LICENSE"><img alt="Licença Apache 2.0" src="https://img.shields.io/badge/licen%C3%A7a-Apache_2.0-2ea44f"></a>
  <a href="https://github.com/handy-computer/transcribe.cpp"><img alt="Formato GGUF para a transcribe.cpp" src="https://img.shields.io/badge/GGUF-transcribe.cpp-1fd1c1"></a>
  <a href="https://github.com/DanielFreitasDev/surr#-modelos-locais"><img alt="Erro em português do Brasil: 13,64%" src="https://img.shields.io/badge/erro_em_pt--BR-13%2C64%25-b57cff"></a>
</p>

# Qwen3-ASR 1.7B em GGUF

O [Qwen3-ASR 1.7B](https://huggingface.co/Qwen/Qwen3-ASR-1.7B), da equipe Qwen da
Alibaba, convertido para GGUF pela [handy-computer](https://huggingface.co/handy-computer)
para rodar na [transcribe.cpp](https://github.com/handy-computer/transcribe.cpp), no
modo **Local** do [surr](https://github.com/DanielFreitasDev/surr), o ditado por voz
para o KDE Plasma. Um modelo de áudio com um LLM por dentro: transcreve 30
idiomas e 22 dialetos chineses no próprio computador, sem internet.

{{aviso_copia}}

## Destaques

- **Outro jeito de ouvir:** um codificador de áudio alimenta um LLM Qwen3, em vez
  do codificador-decodificador do Whisper ou do transdutor do Parakeet.
- **Fala espontânea:** 19,50% de erro no CORAA (conversa em português do Brasil),
  o menor da bancada do surr nesse conjunto.
- **30 idiomas e 22 dialetos chineses**, com detecção automática do idioma.
- **Pesado:** 2,19 GB em Q8_0. No surr, é a reserva, para quem tem placa de vídeo.

## Arquivos

{{arquivos}}

- `SHA256SUMS`: a soma acima, para conferir com o `sha256sum -c`.
- `LICENSE`: a licença Apache 2.0, copiada da origem.
- `NOTICE`: o aviso da handy-computer sobre a conversão para GGUF.
- `ORIGEM.md`: a página da origem na revisão copiada, sem alteração, com o card
  original da Qwen.

## Como usar

### No surr

{{no_surr}}

### Na transcribe.cpp

Estes arquivos são para a [transcribe.cpp](https://github.com/handy-computer/transcribe.cpp).
O pacote `qwen-asr` e o vLLM usam os pesos originais.

```bash
git clone https://github.com/handy-computer/transcribe.cpp
cd transcribe.cpp
# com placa de vídeo, acrescente -DTRANSCRIBE_VULKAN=ON ao primeiro cmake
cmake -B build && cmake --build build -j
# o motor lê WAV de 16 kHz, mono
ffmpeg -i entrada.mp3 -ar 16000 -ac 1 entrada.wav
build/bin/transcribe-cli -m Qwen3-ASR-1.7B-Q8_0.gguf entrada.wav
```

### Baixar

{{baixar}}

## Desempenho

### Em português do Brasil

Erro de palavras (WER: quanto menor, melhor), medido pelo surr em 30/11/2026 numa
RTX 3060, em três conjuntos de fala em português do Brasil: FLEURS (919 frases
lidas), MuPe e CORAA (1.500 trechos de fala espontânea cada).

| Modelo | Motor | FLEURS | MuPe | CORAA | Média |
|---|---|---:|---:|---:|---:|
| **Qwen3-ASR 1.7B, Q8_0 (este arquivo)** | transcribe.cpp | 4,09% | 17,32% | **19,50%** | **13,64%** |
| Parakeet Ultra, Q8_0 | transcribe.cpp | 3,84% | 15,43% | 19,59% | 12,95% |
| Whisper Large v3, sem quantizar | whisper.cpp | 3,42% | 15,03% | 20,54% | 13,00% |
| Whisper Large v3 Turbo, Q8_0 | whisper.cpp | 3,58% | 15,42% | 21,52% | 13,51% |

### Em inglês e velocidade

Medido pela handy-computer na LibriSpeech test-clean (2.620 frases), pela
transcribe.cpp: **1,61%** no Q8_0, contra 1,62% em BF16. Em velocidade, 3,8 vezes
o tempo real pelo Vulkan e 2 vezes no processador de um Ryzen 7 4750U (mais é
mais rápido).

## Detalhes do modelo

### Descrição

A família Qwen3-ASR (1.7B e 0.6B) nasce do Qwen3-Omni e reconhece idioma e fala
em 30 idiomas e 22 dialetos chineses. A Qwen informa que o 1.7B alcança o estado
da arte entre os modelos abertos de reconhecimento de fala e compete com as
melhores APIs comerciais. Por dentro, um codificador de áudio bidirecional
alimenta um LLM causal Qwen3 com tokens de áudio.

| Ficha técnica | |
|---|---|
| **Desenvolvido por** | Equipe Qwen, Alibaba |
| **Convertido para GGUF por** | handy-computer, do `Qwen/Qwen3-ASR-1.7B` no commit `7278e1e`, conferido contra o `qwen_asr` 0.0.6 |
| **Tipo** | reconhecimento automático de fala (ASR): codificador de áudio e LLM Qwen3 |
| **Entrada** | áudio de 16 kHz, mono |
| **Saída** | texto no idioma da fala |
| **Idiomas** | 30, e 22 dialetos chineses, com detecção automática |
| **Parâmetros** | 1,7 bilhão no LLM, 2 bilhões com o codificador |
| **Quantização** | Q8_0 (8 bits) |
| **Licença** | Apache 2.0 |

Pela transcribe.cpp, ainda não aceita indicar o idioma, não dá marcas de tempo e
não transcreve em tempo real (streaming).

### Fontes

- Modelo original: [Qwen/Qwen3-ASR-1.7B](https://huggingface.co/Qwen/Qwen3-ASR-1.7B)
- Conversão: [handy-computer/Qwen3-ASR-1.7B-gguf](https://huggingface.co/handy-computer/Qwen3-ASR-1.7B-gguf/tree/{{revisao_origem}}), revisão `{{revisao_origem_curta}}`
- Relatório técnico: [arXiv:2601.21337](https://arxiv.org/abs/2601.21337)
- Motor: [transcribe.cpp](https://github.com/handy-computer/transcribe.cpp)

## Usos

**Uso direto:** transcrição de áudio e vídeo no computador, sem internet, com
placa de vídeo; fala espontânea, em que teve o menor erro da bancada do surr
(CORAA); idiomas que os outros modelos do catálogo não cobrem, como o chinês e
os seus dialetos.

**Fora do escopo:** computadores sem placa de vídeo, para ditar (fica lento);
tradução; decisões de alto risco sem revisão humana, em que um erro de
transcrição vira um erro de resultado.

## Riscos, vieses e limitações

- **Erra mais na fala lida e no MuPe:** 4,09% no FLEURS e 17,32% no MuPe,
  contra 3,84% e 15,43% do Parakeet Ultra.
- **Sem marcas de tempo pela transcribe.cpp,** que ainda não as calcula para este
  modelo.
- **Desempenho desigual entre idiomas e sotaques**, como em todo reconhecedor de
  fala.

**Recomendações:** revise o texto antes de usá-lo em algo importante. Para
ditar em português, o Parakeet Ultra ou o Whisper Turbo respondem mais rápido.

## Origem e licença

- **Licença:** [Apache 2.0](LICENSE), a do `Qwen/Qwen3-ASR-1.7B`.
- **Créditos:** modelo da equipe Qwen (Alibaba); conversão e quantização da
  handy-computer ([`NOTICE`](NOTICE)); cópia sem alteração pelo projeto surr.

## Citação

```bibtex
@article{Qwen3-ASR,
  title={Qwen3-ASR Technical Report},
  author={Xian Shi, Xiong Wang, Zhifang Guo, Yongqi Wang, Pei Zhang, Xinyu Zhang, Zishan Guo, Hongkun Hao, Yu Xi, Baosong Yang, Jin Xu, Jingren Zhou, Junyang Lin},
  journal={arXiv preprint arXiv:2601.21337},
  year={2026}
}
```

## Sobre esta cópia

Mantida pela conta [{{conta}}](https://huggingface.co/{{conta}}) para o projeto
[surr](https://github.com/DanielFreitasDev/surr) (GPL-3.0). Os outros modelos do
surr estão na [coleção do surr]({{colecao}}). Dúvidas e problemas:
[issues do surr no GitHub](https://github.com/DanielFreitasDev/surr/issues) ou a
aba **Community** desta página.
