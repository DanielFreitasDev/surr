---
name: QLatin1String com acento nunca casa com o texto em UTF-8
description: o fonte é UTF-8, e o QLatin1String lê os bytes como Latin-1; "histórico" vira "histÃ³rico", e o contains/compare falha sem aviso.
type: project
category: gotcha
date: 2026-12-03
---
Texto com acento vai em `QStringLiteral` (UTF-8), nunca em `QLatin1String`.

**Problema/Contexto:** no `tests/UpdateSupervisorTest.cpp` (plano 0.9), três
casos conferiam a mensagem com `lastText.contains(QLatin1String("histórico"))`
e falhavam com a mensagem certa na mão. O arquivo é UTF-8: o "ó" são dois
bytes, e o `QLatin1String` trata cada byte como um caractere Latin-1. O texto
procurado virava "histÃ³rico".

**Por que importa:** compila sem aviso (o `QT_NO_CAST_FROM_ASCII` não pega,
porque é um construtor explícito) e parece defeito do código testado.

**Como aplicar:** `QLatin1String` só com ASCII (códigos, chaves, nomes de
campo). Para conferir: `grep -nP 'QLatin1String\("[^"]*[^\x00-\x7F]'`.

**Evidência:** as três falhas do `updatesupervisor` sumiram trocando por
`QStringLiteral`, sem mudar o supervisor (2026-12-03). O código de produção da
0.9 passou limpo no mesmo grep.
