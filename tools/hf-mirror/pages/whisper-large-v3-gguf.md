---
license: apache-2.0
language:
{{idiomas}}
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

<p align="center">
  <img src="{{faixa}}" alt="Whisper Large v3: reconhecimento de fala da OpenAI, em GGUF, copiado para o surr" width="100%">
</p>

<p align="center">
  <a href="https://github.com/DanielFreitasDev/surr"><img alt="Projeto surr no GitHub" src="https://img.shields.io/badge/projeto-surr-7c5cff?logo=github&logoColor=white"></a>
  <a href="https://huggingface.co/openai/whisper-large-v3"><img alt="Modelo original da OpenAI" src="https://img.shields.io/badge/original-OpenAI_Whisper-555"></a>
  <a href="https://huggingface.co/{{repo}}/blob/main/LICENSE"><img alt="Licença Apache 2.0" src="https://img.shields.io/badge/licen%C3%A7a-Apache_2.0-2ea44f"></a>
  <a href="https://github.com/handy-computer/transcribe.cpp"><img alt="Formato GGUF para a transcribe.cpp" src="https://img.shields.io/badge/GGUF-transcribe.cpp-1fd1c1"></a>
  <a href="https://github.com/DanielFreitasDev/surr#-modelos-locais"><img alt="Erro em português do Brasil: 13,00%" src="https://img.shields.io/badge/erro_em_pt--BR-13%2C00%25-b57cff"></a>
</p>

# Whisper Large v3 em GGUF

