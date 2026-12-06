---
name: No zsh, $var sem aspas não vira várias palavras
description: set -- $spec e $CMD args passam a string inteira como um argumento só; use ${=var} ou um array. Dois laços de captura quebraram assim.
type: project
category: gotcha
date: 2026-12-02
---
O shell desta máquina é o zsh, e no zsh `$var` sem aspas **não** é dividido em
palavras, ao contrário do bash. Na linha de comando, use `${=var}` ou um array.

**Problema/Contexto:** em 2026-12-02, dois comandos digitados falharam por isso:
- `for spec in "historico claro claro" …; do set -- $spec` deixou
  `$1="historico claro claro"`, e os arquivos saíram como
  `historico claro claro--sobre-.kn.log`;
- `M="python3 -I tools/design/measure.py"; $M croma …` respondeu "arquivo ou
  diretório inexistente: python3 -I tools/design/measure.py": o zsh procurou um
  programa com esse nome inteiro.

**Por que importa:** o erro aparece longe da causa (um nome de arquivo
estranho, um programa "inexistente") e custa uma rodada inteira de captura.

**Como aplicar:** `set -- ${=spec}`; `M=(python3 -I tools/design/measure.py);
$M croma …`. Os scripts do projeto têm `#!/usr/bin/env bash` e não sofrem
disso; a pegadinha é o comando digitado. Irmã de `gotcha-pipestatus-in-zsh.md`.

**Evidência:** os dois erros acima, na F6.2 do `docs/design/PLAN.md`;
`echo $SHELL` → `/usr/bin/zsh`.
