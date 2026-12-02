---
license: cc-by-4.0
language:
{{idiomas}}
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

<p align="center">
  <img src="{{faixa}}" alt="Parakeet Ultra: o Parakeet v3 da NVIDIA pós-treinado pela Moondream, em GGUF, copiado para o surr" width="100%">
</p>

<p align="center">
  <a href="https://github.com/DanielFreitasDev/surr"><img alt="Projeto surr no GitHub" src="https://img.shields.io/badge/projeto-surr-7c5cff?logo=github&logoColor=white"></a>
  <a href="https://huggingface.co/moondream/parakeet-ultra"><img alt="Modelo original da Moondream" src="https://img.shields.io/badge/original-Moondream_Parakeet_Ultra-555"></a>
  <a href="https://huggingface.co/{{repo}}/blob/main/LICENSE"><img alt="Licença CC-BY 4.0" src="https://img.shields.io/badge/licen%C3%A7a-CC--BY_4.0-2ea44f"></a>
  <a href="https://github.com/handy-computer/transcribe.cpp"><img alt="Formato GGUF para a transcribe.cpp" src="https://img.shields.io/badge/GGUF-transcribe.cpp-1fd1c1"></a>
  <a href="https://github.com/DanielFreitasDev/surr#-modelos-locais"><img alt="Erro em português do Brasil: 12,95%" src="https://img.shields.io/badge/erro_em_pt--BR-12%2C95%25-b57cff"></a>
</p>

# Parakeet Ultra em GGUF

