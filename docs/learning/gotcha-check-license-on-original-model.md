---
name: A licença de um modelo se confere no repositório do modelo original
description: a handy-computer declarou apache-2.0 para o Whisper Large v3 Turbo até 2026-10-16; a OpenAI publica o Turbo em MIT. O surr copiou o erro do catálogo do Handy até a 0.5.
type: project
category: gotcha
date: 2026-12-02
---
A licença de um modelo se confere no repositório do modelo original, não no
de quem converteu: o metadado da conversão pode estar errado.

**Problema/Contexto:** até a 0.5, o catálogo, o README e o
`docs/THIRD-PARTY.md` diziam que o Whisper
Large v3 Turbo é Apache 2.0. É MIT: o `openai/whisper-large-v3-turbo` declara
`license: mit`, e o `LICENSE` atual da cópia da `handy-computer` é o MIT da
OpenAI. Na revisão que o surr fixou (`5eaf945c`, julho de 2026), a página da
`handy-computer` dizia apache-2.0; ela corrigiu em 2026-10-16
("Correct license metadata", commit `c70af6f8`). O Whisper Large v3, sem o
Turbo, é mesmo Apache 2.0.

**Por que importa:** a licença diz o que se pode redistribuir e com qual
atribuição, e o surr redistribui cópias desde a 0.6. Quem converte e quantiza
herda a licença do original; o metadado da conversão pode estar errado.

**Como aplicar:** modelo novo no catálogo ou numa cópia se confere na página
do modelo original (`model_info(...).card_data.license` pela API, e o arquivo
`LICENSE`), não só na de quem converteu. Divergência se anota no TERCEIROS.

**Evidência:** em 2026-12-02, pela API do Hub: `openai/whisper-large-v3-turbo`
→ `mit`; `openai/whisper-large-v3` → `apache-2.0`;
`handy-computer/whisper-large-v3-turbo-gguf` → `apache-2.0` na revisão
`5eaf945c` e `mit` na `18ada752`. As outras quatro origens conferem com o
original (apache-2.0 e cc-by-4.0).
