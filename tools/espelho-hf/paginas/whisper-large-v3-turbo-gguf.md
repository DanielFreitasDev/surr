---
license: mit
language:
{{idiomas}}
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

<p align="center">
  <img src="{{faixa}}" alt="Whisper Large v3 Turbo: reconhecimento de fala da OpenAI, em GGUF, copiado para o surr" width="100%">
</p>

<p align="center">
  <a href="https://github.com/DanielFreitasDev/surr"><img alt="Projeto surr no GitHub" src="https://img.shields.io/badge/projeto-surr-7c5cff?logo=github&logoColor=white"></a>
  <a href="https://huggingface.co/openai/whisper-large-v3-turbo"><img alt="Modelo original da OpenAI" src="https://img.shields.io/badge/original-OpenAI_Whisper-555"></a>
  <a href="https://huggingface.co/{{repo}}/blob/main/LICENSE"><img alt="Licença MIT" src="https://img.shields.io/badge/licen%C3%A7a-MIT-2ea44f"></a>
  <a href="https://github.com/handy-computer/transcribe.cpp"><img alt="Formato GGUF para a transcribe.cpp" src="https://img.shields.io/badge/GGUF-transcribe.cpp-1fd1c1"></a>
  <a href="https://github.com/DanielFreitasDev/surr#-modelos-locais"><img alt="Erro em português do Brasil: 13,51%" src="https://img.shields.io/badge/erro_em_pt--BR-13%2C51%25-b57cff"></a>
</p>

# Whisper Large v3 Turbo em GGUF

