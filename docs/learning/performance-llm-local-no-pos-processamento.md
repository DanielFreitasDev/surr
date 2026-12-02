---
name: Qual LLM local usar no pós-processamento, na GPU e na CPU
description: 21 modelos medidos com o surr; gemma4:12b vence na GPU (52/53, 0,9 s), nemotron-3.5-bolt:e4b na CPU (49/53, 2,4 s); qwen3.5 na CPU só pelo llama.cpp; o Claude Haiku 5.5, na nuvem, fica um caso e ~0,2 s à frente; um E2B ajustado para o surr faz 52/53 em 1 s na CPU com 3,5 GiB (tools/ajuste-fino) e, desde a 0.6, abre a sugestão.
type: project
category: performance
date: 2026-12-01
updated: 2026-12-02
---
Na GPU, o `gemma4:12b-it-qat` é o melhor. Na CPU, o `nemotron-3.5-bolt:e4b`
dá a melhor qualidade abaixo de 3 s por ditado, com ~8 GiB de RAM livres.
Com menos, use o `gemma4:e4b-it-qat` (~6 GiB). Com os prompts de fábrica,
o E2B ajustado para o surr (`surr-ditado:e2b`) empata com o gemma4:12b
usando um quinto da memória, na GPU ou na CPU (último item).

**Método:** `surr-probe-llm --eval tools/eval/ditado.json` (53 casos, prompt
Ditado natural, prazo de 30 s), Ollama 0.40.19 com o que o surr passou a
mandar (raciocínio desligado, temperatura 0). Um caso conta como certo quando
a resposta do próprio modelo passa; queda para o original só conta no caso
vazio. RTX 3060 12 GB e Ryzen 5 4600G (6 núcleos, AVX2), 2026-12-01.

| Modelo | Certos | GPU | Vídeo | CPU, quente | CPU, fria | RAM na CPU |
|---|---|---|---|---|---|---|
| gemma4:12b-it-qat | 52/53 · 26/26 | 0,87 s | 7,6 GiB | 5,6 s¹ | 138 s | 8,2 GiB |
| ornith-1.5:9b² | 51/53 · 26/26 | 0,47 s | 6,2 GiB | 6,1 s (p90 17 s) | 76 s | — |
| mimo-v2.6:9b | 50/53 | 0,64 s | 6,2 GiB | — | — | — |
| nemotron-3.5-bolt:e4b | 49/53 · 25/26 | 0,22 s | 6,2 GiB | **2,4 s** | 51 s | 8,1 GiB |
| ministral-3:8b | 49/53 · 21/26 | 0,36 s | 6,2 GiB | 4,2 s¹ | 88 s | — |
| qwen3.5:4b | 48/53 · 25/26 | 0,46 s | 3,7 GiB | 10,2 s¹ ³ | 45 s | — |
| gemma4:e4b-it-qat | 47/53 · 24/26 | 0,28 s | 4,0 GiB | 2,2 s | 34 s | 6,1 GiB |
| gemma4:e2b-it-qat | 39/53 | 0,19 s | 2,6 GiB | 1,1 s¹ | 13 s | — |

O segundo número de "Certos" é o conjunto `pos-processamento.json` (26 casos
com os outros prompts). "Vídeo" é o que o `nvidia-smi` mostra além da área de
trabalho, com o contexto de 4096. "RAM na CPU" é o RSS do `llama-server` do
Ollama sem GPU, depois de um ditado. O `ollama ps` informa bem menos (3,0 GB
no nemotron), e não serve para dimensionar. ¹ Só os 12 primeiros casos.
² Licença não declarada no Ollama. ³ Ver o item 6 da
[pegadinha](gotcha-ollama-no-pos-processamento.md): pelo llama.cpp, 2,2 s.

- **Os menores ficaram para trás:** de 27 a 39 casos certos (qwen3.5 0.8b e
  2b, gemma4:e2b, granite4.2:3b, ministral-3:3b, lfm3:1.7b,
  nemotron-3-nano:4b, bonsai-2:4b). Outros que perderam, medidos só com a
  amostragem padrão: granite4.2:8b (40), bonsai-2:9b (37) e lfm2.5:8b
  (26, 2,7 s).
- **O qwen3:4b de 2025**, antes citado no README, pensa sempre: de 18 a 30 s
  por ditado, e metade estourou o prazo.
- **Quem pensa por padrão** (sonda direta na `/v1`, modelo carregado): o
  qwen3.5 (4b e 9b), o gemma4:12b, os granite4.2, o nemotron-3-nano, o mimo e
  o ornith; de 1,4 a 29 s numa frase curta. O gemma4:e4b, o nemotron-3.5-bolt
  e o ministral-3, não. Com o `reasoning_effort` "none" do surr, todos
  respondem em 0,2 a 0,5 s.
