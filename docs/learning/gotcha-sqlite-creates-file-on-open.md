---
name: Abrir o histórico cria o banco; sonda e ferramenta precisam checar antes
description: HistoryStore::open cria history.sqlite3 se não existir; uma sonda rodada fora de XDG isolado criou um banco vazio na pasta real.
type: project
category: gotcha
date: 2026-12-01
---
**Problema/Contexto:** durante o plano 0.2 apareceu um
`~/.local/share/surr/history.sqlite3` vazio na máquina do Daniel, antes de a 0.2
ser instalada.

**Causa:** a `surr-probe-history` abre o `HistoryStore`, e abrir **cria** o
arquivo (com `0600`, pasta `0700`) quando ele não existe. Rodada uma vez sem
`XDG_DATA_HOME` isolado, criou o banco na pasta real.

**Solução:** a sonda confere a existência do arquivo antes e, sem banco, só diz
"total: 0"; o banco vazio foi removido (0 registros, conferido).

**Como aplicar:** ferramenta de leitura nunca chama `HistoryStore::open()` sem
checar o arquivo; testes e ferramentas de UI usam XDG temporário
(`surr-snapshot`, `HistoryModelTest`, `tools/e2e/dictation.sh`).

**Evidência:** `docs/plan/DIARY.md` (alterações vivas, 2026-12-01) e
`docs/ENVIRONMENT-FINDINGS.md` §18.
