---
license: cc-by-4.0
language:
{{idiomas}}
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

<p align="center">
  <img src="{{faixa}}" alt="Parakeet TDT 0.6B v3: reconhecimento de fala da NVIDIA, em GGUF, copiado para o surr" width="100%">
</p>

<p align="center">
  <a href="https://github.com/DanielFreitasDev/surr"><img alt="Projeto surr no GitHub" src="https://img.shields.io/badge/projeto-surr-7c5cff?logo=github&logoColor=white"></a>
  <a href="https://huggingface.co/nvidia/parakeet-tdt-0.6b-v3"><img alt="Modelo original da NVIDIA" src="https://img.shields.io/badge/original-NVIDIA_Parakeet-555"></a>
  <a href="https://huggingface.co/{{repo}}/blob/main/LICENSE"><img alt="Licença CC-BY 4.0" src="https://img.shields.io/badge/licen%C3%A7a-CC--BY_4.0-2ea44f"></a>
  <a href="https://github.com/handy-computer/transcribe.cpp"><img alt="Formato GGUF para a transcribe.cpp" src="https://img.shields.io/badge/GGUF-transcribe.cpp-1fd1c1"></a>
  <a href="https://github.com/DanielFreitasDev/surr#-modelos-locais"><img alt="Erro em português do Brasil: 13,64%" src="https://img.shields.io/badge/erro_em_pt--BR-13%2C64%25-b57cff"></a>
</p>

# Parakeet TDT 0.6B v3 em GGUF