O modelo padrão do modo **Local** do [surr](https://github.com/DanielFreitasDev/surr),
o ditado por voz para o KDE Plasma: o
[Whisper Large v3 Turbo](https://huggingface.co/openai/whisper-large-v3-turbo) da
OpenAI, convertido para GGUF pela [handy-computer](https://huggingface.co/handy-computer)
para rodar na [transcribe.cpp](https://github.com/handy-computer/transcribe.cpp).
Transcreve fala em 100 idiomas no próprio computador, sem internet, e é um dos
melhores em português do Brasil.

{{aviso_copia}}

## Destaques

- **Quase a qualidade do Large v3, bem mais rápido:** o mesmo codificador, com o
  decodificador reduzido de 32 para 4 camadas (809 milhões de parâmetros, contra
  1,55 bilhão).
- **13,51% de erro em português do Brasil**, na média de três conjuntos de fala
  medidos pelo surr. O Large v3 completo faz 13,00%.
- **Rápido na placa de vídeo:** 341 ms para transcrever 10 s de fala numa RTX 3060.
- **Dois tamanhos:** Q8_0 (886 MB) e Q5_K_M (620 MB), com praticamente o mesmo erro.

## Arquivos

{{arquivos}}

- `SHA256SUMS`: as somas acima, para conferir com o `sha256sum -c`.
- `LICENSE`: a licença MIT da OpenAI, copiada da origem.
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
build/bin/transcribe-cli -m whisper-large-v3-turbo-Q8_0.gguf entrada.wav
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
| **Whisper Large v3 Turbo, Q8_0** | whisper.cpp | 3,58% | 15,42% | 21,52% | **13,51%** |
| **Whisper Large v3 Turbo, Q5_K** | whisper.cpp | 3,62% | 15,46% | 21,50% | **13,53%** |
| Whisper Large v3 Turbo, sem quantizar | whisper.cpp | 3,56% | 15,25% | 21,58% | 13,46% |
| Whisper Large v3, sem quantizar | whisper.cpp | 3,42% | 15,03% | 20,54% | 13,00% |
| Parakeet Ultra, Q8_0 | transcribe.cpp | 3,84% | 15,43% | 19,59% | 12,95% |

Os números do Turbo vêm do whisper.cpp, com o mesmo modelo nas mesmas
quantizações, no formato dele. Com este GGUF, pela transcribe.cpp, os 200
primeiros trechos do FLEURS deram 3,30%, contra 3,03% do whisper.cpp com busca em
feixe de 5. A diferença vem da busca gulosa da transcribe.cpp.

### Velocidade

Medida pelo surr, com o Q8_0 já carregado:

| Máquina | Carregar | 10 s de fala | 5 min de fala |
|---|---:|---:|---:|
| RTX 3060 12 GB (Vulkan) | 0,7 a 1,2 s | 0,34 s | 6,9 s |
| Ryzen 5 4600G, só o processador (6 núcleos) | 0,06 s | 10,3 s | - |

Sem placa de vídeo, prefira o [Parakeet Ultra](https://huggingface.co/{{conta}}/parakeet-ultra-gguf):
15 vezes mais rápido no processador, com erro igual ou menor em português.

### Em inglês

Medido pela handy-computer na LibriSpeech test-clean (2.620 frases), pela
transcribe.cpp: **2,00%** no Q8_0 e no Q5_K_M. A OpenAI informa 2,10% no mesmo
conjunto. Em velocidade, a handy-computer mediu 3,4 vezes o tempo real pelo Vulkan
e 0,8 vez no processador de um Ryzen 7 4750U (mais é mais rápido).

## Detalhes do modelo

### Descrição

O Whisper é o reconhecedor de fala da OpenAI, apresentado no artigo
*Robust Speech Recognition via Large-Scale Weak Supervision* (Radford e outros,
2022) e treinado com mais de 5 milhões de horas de áudio rotulado. O Large v3
Turbo é o Large v3 podado e ajustado de novo: o mesmo codificador, com o
decodificador reduzido de 32 para 4 camadas. Fica muito mais rápido, com uma
perda pequena de qualidade.

| Ficha técnica | |
|---|---|
| **Desenvolvido por** | OpenAI |
| **Convertido para GGUF por** | handy-computer, do `openai/whisper-large-v3-turbo` no commit `41f01f3`, conferido contra o transformers |
| **Tipo** | reconhecimento automático de fala (ASR): transformer codificador-decodificador |
| **Entrada** | áudio de 16 kHz, mono; 128 faixas mel, janelas de 30 s |
| **Saída** | texto com pontuação e maiúsculas, marcas de tempo por trecho |
| **Idiomas** | 100, com detecção automática do idioma |
| **Parâmetros** | 809 milhões |
| **Quantização** | Q8_0 (8 bits) e Q5_K_M (5 bits) |
| **Licença** | MIT |

O Turbo não traduz: foi ajustado só com transcrição. Para traduzir fala para o
inglês, use o [Whisper Large v3](https://huggingface.co/{{conta}}/whisper-large-v3-gguf).

### Fontes

- Modelo original: [openai/whisper-large-v3-turbo](https://huggingface.co/openai/whisper-large-v3-turbo)
- Conversão: [handy-computer/whisper-large-v3-turbo-gguf](https://huggingface.co/handy-computer/whisper-large-v3-turbo-gguf/tree/{{revisao_origem}}), revisão `{{revisao_origem_curta}}`
- Artigo: [arXiv:2212.04356](https://arxiv.org/abs/2212.04356)
- Por que o Turbo: [discussão da OpenAI](https://github.com/openai/whisper/discussions/2363)
- Motor: [transcribe.cpp](https://github.com/handy-computer/transcribe.cpp)

## Usos

**Uso direto:** ditado e transcrição de áudio e vídeo no computador, sem
internet: mensagens, documentos, atas, legendas (`.srt` e `.vtt`).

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

**Recomendações:** revise o texto antes de usá-lo em algo importante. Sem placa
de vídeo, use o Parakeet Ultra.

## Origem e licença

- **Licença:** [MIT](LICENSE), a do `openai/whisper-large-v3-turbo`. Na revisão
  copiada, a página da origem dizia Apache 2.0; a handy-computer corrigiu para
  MIT em 16/10/2026.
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
surr estão na [coleção do surr]({{colecao}}). Dúvidas e
problemas: [issues do surr no GitHub](https://github.com/DanielFreitasDev/surr/issues)
ou a aba **Community** desta página.
