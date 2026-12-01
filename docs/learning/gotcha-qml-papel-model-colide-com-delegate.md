---
name: Papel chamado "model" deixa todos os papéis indefinidos no delegate
description: com required property var model, um papel "model" na lista colide com a propriedade especial; declare os papéis um a um.
type: project
category: gotcha
date: 2026-12-01
---
**Problema/Contexto:** a página Histórico mostrava "undefined · undefined" em
todos os itens, e o QML avisava `Unable to assign [undefined] to QString`.

**Causa:** o `HistoryModel` tinha um papel chamado `model` (o modelo de
transcrição). No delegate com `required property var model`, o nome colide com a
propriedade especial que dá acesso aos papéis, e **todos** os papéis chegam
indefinidos, não só aquele.

**Solução:** o papel virou `modelName`, e o delegate declara cada papel como
`required property` (`entryId`, `when`, `finalText`…), sem passar por `model.`.

**Como aplicar:** em `roleNames()`, nunca use `model`, `index` ou `modelData`
como nome de papel.

**Evidência:** instantâneo de `surr-snapshot --exemplos --paginas historico`
antes (tudo `undefined`) e depois (data, serviço e texto) — F2.4.