O [Parakeet TDT 0.6B v3](https://huggingface.co/nvidia/parakeet-tdt-0.6b-v3) da
NVIDIA, convertido para GGUF pela [handy-computer](https://huggingface.co/handy-computer)
para rodar na [transcribe.cpp](https://github.com/handy-computer/transcribe.cpp), no
modo **Local** do [surr](https://github.com/DanielFreitasDev/surr), o ditado por voz
para o KDE Plasma. Transcreve 25 idiomas europeus, português entre eles, no
próprio computador, sem internet, e é rápido mesmo sem placa de vídeo.

{{aviso_copia}}

## Destaques

- **25 idiomas europeus**, com detecção automática do idioma, pontuação e
  maiúsculas.
- **Leve e rápido:** 0,6 bilhão de parâmetros, 740 MB em Q8_0; a handy-computer
  mediu 7,5 vezes o tempo real no processador de um Ryzen 7 4750U.
- **13,64% de erro em português do Brasil** na média de três conjuntos medidos
  pelo surr.
- **Prefere o mais novo?** O [Parakeet Ultra](https://huggingface.co/{{conta}}/parakeet-ultra-gguf),
  da Moondream, é este mesmo modelo pós-treinado: mesmo tamanho, erro menor.

## Arquivos

{{arquivos}}

- `SHA256SUMS`: a soma acima, para conferir com o `sha256sum -c`.
- `LICENSE`: a licença CC-BY 4.0, copiada da origem.
- `NOTICE`: o aviso da handy-computer sobre a conversão para GGUF.
- `ORIGEM.md`: a página da origem na revisão copiada, sem alteração, com o card
  original da NVIDIA.

## Como usar

### No surr

{{no_surr}}

### Na transcribe.cpp

Estes arquivos são para a [transcribe.cpp](https://github.com/handy-computer/transcribe.cpp).
O NeMo, da NVIDIA, usa outro formato.

```bash
git clone https://github.com/handy-computer/transcribe.cpp
cd transcribe.cpp
# com placa de vídeo, acrescente -DTRANSCRIBE_VULKAN=ON ao primeiro cmake
cmake -B build && cmake --build build -j
# o motor lê WAV de 16 kHz, mono
ffmpeg -i entrada.mp3 -ar 16000 -ac 1 entrada.wav
build/bin/transcribe-cli -m parakeet-tdt-0.6b-v3-Q8_0.gguf entrada.wav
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
| **Parakeet TDT 0.6B v3, Q8_0 (este arquivo)** | transcribe.cpp | 4,15% | 15,78% | 21,00% | **13,64%** |
| Parakeet Ultra, Q8_0 | transcribe.cpp | 3,84% | 15,43% | 19,59% | 12,95% |
| Whisper Large v3 Turbo, Q8_0 | whisper.cpp | 3,58% | 15,42% | 21,52% | 13,51% |
| Qwen3-ASR 1.7B, Q8_0 | transcribe.cpp | 4,09% | 17,32% | 19,50% | 13,64% |

### Pela NVIDIA e pela handy-computer

A NVIDIA informa, com decodificação gulosa e sem modelo de linguagem externo
(WER sem pontuação e maiúsculas): **4,76%** no FLEURS em português, 7,50% no MLS e
3,96% no CoVoST; na média dos 25 idiomas, 11,97% no FLEURS.

A handy-computer mediu este Q8_0 pela transcribe.cpp: 1,94% na LibriSpeech
test-clean, contra 1,95% sem quantizar (a NVIDIA informa 1,93%). Em velocidade,
12,5 vezes o tempo real pelo Vulkan e 7,5 vezes no processador de um Ryzen 7
4750U (mais é mais rápido).

## Detalhes do modelo

### Descrição

O Parakeet TDT 0.6B v3 estende o v2, que era só de inglês, a 25 idiomas
europeus. É um codificador FastConformer com um decodificador transdutor TDT, que
prevê cada token junto com a sua duração. A NVIDIA o treinou com o NeMo: começou
de um modelo CTC pré-treinado no conjunto Granary, fez 150 mil passos em 128
placas A100 e ajustou por mais 5 mil passos com cerca de 7.500 horas de fala
transcrita por pessoas. O vocabulário tem 8.192 tokens, comuns aos 25 idiomas.

| Ficha técnica | |
|---|---|
| **Desenvolvido por** | NVIDIA |
| **Convertido para GGUF por** | handy-computer, do `nvidia/parakeet-tdt-0.6b-v3` no commit `6d590f7`, conferido contra o NeMo |
| **Tipo** | reconhecimento automático de fala (ASR): FastConformer com transdutor TDT |
| **Entrada** | áudio de 16 kHz, mono |
| **Saída** | texto com pontuação e maiúsculas, marcas de tempo por token |
| **Idiomas** | 25 idiomas europeus, com detecção automática |
| **Parâmetros** | 0,6 bilhão |
| **Quantização** | Q8_0 (8 bits) |
| **Licença** | CC-BY 4.0 |

Não traduz e não transcreve em tempo real (streaming).

### Fontes

- Modelo original: [nvidia/parakeet-tdt-0.6b-v3](https://huggingface.co/nvidia/parakeet-tdt-0.6b-v3)
- Conversão: [handy-computer/parakeet-tdt-0.6b-v3-gguf](https://huggingface.co/handy-computer/parakeet-tdt-0.6b-v3-gguf/tree/{{revisao_origem}}), revisão `{{revisao_origem_curta}}`
- Relatório técnico: [arXiv:2509.14128](https://arxiv.org/abs/2509.14128)
- Motor: [transcribe.cpp](https://github.com/handy-computer/transcribe.cpp)

## Usos

**Uso direto:** ditado e transcrição de áudio e vídeo no computador, sem
internet, nos 25 idiomas do modelo, inclusive sem placa de vídeo; legendas
(`.srt` e `.vtt`).

**Fora do escopo:** idiomas fora da lista; tradução; transcrição ao vivo
(streaming); decisões de alto risco sem revisão humana, em que um erro de
transcrição vira um erro de resultado.

## Riscos, vieses e limitações

- **Português de Portugal no treino:** a NVIDIA avisa que o treino usou
  português europeu, enquanto a maioria dos testes usa o do Brasil; parte da
  diferença nos números em português vem daí.
- **Fala espontânea erra mais:** 4,15% no FLEURS (lido), 15,8% no MuPe e 21% no
  CORAA (conversa).
- **Desempenho desigual entre idiomas:** no FLEURS, de 3% no italiano a 24% no
  esloveno, pelos números da NVIDIA.

**Recomendações:** revise o texto antes de usá-lo em algo importante. Para
português, o Parakeet Ultra erra menos com o mesmo custo.

## Origem e licença

- **Licença:** [CC-BY 4.0](LICENSE), a do `nvidia/parakeet-tdt-0.6b-v3`. Ela
  permite copiar e redistribuir com atribuição, que é o que esta página faz.
- **Créditos:** modelo da NVIDIA; conversão e quantização da handy-computer
  ([`NOTICE`](NOTICE)); cópia sem alteração pelo projeto surr.

## Referências

- NVIDIA, [relatório técnico do Parakeet TDT 0.6B v3](https://arxiv.org/abs/2509.14128).
- [Granary: Speech Recognition and Translation Dataset in 25 European Languages](https://arxiv.org/abs/2505.13404).
- [Efficient Sequence Transduction by Jointly Predicting Tokens and Durations](https://arxiv.org/abs/2304.06795) (o decodificador TDT).
- [Fast Conformer with Linearly Scalable Attention for Efficient Speech Recognition](https://arxiv.org/abs/2305.05084) (o codificador).
- [NVIDIA NeMo](https://github.com/NVIDIA/NeMo).

## Sobre esta cópia

Mantida pela conta [{{conta}}](https://huggingface.co/{{conta}}) para o projeto
[surr](https://github.com/DanielFreitasDev/surr) (GPL-3.0). Os outros modelos do
surr estão na [coleção do surr]({{colecao}}). Dúvidas e problemas:
[issues do surr no GitHub](https://github.com/DanielFreitasDev/surr/issues) ou a
aba **Community** desta página.
