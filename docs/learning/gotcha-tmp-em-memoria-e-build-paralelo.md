---
name: Nesta máquina o /tmp é memória, e o build inteiro em paralelo a esgota
description: o /tmp é um tmpfs de 7,7 GB; o verificar.sh compila do zero lá dentro com 24 tarefas, o swap chegou a 14 GB e o Claude Code matou o juiz. TMPDIR no disco e 12 tarefas resolveram (5,6 min).
type: project
category: gotcha
date: 2026-12-03
---
Compilação inteira (o `verificar.sh`, o `vermelhos.sh`, pacotes de teste)
roda com a pasta temporária no disco e com metade dos núcleos.

**Problema/Contexto:** o `/tmp` desta máquina é um tmpfs de 7,7 GB, e a
máquina tem 15 GB de RAM e 24 núcleos. O `verificar.sh` cria a pasta de build
com `mktemp -d` (no `/tmp`) e compila tudo, motor incluído, com o Ninja em 24
tarefas. Em 2026-12-03, com outros programas abertos, o swap chegou a 14 GB e
o Claude Code interrompeu o juiz por falta de memória. A pasta de build ficou
para trás (o `trap` não roda num kill), ocupando o tmpfs.

**Por que importa:** o juiz não termina, e o que ele deixa no `/tmp` continua
comendo memória. Na mesma sessão, um log de teste descontrolado já tinha
enchido o mesmo tmpfs (`gotcha-qverify-em-funcao-auxiliar.md`).

**Como aplicar:**

```bash
mkdir -p ~/.cache/surr-verificar-tmp
out=$(mktemp "$XDG_RUNTIME_DIR/verificar.XXXXXX")
TMPDIR=~/.cache/surr-verificar-tmp CMAKE_BUILD_PARALLEL_LEVEL=12 ./verificar.sh > "$out" 2>&1; rc=$?
```

O `cmake --build` (e o do motor, que é um projeto à parte) obedece ao
`CMAKE_BUILD_PARALLEL_LEVEL`; o `tools/atualizacao/pacote-de-teste.sh`
obedece ao `PARALELO` (padrão: metade dos núcleos). Depois de um juiz
interrompido, procure no `/tmp` a pasta com `build/` e `cmake.log` e apague.

**Evidência:** juiz interrompido com o swap em 14 GB e 73 MB de build
abandonados no `/tmp`; o mesmo juiz com `TMPDIR` no disco e 12 tarefas
terminou em 339 s, com 11 GB livres (2026-12-03).