A maior precisão do Whisper no modo **Local** do
[surr](https://github.com/DanielFreitasDev/surr), o ditado por voz para o KDE
Plasma: o [Whisper Large v3](https://huggingface.co/openai/whisper-large-v3) da
OpenAI, convertido para GGUF pela [handy-computer](https://huggingface.co/handy-computer)
para rodar na [transcribe.cpp](https://github.com/handy-computer/transcribe.cpp).
Transcreve fala em 100 idiomas e traduz fala de qualquer um deles para o inglês,
no próprio computador, sem internet.

{{aviso_copia}}

## Destaques

- **O Whisper mais preciso:** 13,00% de erro em português do Brasil na média de
  três conjuntos medidos pelo surr (o Turbo faz 13,51%).
- **Traduz:** fala em qualquer idioma suportado vira texto em inglês. O Turbo
  não faz isso.
- **Para placa de vídeo:** 1,55 bilhão de parâmetros, 1,67 GB em Q8_0. No
  processador, é mais lento que a fala.

## Arquivos

{{arquivos}}

- `SHA256SUMS`: a soma acima, para conferir com o `sha256sum -c`.
- `LICENSE`: a licença Apache 2.0, copiada da origem.
- `NOTICE`: o aviso da handy-computer sobre a conversão para GGUF.
- `ORIGEM.md`: a página da origem na revisão copiada, sem alteração, com o card
  original da OpenAI.

## Como usar

### No surr

{{no_surr}}

### Na transcribe.cpp

Estes arquivos são para a [transcribe.cpp](https://github.com/handy-computer/transcribe.cpp).
O whisper.cpp usa outro formato (os `ggml-*.bin`) e não os abre.

```bash
git clone https://github.com/handy-computer/transcribe.cpp
cd transcribe.cpp
# com placa de vídeo, acrescente -DTRANSCRIBE_VULKAN=ON ao primeiro cmake
cmake -B build && cmake --build build -j
# o motor lê WAV de 16 kHz, mono
ffmpeg -i entrada.mp3 -ar 16000 -ac 1 entrada.wav
build/bin/transcribe-cli -m whisper-large-v3-Q8_0.gguf entrada.wav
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
| **Whisper Large v3, sem quantizar** | whisper.cpp | 3,42% | 15,03% | 20,54% | **13,00%** |
| Whisper Large v3 Turbo, Q8_0 | whisper.cpp | 3,58% | 15,42% | 21,52% | 13,51% |
| Parakeet Ultra, Q8_0 | transcribe.cpp | 3,84% | 15,43% | 19,59% | 12,95% |
| Qwen3-ASR 1.7B, Q8_0 | transcribe.cpp | 4,09% | 17,32% | 19,50% | 13,64% |

O número do Large v3 é o do modelo sem quantizar, pelo whisper.cpp. O Q8_0
daqui não passou por essa bancada; na LibriSpeech, em inglês, a quantização de
8 bits muda o erro em 0,01 ponto (abaixo).

### Em inglês e velocidade

Medido pela handy-computer na LibriSpeech test-clean (2.620 frases), pela
transcribe.cpp: **1,82%** no Q8_0, contra 1,81% sem quantizar. A OpenAI informa
2,01% no mesmo conjunto. Em velocidade, a handy-computer mediu 2,1 vezes o tempo
real pelo Vulkan e 0,6 vez no processador de um Ryzen 7 4750U (mais é mais
rápido): sem placa de vídeo, transcrever leva mais que a própria fala.

## Detalhes do modelo

### Descrição

O Whisper é o reconhecedor de fala da OpenAI, apresentado no artigo
*Robust Speech Recognition via Large-Scale Weak Supervision* (Radford e outros,
2022). O Large v3 tem a arquitetura do Large e do Large v2, com duas diferenças:
128 faixas mel na entrada, em vez de 80, e um token de idioma para o cantonês.
Foi treinado com 1 milhão de horas de áudio com rótulo fraco e 4 milhões de
horas rotuladas pelo Large v2, e erra de 10% a 20% menos que o Large v2.

| Ficha técnica | |
|---|---|
| **Desenvolvido por** | OpenAI |
| **Convertido para GGUF por** | handy-computer, do `openai/whisper-large-v3` no commit `06f233f`, conferido contra o transformers |
| **Tipo** | reconhecimento automático de fala (ASR) e tradução de fala: transformer codificador-decodificador |
| **Entrada** | áudio de 16 kHz, mono; 128 faixas mel, janelas de 30 s |
| **Saída** | texto com pontuação e maiúsculas, marcas de tempo por trecho |
| **Idiomas** | 100, com detecção automática do idioma; tradução para o inglês |
| **Parâmetros** | 1,55 bilhão |
| **Quantização** | Q8_0 (8 bits) |
| **Licença** | Apache 2.0 |

### Fontes

- Modelo original: [openai/whisper-large-v3](https://huggingface.co/openai/whisper-large-v3)
- Conversão: [handy-computer/whisper-large-v3-gguf](https://huggingface.co/handy-computer/whisper-large-v3-gguf/tree/{{revisao_origem}}), revisão `{{revisao_origem_curta}}`
- Artigo: [arXiv:2212.04356](https://arxiv.org/abs/2212.04356)
- Motor: [transcribe.cpp](https://github.com/handy-computer/transcribe.cpp)

## Usos

**Uso direto:** transcrição de áudio e vídeo no computador, sem internet, quando
a precisão vale mais que a velocidade; tradução de fala para o inglês.

**Fora do escopo**, como diz a OpenAI: transcrever pessoas gravadas sem
consentimento; classificar pessoas ou inferir características delas; decisões
de alto risco sem revisão humana, em que um erro de transcrição vira um erro de
resultado.

## Riscos, vieses e limitações

Da página original da OpenAI, em resumo:

- **Alucinação:** treinado com dados ruidosos em grande escala, o modelo às
  vezes escreve palavras que ninguém disse, sobretudo em trechos curtos, em
  silêncio ou com ruído.
- **Desempenho desigual:** erra mais nos idiomas com pouco dado de treino e
  varia com sotaque, dialeto, gênero, idade e outros traços de quem fala.
- **Repetição:** a arquitetura de sequência para sequência pode repetir trechos.

**Recomendações:** revise o texto antes de usá-lo em algo importante. Para
ditar no dia a dia, o [Turbo](https://huggingface.co/{{conta}}/whisper-large-v3-turbo-gguf)
ou o [Parakeet Ultra](https://huggingface.co/{{conta}}/parakeet-ultra-gguf)
respondem bem mais rápido.

## Origem e licença

- **Licença:** [Apache 2.0](LICENSE), a do `openai/whisper-large-v3`.
- **Créditos:** modelo da OpenAI; conversão e quantização da handy-computer
  ([`NOTICE`](NOTICE)); cópia sem alteração pelo projeto surr.

## Citação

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

## Sobre esta cópia

Mantida pela conta [{{conta}}](https://huggingface.co/{{conta}}) para o projeto
[surr](https://github.com/DanielFreitasDev/surr) (GPL-3.0). Os outros modelos do
surr estão na [coleção do surr]({{colecao}}). Dúvidas e problemas:
[issues do surr no GitHub](https://github.com/DanielFreitasDev/surr/issues) ou a
aba **Community** desta página.
