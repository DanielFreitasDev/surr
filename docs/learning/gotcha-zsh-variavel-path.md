---
name: No zsh, `path` é o PATH
description: A variável path (minúscula) é o PATH em forma de lista; usá-la como contador de laço apaga o PATH e todo comando vira "command not found".
type: project
category: gotcha
date: 2026-12-03
---
No zsh, `path` (minúsculo) é o `PATH` em forma de lista, ligado a ele. Um
`for path in /health /v1/models; do …` troca o `PATH` por `/health` e, dentro
do laço, `curl`, `head` e `tr` somem.

**Problema/Contexto:** em 2026-12-03, ao sondar portas locais atrás de um
servidor de transcrição, o laço `for p in …; do for path in /health /v1/models;
do curl …` respondeu "zsh: command not found: head" e "tr" em toda volta, e o
`curl` não rodou.

**Por que importa:** o erro parece de ambiente quebrado, e não do nome da
variável; uma sondagem inteira some sem resultado.

**Como aplicar:** em comando digitado no zsh, nunca use `path`, `cdpath`,
`fpath` ou `manpath` como variável comum; use `rota`, `caminho`. Os scripts do
projeto rodam no bash e não sofrem disso. Irmã de
`gotcha-zsh-nao-separa-palavras.md` e `gotcha-pipestatus-no-zsh.md`.

**Evidência:** a sondagem de 2026-12-03 (plano 0.8, F5): repetida com `rota`
no lugar de `path`, respondeu normalmente.
