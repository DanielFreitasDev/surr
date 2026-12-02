---
name: A versão pode sair do main enquanto o branch está em revisão
description: outra sessão publicou a 0.6.0 durante o refino visual; antes do PR, confira o main e o gh release list; a versão do branch vira a próxima menor, e changelog, metainfo, ACEITACAO, menções e imagens do README mudam juntos.
type: project
category: gotcha
date: 2026-12-02
---
O Daniel trabalha em várias sessões ao mesmo tempo, em checkouts diferentes.
Uma delas pode publicar uma versão do `main` enquanto outro branch, que
reservou o mesmo número, ainda está em revisão.

**Problema/Contexto:** o refino visual subiu a versão para 0.6.0 no branch.
Antes do PR, o `main` tinha publicado a v0.6.0 (PR #15, downloads próprios),
com o próprio `chore(versao): publica a 0.6.0`. O merge do `main` deu conflito
no changelog, no metainfo, no ACEITACAO e no índice do LEARNING.

**Solução:** a regra do pedido (a próxima versão menor) decidiu sem perguntar:
o refino saiu como 0.7.0.

- Nos conflitos, a versão publicada fica intacta, e a do branch entra por
  cima: uma entrada nova no changelog, uma `<release>` nova no metainfo e o
  parágrafo e a seção da versão nova no ACEITACAO.
- Depois do merge, um commit de versão: o CMake, os links do `.deb` no
  README, o exemplo do EMPACOTAMENTO e toda menção do trabalho à versão
  antiga.
- As imagens do README são geradas de novo, porque a barra lateral da janela
  mostra a versão.
- Por último, ensaio do pacote de novo sobre o commit final.

**Como aplicar:**

- Antes de abrir o PR de uma versão, `git fetch` e `gh release list`; repita
  antes do merge, porque o `main` pode andar de novo (aqui andou três vezes).
- Para achar as menções, procure a versão perto das palavras que a citam
  ("da", "na", "desde", "antes da", "versão") e confira de quem é cada linha
  com o `git blame`: muda só o que o branch escreveu.
- Frase que ficou verdadeira com a versão publicada fica. Aqui, "os chips
  sumiram da 0.4 à 0.6" passou a valer ao pé da letra.
- Rode o `verificar.sh` num arquivo próprio
  (`out=$(mktemp "$XDG_RUNTIME_DIR/verificar.XXXXXX")`), como diz o
  AGENTS.md: a outra sessão pode estar rodando o mesmo juiz.

**Evidência:** `f211aaf` (merge do `main` da 0.6.0), `26a4540` (versão
0.7.0), `7afe9e5` (imagens do README), PR #17 e release v0.7.0 (2026-12-02).