O modelo recomendado do [surr](https://github.com/DanielFreitasDev/surr) para quem
não tem placa de vídeo: o [Parakeet Ultra](https://huggingface.co/moondream/parakeet-ultra)
da Moondream, uma versão pós-treinada do Parakeet TDT 0.6B v3 da NVIDIA,
convertida para GGUF pela [handy-computer](https://huggingface.co/handy-computer)
para rodar na [transcribe.cpp](https://github.com/handy-computer/transcribe.cpp).
Transcreve 25 idiomas europeus, português entre eles, no próprio computador, sem
internet.

{{aviso_copia}}

## Destaques

- **O menor erro em português do Brasil do catálogo do surr:** 12,95% na média de
  três conjuntos, à frente do Whisper Large v3 (13,00%) e do Turbo (13,51%).
- **Rápido até sem placa de vídeo:** 0,66 s para 10 s de fala só no processador,
  15 vezes mais rápido que o Whisper Turbo; 0,13 s numa RTX 3060.
- **Melhor que o Parakeet v3 original** em todos os grupos que a Moondream mediu:
  no FLEURS em português, 3,96% contra 4,65%.
- **Áudio longo:** uma pequena cabeça de detecção de voz corta gravações longas
  nas pausas, em trechos de até 30 s.

## Arquivos

{{arquivos}}

- `SHA256SUMS`: a soma acima, para conferir com o `sha256sum -c`.
- `LICENSE`: a licença CC-BY 4.0, copiada da origem.
- `NOTICE`: o aviso da handy-computer sobre a conversão para GGUF.
- `ORIGEM.md`: a página da origem na revisão copiada, sem alteração, com o card
  original da Moondream.

## Como usar

### No surr

{{no_surr}}

### Na transcribe.cpp

Estes arquivos são para a [transcribe.cpp](https://github.com/handy-computer/transcribe.cpp).
O NeMo e o Photon usam outros formatos.

```bash
git clone https://github.com/handy-computer/transcribe.cpp
cd transcribe.cpp
# com placa de vídeo, acrescente -DTRANSCRIBE_VULKAN=ON ao primeiro cmake
cmake -B build && cmake --build build -j
# o motor lê WAV de 16 kHz, mono
ffmpeg -i entrada.mp3 -ar 16000 -ac 1 entrada.wav
build/bin/transcribe-cli -m parakeet-ultra-Q8_0.gguf entrada.wav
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
| **Parakeet Ultra, Q8_0 (este arquivo)** | transcribe.cpp | 3,84% | 15,43% | 19,59% | **12,95%** |
| Whisper Large v3, sem quantizar | whisper.cpp | 3,42% | 15,03% | 20,54% | 13,00% |
| Whisper Large v3 Turbo, Q8_0 | whisper.cpp | 3,58% | 15,42% | 21,52% | 13,51% |
| Parakeet TDT 0.6B v3, Q8_0 | transcribe.cpp | 4,15% | 15,78% | 21,00% | 13,64% |

Pelo `surr-engine`, o motor do surr, os 200 primeiros trechos do FLEURS deram
3,18% com este arquivo no Vulkan, contra 3,15% da bancada pela CUDA.

### Velocidade

Medida pelo surr com este arquivo:

| Máquina | Carregar | 10 s de fala | 5 min de fala |
|---|---:|---:|---:|
| RTX 3060 12 GB (Vulkan) | 0,5 a 0,6 s | 0,13 s | 5,2 s |
| Ryzen 5 4600G, só o processador (6 núcleos) | 0,35 s | 0,66 s | 27,7 s |

### Pela Moondream e pela handy-computer

A Moondream comparou o Ultra com o Parakeet v3 original, na mesma pontuação
(WER, %):

| Conjunto | Parakeet TDT 0.6B v3 | Parakeet Ultra |
|---|---:|---:|
| Open ASR Leaderboard, 7 conjuntos em inglês | 6,26 | **5,80** |
| FLEURS, 25 idiomas | 11,62 | **9,55** |
| FLEURS, português | 4,65 | **3,96** |
| Fala de negócios (estilo AA-WER) | 6,15 | **5,79** |
| Ruído de fundo, 9 condições do MUSAN | 6,72 | **5,82** |
| TED-LIUM, palestras inteiras | 2,71 | **1,94** |

A handy-computer mediu este Q8_0 pela transcribe.cpp: 1,80% na LibriSpeech
test-clean e 4,16% no FLEURS em português, com o pontuador dela (que dá números
um pouco maiores que os da Moondream). Em velocidade, 23 vezes o tempo real pelo
Vulkan e 13 vezes no processador de um Ryzen 7 4750U.

## Detalhes do modelo

### Descrição

O Parakeet TDT 0.6B v3 é o reconhecedor de fala multilíngue da NVIDIA: um
codificador FastConformer com um decodificador transdutor TDT, que prevê cada
token junto com a sua duração. A Moondream pós-treinou esse modelo sem mudar a
arquitetura, o vocabulário nem o tamanho, e acrescentou uma pequena cabeça de
detecção de voz no codificador. Ela corta gravações longas nas pausas, em
trechos de até 30 s, sem um detector externo.

| Ficha técnica | |
|---|---|
| **Desenvolvido por** | NVIDIA (Parakeet TDT 0.6B v3); pós-treino da Moondream |
| **Convertido para GGUF por** | handy-computer, do `moondream/parakeet-ultra` no commit `73175eb`, conferido contra o kestrel 0.9.1 (o motor do Photon) |
| **Tipo** | reconhecimento automático de fala (ASR): FastConformer com transdutor TDT |
| **Entrada** | áudio de 16 kHz, mono |
| **Saída** | texto com pontuação e maiúsculas, marcas de tempo por token |
| **Idiomas** | 25 idiomas europeus, com detecção automática |
| **Parâmetros** | 0,6 bilhão |
| **Quantização** | Q8_0 (8 bits) |
| **Licença** | CC-BY 4.0 |

Não traduz e não transcreve em tempo real (streaming).

### Fontes

- Modelo original: [moondream/parakeet-ultra](https://huggingface.co/moondream/parakeet-ultra)
- Modelo de base: [nvidia/parakeet-tdt-0.6b-v3](https://huggingface.co/nvidia/parakeet-tdt-0.6b-v3)
- Conversão: [handy-computer/parakeet-ultra-gguf](https://huggingface.co/handy-computer/parakeet-ultra-gguf/tree/{{revisao_origem}}), revisão `{{revisao_origem_curta}}`
- Anúncio da Moondream: [Introducing Parakeet Redux and Ultra](https://moondream.ai/blog/introducing-parakeet-redux-and-ultra)
- Motor: [transcribe.cpp](https://github.com/handy-computer/transcribe.cpp)

## Usos

**Uso direto:** ditado e transcrição de áudio e vídeo no computador, sem
internet, nos 25 idiomas do modelo, inclusive em computadores sem placa de
vídeo; legendas (`.srt` e `.vtt`).

**Fora do escopo:** idiomas fora da lista; tradução; transcrição ao vivo
(streaming); decisões de alto risco sem revisão humana, em que um erro de
transcrição vira um erro de resultado.

## Riscos, vieses e limitações

- **Português de Portugal no treino:** a NVIDIA avisa que o Parakeet v3 foi
  treinado com português europeu, e a maioria dos testes usa o do Brasil. Ainda
  assim, este modelo teve o menor erro em português do Brasil na bancada do surr.
- **Fala espontânea erra mais:** 3,84% no FLEURS (lido), 15 a 20% no MuPe e no
  CORAA (conversa).
- **Desempenho desigual entre idiomas:** no FLEURS, de 2% no italiano a 32% no
  grego.

**Recomendações:** revise o texto antes de usá-lo em algo importante.

## Origem e licença

- **Licença:** [CC-BY 4.0](LICENSE), a do `moondream/parakeet-ultra` e do
  `nvidia/parakeet-tdt-0.6b-v3`. Ela permite copiar e redistribuir com
  atribuição, que é o que esta página faz.
- **Créditos:** Parakeet TDT 0.6B v3 da NVIDIA; pós-treino da Moondream;
  conversão e quantização da handy-computer ([`NOTICE`](NOTICE)); cópia sem
  alteração pelo projeto surr.

## Referências

- Moondream, [Parakeet Ultra](https://huggingface.co/moondream/parakeet-ultra) e o [anúncio](https://moondream.ai/blog/introducing-parakeet-redux-and-ultra).
- NVIDIA, [relatório técnico do Parakeet TDT 0.6B v3](https://arxiv.org/abs/2509.14128).
- [Efficient Sequence Transduction by Jointly Predicting Tokens and Durations](https://arxiv.org/abs/2304.06795) (o decodificador TDT).
- [Fast Conformer with Linearly Scalable Attention for Efficient Speech Recognition](https://arxiv.org/abs/2305.05084) (o codificador).

## Sobre esta cópia

Mantida pela conta [{{conta}}](https://huggingface.co/{{conta}}) para o projeto
[surr](https://github.com/DanielFreitasDev/surr) (GPL-3.0). Os outros modelos do
surr estão na [coleção do surr]({{colecao}}). Dúvidas e problemas:
[issues do surr no GitHub](https://github.com/DanielFreitasDev/surr/issues) ou a
aba **Community** desta página.
