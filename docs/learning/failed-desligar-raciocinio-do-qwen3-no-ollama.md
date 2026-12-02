---
name: Não dá para desligar o raciocínio do qwen3 pela API compatível do Ollama
description: o qwen3 de 2025 pensa sempre pela /v1; reasoning_effort none põe o raciocínio no texto, fechado com </think>, que o surr remove. Nos modelos de 2026 que pensam, o mesmo campo desliga.
type: project
category: failed
date: 2026-12-01
updated: 2026-12-01
---
Pela API compatível com OpenAI, o `qwen3:4b` sempre pensa. O
`"reasoning_effort": "none"` só muda **onde** o raciocínio aparece: no
`content`, sem `<think>` de abertura e **com** `</think>` no fim. O
`stripReasoning` do surr remove esse trecho. Nos modelos de 2026 que pensam
(qwen3.5, gemma4:12b, granite4.2, nemotron-3-nano, mimo-v2.6, ornith-1.5), o
mesmo campo desliga o raciocínio de verdade, e o surr passou a mandá-lo ao
Ollama ([decisão](decision-modelo-local-do-pos-processamento.md)).

**Problema/Contexto:** o `qwen3:4b` pensa antes de responder. No
pós-processamento isso custa ~30 s e às vezes estoura o limite de tokens.

**O que foi tentado** (Ollama 0.33.2, `POST /v1/chat/completions`):

- `"think": false` → ignorado: o raciocínio continua no campo `reasoning`
  (832 caracteres para "diga oi"). Também ignorado na 0.40.19.
- `"reasoning_effort": "none"` → o raciocínio vai para o `content`.
  **Correção (medida de novo em 2026-12-01):** o primeiro teste usou
  `max_tokens` 200, que cortou o raciocínio antes do `</think>`, e por isso
  pareceu "sem marcas, impossível de separar". Com 1500 tokens, o texto
  termina em `…</think>`, seguido da frase corrigida, na 0.33.2 e na
  0.40.19. O surr pede pelo menos 4096 tokens e remove tudo até o
  `</think>`.
- `/no_think` na mensagem de sistema → 793 caracteres em `reasoning`.

**Por que importa:** quem usa o qwen3 de 2025 continua com 18 a 30 s por
ditado, e muitas vezes o prazo estoura e cai no original, com ou sem o campo.
Só a API nativa (`/api/chat` com `think: false`) desliga, e o surr fala o
dialeto compatível. Mandar `reasoning_effort` nunca piora: o qwen3 fica igual,
e os modelos novos que pensam ficam de 10 a 190 vezes mais rápidos (gemma4:12b
de 5,1 para 0,5 s; qwen3.5:4b de 57,7 para 0,3 s na 0.33.2).

**Como aplicar:** para pós-processamento local rápido, use um modelo de 2026
(ver [desempenho](performance-llm-local-no-pos-processamento.md)), não o
qwen3. O surr segue seguro com o qwen3: prazo, queda para o original e remoção
do raciocínio marcado.

**Evidência:** `docs/ACHADOS-DO-AMBIENTE.md` §18 (primeiro teste) e §19
(correção: o pedido direto à `/v1`, descrito lá, e o caminho do surr no
Ollama 0.33.2 e no 0.40.19).
