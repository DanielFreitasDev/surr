---
name: Não dá para desligar o raciocínio do qwen3 pela API compatível do Ollama
description: think:false é ignorado, reasoning_effort none põe o raciocínio no content e /no_think não funciona (Ollama 0.33.2).
type: project
category: failed
date: 2026-12-01
---
**Problema/Contexto:** o `qwen3:4b` pensa antes de responder; no
pós-processamento isso custa ~30 s e às vezes estoura o limite de tokens.

**O que foi tentado** (Ollama 0.33.2, `POST /v1/chat/completions`, "diga oi",
`max_tokens` 200):

- `"think": false` → ignorado: 832 caracteres em `reasoning`, `content` vazio.
- `"reasoning_effort": "none"` → **pior**: o raciocínio vai para o `content`,
  sem marcas `<think>`, e não há como separar.
- `/no_think` na mensagem de sistema → 793 caracteres em `reasoning`.

**Por que importa:** não adianta procurar um parâmetro no perfil do Ollama; só a
API nativa (`/api/chat` com `think: false`) desliga, e o surr fala o dialeto
compatível com OpenAI.

**Como aplicar:** para pós-processamento local rápido, use um modelo sem
raciocínio. O surr segue seguro com o qwen3: prazo, queda para o original e
remoção do raciocínio quando ele vem marcado.

**Evidência:** `docs/ACHADOS-DO-AMBIENTE.md` §18.
