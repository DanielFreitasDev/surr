---
name: O surr pede ao LLM local que não pense e use temperatura 0, e sugere o modelo medido
description: reasoning_effort none e temperatura 0 nos perfis Ollama e llama.cpp; a página sugere surr-ditado:e2b (desde a 0.6), gemma4:12b (GPU) e nemotron-3.5-bolt (CPU), sem virar padrão.
type: project
category: decision
date: 2026-12-01
updated: 2026-12-02
---
Os perfis `ollama` e `llamacpp` mandam raciocínio desligado, `temperature` 0 e
`presence_penalty` 0. A página Pós-processamento mostra, com o Ollama
escolhido, os modelos que venceram a medição: `gemma4:12b-it-qat` com placa
de vídeo e `nemotron-3.5-bolt:e4b` com placa menor ou só o processador.
Desde a 0.6, a sugestão começa pelo `surr-ditado:e2b`, instalado por um
botão da mesma página.

**Problema/Contexto:** o Daniel pediu uma referência medida do melhor LLM
pequeno local para o pós-processamento, na GPU e na CPU (2026-12-01). Foram
medidos 21 modelos pelo caminho do surr ([desempenho](performance-llm-local-no-pos-processamento.md)).
Sem as duas mudanças, boa parte dos modelos de 2026 pensava por 1,4 a 60 s ou
voltava vazia. Com elas, respondem em menos de 1 s na GPU. Os mais aleatórios
também erravam mais: o qwen3.5:4b foi de 43 para 48 casos certos.

**Por que assim:**

- `reasoning_effort: "none"` é o único campo que a API compatível do Ollama
  obedece (0.33.2 e 0.40.19). No qwen3 de 2025, que pensa sempre, o
  raciocínio vem no texto fechado por `</think>`, que o `stripReasoning`
  remove. O resultado fica igual ao de antes, nunca pior
  ([nota](failed-desligar-raciocinio-do-qwen3-no-ollama.md)).
- A temperatura vai explícita porque, sem ela, o Ollama usava 1,0 até a
  0.40.13 e depois a padrão do modelo (no qwen3.5, 1,0 com penalidade 1,5).
  Assim, cada versão daria um resultado. Nenhum modelo piorou com 0 além da
  variação entre repetições. Só os perfis medidos mudaram: LM Studio, vLLM e
  Jan seguem sem campo extra.
- A sugestão é só texto (`LlmProfile::modelHint`), só nos perfis locais e
  nunca vira padrão. Modelos mudam, e a mesma regra vale para o
  `defaultModel`.
- **O E2B ajustado entra primeiro, mas não sozinho (2026-12-02).** Ele
  empata com o gemma4:12b (52/53, 45/50 no teste cego e 26/26 nos outros
  prompts de fábrica) com um quinto da memória, na GPU ou na CPU. O treino
  usou só os prompts de fábrica; com um prompt escrito pelo usuário, não foi
  medido. Por isso o gemma4:12b e o nemotron-3.5-bolt seguem na sugestão,
  como "modelos gerais". Nada foi tirado dela: a regra do projeto é
  acrescentar.
- **Ollama antigo:** antes da 0.11.5, o campo não existe e é ignorado. Da
  0.11.5 à 0.12.3 (agosto e setembro de 2025), a validação só aceita "high",
  "medium" e "low", e o "none" volta HTTP 400 em qualquer modelo. Da 0.12.4
  em diante, ele desliga o raciocínio. Nesse 400, o `LlmClient` repete o pedido uma vez,
  sem o campo e dentro do mesmo prazo: quem ficou numa dessas versões tem o
  pós-processamento de antes, sem o ganho. Os modelos sugeridos pedem a
  0.30.5 ou mais nova, então a repetição só serve a modelos mais antigos.

**Alternativas descartadas:**

- A API nativa do Ollama (`/api/chat` com `think: false`) desliga também o
  qwen3, mas exige um terceiro dialeto no `LlmClient` (pedido, resposta,
  erros e limite diferentes). O ganho seria só no qwen3 de 2025, que perde
  dos modelos novos de qualquer jeito.
- Pedir contexto maior pela API: a `/v1` ignora `num_ctx`. Fica a
  configuração do serviço ([pegadinha](gotcha-ollama-no-pos-processamento.md)).
- Perguntar a versão (`/api/version`) antes de mandar o campo: um pedido a
  mais em todo ditado, e só para o Ollama. A repetição só custa algo a quem
  está numa versão de 2025 que recusa o campo.
- Pré-aquecer o LLM ao apertar a tecla, como o motor de transcrição faz:
  adiado. Nos gemma4 e qwen3.5 na CPU, um pedido extra relê de centenas a
  milhares de tokens e pode atrasar o ditado curto em vez de adiantar.

**Como aplicar:** para medir de novo (modelos novos), use o método da
ACHADOS §19 e atualize juntos o `modelHint`, a tabela do README e o tópico de
desempenho. Para um provedor local novo, só mande `temperature` depois de
medir com o surr.

**Evidência:** ACHADOS §19; `LlmClientTest::providerQuirks` (corpo do
Ollama e do llama.cpp), `LlmClientTest::ollamaThatRefusesReasoningEffort`
(o 400 da 0.12.3, a repetição sem o campo e o prazo) e
`LlmClientTest::everyProfileLoads` (sugestão só nos locais).