- **llama.cpp b12909 × Ollama**, mesmos arquivos: mesma qualidade. Na GPU,
  mesma velocidade no gemma4:12b (0,88 s) e no ornith; 27% mais rápido no
  qwen3.5:4b. Na CPU, ~20% mais rápido no gemma4:e4b (1,55 s) e no nemotron
  (1,66 s), e 4,6 vezes no qwen3.5:4b (12 casos).
- **Primeiro ditado na CPU, com o modelo fora da memória:** estoura os 30 s e
  cola o original. O seguinte leva 20 s (nemotron) ou 4 s (gemma4:e4b), e daí
  em diante ~2 s. Na CPU, mantenha o modelo carregado
  (`OLLAMA_KEEP_ALIVE=-1`).
- **Junto da transcrição local:** gemma4:12b carregado e Whisper Turbo na
  mesma RTX 3060 chegaram a 10,0 de 12 GB, e a transcrição funcionou.
- **Primeiro pedido depois de carregar, na GPU:** 2,45 s, contra 0,64 s nos
  seguintes (gemma4:12b, RTX 3060, ditado curto, contexto de 8192). O Ollama
  lê a instrução inteira só no primeiro pedido e reaproveita esse começo nos
  seguintes. Carregar o modelo com `/api/generate` sem prompt não adianta
  essa leitura. Com o modelo fora da placa, o refinamento levou 6,4 s
  (2026-12-01, contexto de 4096). Medido em 2026-12-02 com o surr 0.5.0
  instalado (`tools/e2e/ditado.sh --bin /usr/bin/surr`) e o Parakeet Ultra
  no Vulkan.
- **Contra a nuvem (Claude Haiku 5.5, 2026-12-02):** 53/53 nas 3 rodadas,
  0,61 s de média, e 26/26 em 0,68 s. O gemma4:12b, na mesma manhã: 52/53 em
  0,84 s e 26/26 em 0,72 s. A diferença é um caso só, o `regras-variantes`
  ("medrequest" no lugar de "merge request"), que o gemma4:12b erra em toda
  rodada, no Ollama e no llama.cpp. No daemon, esse erro não chega ao texto
  colado: as Substituições rodam antes e depois do LLM (`TextPipeline`), sem
  diferença de maiúsculas, e trocam "medrequest" e "MedRequest" por "merge
  request". A sonda mede só a resposta do modelo. No ditado longo (~5 min de
  fala), 5,7 s contra 27,7 s, os dois completos. O local fica ~0,2 s atrás no
  ditado curto, sem custo por uso, sem internet e sem o texto sair da máquina.
- **Ollama ou llama.cpp:** com placa de vídeo, o Ollama. No gemma4:12b dá
  a mesma qualidade e a mesma velocidade, e o Ollama baixa, carrega e
  descarrega os modelos sozinho. No llama.cpp, o arquivo do modelo e as
  opções do `llama-server` (camadas na GPU, contexto, porta) ficam por conta
  de quem usa. Ele só compensa no processador (~20% menos tempo) ou com o
  qwen3.5.
- **Um E2B ajustado para o surr (2026-12-02):** o Gemma 4 E2B com ajuste
  fino para o Ditado natural (`tools/ajuste-fino/`, `surr-ditado:e2b`) fez
  52/53 nas 2 rodadas e 26/26 pelo mesmo método: 0,17 s na GPU, com
  +1,6 GiB de vídeo, e 1,0 s na CPU, com 3,5 GiB de RAM e carga a frio de
  13 s. No teste cego de 50 casos, 45, como o gemma4:12b (o Haiku 5.5, 46).
  O ditado longo leva 7,7 s na GPU e 67 s na CPU. Até a 0.5 ficou fora da
  sugestão e da tabela, porque o arquivo de 3,3 GB só existia na máquina do
  treino. Desde a 0.6 (2026-12-02) ele está no Hugging Face, a página o
  instala no Ollama por um botão, e a sugestão começa por ele. O treino
  usou os prompts de fábrica (26/26 nos outros prompts, como o gemma4:12b);
  com um prompt escrito pelo usuário, não foi medido, então os modelos
  gerais seguem na sugestão. A tabela segue com os 21 gerais; o E2B tem a
  seção dele no README. Como recriar, o processo e os números:
  [`tools/ajuste-fino/`](../../tools/ajuste-fino/README.md).

**Como aplicar:** a sugestão da página Pós-processamento e a tabela do README
saem daqui. Ao medir de novo, repita o método e atualize os três juntos.

**Evidência:** ACHADOS §19 (tabelas completas, comandos, logs) e §20 (a
máquina e as versões). Scripts e dados brutos de cada caso, por configuração e
rodada, em [`tools/bancada-llm/`](../../tools/bancada-llm/README.md).
