---
name: O Ollama no pós-processamento: versão, contexto de 4096, primeira carga, cache e RAM na CPU
description: modelos de 2026 exigem Ollama novo; o contexto padrão corta ditado de ~5 min e a /v1 ignora num_ctx; qwen3.5 na CPU relê 500 tokens; ollama ps subestima a RAM; 0.11.5 a 0.12.3 recusam o "none".
type: project
category: gotcha
date: 2026-12-01
---
O Ollama traz oito armadilhas para o pós-processamento, e quase nenhuma
aparece como erro claro: a versão, o contexto, o prazo, a primeira carga, a
amostragem, o cache da instrução nos modelos qwen3.5 na CPU, a RAM que o
`ollama ps` informa e o raciocínio nas versões de 2025.

**Problema/Contexto:** medição dos LLMs locais com o surr em 2026-12-01
(Ollama 0.33.2 e 0.40.19, RTX 3060, Ryzen 5 4600G; ACHADOS §19).

1. **Versão.** Modelo novo falha no `ollama pull` com
   `412: requires a newer version of Ollama` (lfm3 e bonsai-2 na 0.33.2).
   `ollama show <modelo>` mostra o mínimo em `requires`:
   `nemotron-3.5-bolt:e4b` pede 0.40.10, `mimo-v2.6:9b` 0.40.15; o
   `gemma4:12b-it-qat` roda desde a 0.30.5.
2. **Contexto de 4096.** É o padrão do Ollama com menos de 24 GiB de memória
   de vídeo. O prompt Ditado natural ocupa ~2.310 tokens. Um ditado de 824
   palavras (~5 min de fala) entra com 3.196, sobram ~900 para a resposta, e
   ela é cortada no meio de uma frase (`finish_reason: length`). O surr acusa
   `truncated` e cola o original. O limite prático fica em ~750 palavras
   (~4,5 min de fala). A API compatível **ignora** `options.num_ctx` e
   `num_ctx` no corpo (0.40.19): o surr não resolve isso sozinho. A saída
   é `OLLAMA_CONTEXT_LENGTH=8192` no serviço, ou um Modelfile com
   `PARAMETER num_ctx 8192`. Com 8192, gemma4:12b, ornith-1.5:9b e
   nemotron-3.5-bolt terminaram o texto inteiro. O gemma4:12b usou 0,3 GB a
   mais de memória de vídeo.
3. **Prazo.** Os mesmos 5 min de fala levam 27,9 s no gemma4:12b, 19,3 s no
   ornith-1.5:9b e 5,2 s no nemotron-3.5-bolt (GPU). Com o prazo padrão de
   30 s, ditado longo no gemma4:12b fica no limite: suba para 60 s.
4. **Primeira carga.** Depois de atualizar o Ollama ou ligar a máquina, a
   primeira carga de cada modelo levou de 36 a 65 s (disco frio). As
   seguintes levam de 3 a 7 s na GPU. O modelo sai da memória depois de
   5 min parado (`OLLAMA_KEEP_ALIVE`).
5. **Amostragem.** Sem `temperature` no pedido, a API compatível usava 1,0
   até a 0.40.13 e, desde a 0.40.14, usa a padrão do modelo (nota da
   versão). No qwen3.5, a padrão é 1,0 com penalidade de presença 1,5. O
   surr passou a mandar 0 nas duas
   ([decisão](decision-modelo-local-do-pos-processamento.md)).

6. **Cache da instrução na CPU.** O prompt Ditado natural é igual em todo
   ditado, e o `llama-server` do Ollama o reaproveita. Na arquitetura
   `qwen35`, que é em parte recorrente, só dá para voltar a um ponto de
   retomada (*checkpoint*). No `qwen3.5:4b`, o único ponto que serve fica
   ~512 tokens antes do fim do pedido anterior, e cada ditado relê ~500
   tokens da instrução. São 8,4 s a 60 tokens/s no Ryzen 5 4600G
   (`restored context checkpoint (pos_min = 1819…)`, depois
   `prompt processing, n_tokens = 504 … 8.42 s`). Na GPU são milissegundos.
   O `ornith-1.5:9b`, da mesma arquitetura, retoma logo antes da mensagem
   (`pos_min = 2291`) e relê 36 tokens. O llama.cpp direto, com o
   `qwen3.5:4b`, também relê 36 (2,2 s por ditado). A diferença provável:
   o texto do qwen3.5 é montado pelo próprio Ollama (`renderer` no
   `ollama show`), e o do ornith vem do modelo de chat do arquivo. O
   `mimo-v2.6` também tem `renderer`, mas não foi medido na CPU. Os gemma4 e
   o nemotron-3.5-bolt, que é gemma4, não sofrem isso: ~2 s por ditado na
   mesma CPU.
7. **RAM na CPU.** O `ollama ps` subestima o tamanho: no Ollama sem GPU, ele
   disse 3,0 GB para o `nemotron-3.5-bolt:e4b`, e o `llama-server` ocupava
   8,1 GiB de RSS, quase tudo memória anônima. No `gemma4:e4b-it-qat`, 5,5 GB
   contra 6,1 GiB; no `gemma4:12b-it-qat`, 7,7 GB contra 8,2 GiB. Para dizer
   quanta RAM um modelo pede, meça o RSS do processo
   (`/proc/<pid>/status`).
8. **Raciocínio no Ollama de 2025.** Antes da 0.11.5, a API compatível
   ignora o `reasoning_effort`. Da 0.11.5 à 0.12.3, ela repassa o "none"
   como texto, e a validação só aceita "high", "medium" e "low": HTTP 400 em
   qualquer modelo (`invalid think value: "none" (must be "high", "medium",
   "low", true, or false)`, reproduzido com o binário da 0.12.3). Da 0.12.4
   em diante, "none" vira `false`. O surr repete o pedido sem o campo nesse
   400 ([decisão](decision-modelo-local-do-pos-processamento.md)).

**Por que importa:** cada item falha em silêncio. O texto chega, mas sem
pós-processamento, lento ou diferente de uma versão para outra. Sem saber
disso, alguém pode culpar o modelo ou o surr.

**Como aplicar:** antes de recomendar um modelo, confira o `requires`. Para
ditado longo, ajuste o contexto e o prazo. Na CPU, a carga fria (de 13 a
138 s, conforme o modelo) estoura o prazo de 30 s: o primeiro ditado depois de
5 min parado sai sem pós-processamento. Recomende
`OLLAMA_KEEP_ALIVE=-1` e evite o qwen3.5 pelo Ollama. Memória, pelo RSS,
nunca pelo `ollama ps`. Meça a latência
com o modelo já carregado (pré-aqueça antes de medir a carga fria) e uma vez
com a carga fria. Para testar sem mexer no serviço, suba uma segunda instância
(`OLLAMA_HOST=127.0.0.1:<porta>`, mesmo `OLLAMA_MODELS`,
`OLLAMA_NOPRUNE=1`).

**Evidência:** ACHADOS §19; respostas cortadas em `finish_reason: length`
com `-c 4096` no log do `llama-server` do Ollama; nota da versão 0.40.14 do
Ollama ("OpenAI-compatible endpoints no longer override a model's packaged
sampler defaults"); fonte do Ollama (`openai/openai.go` e `api/types.go` nas
tags v0.11.4, v0.11.5, v0.12.3 e v0.12.4) e
`LlmClientTest::ollamaThatRefusesReasoningEffort`.
