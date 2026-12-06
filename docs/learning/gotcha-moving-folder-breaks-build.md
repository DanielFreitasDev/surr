---
name: Mover a pasta do projeto inutiliza o build/
description: o CMakeCache guarda caminhos absolutos; depois de mover o repositório, apague build/ e reconfigure com o prefixo em ~/.local.
type: project
category: gotcha
date: 2026-10-28
---
<!-- Migrado do LEARNING.md antigo em 2026-11-30 (plano 0.2, F1.4), com o texto original preservado abaixo. -->

### 2026-10-28 — Mover a pasta do projeto inutiliza o `build/`

**Categoria:** Pegadinhas de ambiente, dependências ou bibliotecas

**Problema/Contexto:** Depois que o repositório mudou de
`~/desenvolvimento/temporarios/surr` para `~/desenvolvimento/projetos/cpp/surr`,
o `cmake --build build` falhou com `ninja: error: rebuilding 'build.ninja':
subcommand failed`. O `CMakeCache.txt` guarda caminhos absolutos da fonte e do
próprio build, e o `--regenerate-during-build` tentava usar o caminho antigo.

**Solução ou insight:** `build/` é só artefato: `rm -rf build` e reconfigurar
com o comando do `CLAUDE.md` (o `CMAKE_INSTALL_PREFIX` em `~/.local` precisa ir
junto, senão o `cmake --install` vai para `/usr/local`).

**Por que importa:** O erro não menciona o caminho antigo na primeira linha, e
parece defeito do `CMakeLists.txt`. Não é: é cache de outra pasta.
