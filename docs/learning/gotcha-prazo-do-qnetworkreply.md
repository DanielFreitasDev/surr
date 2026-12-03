---
name: O prazo do setTransferTimeout chega como TimeoutError no Qt 6.10
description: a resposta que estoura o setTransferTimeout termina com QNetworkReply::TimeoutError, não com OperationCanceledError; tratar só o cancelamento chama o prazo de "sem rede".
type: project
category: gotcha
date: 2026-12-03
---
Quem trata o prazo do `QNetworkRequest::setTransferTimeout` confere
`TimeoutError` **e** `OperationCanceledError`.

**Problema/Contexto:** o `UpdateChecker` (plano 0.9) mapeava só o
`OperationCanceledError` para `timeout`, como em versões anteriores do Qt. No
teste com o servidor falso demorando 3 s e prazo de 1 s, o código saiu
`network` ("sem conexão"), a mensagem errada para a pessoa.

**Como aplicar:** `reply->error() == QNetworkReply::OperationCanceledError ||
reply->error() == QNetworkReply::TimeoutError` vira prazo; o cancelamento
feito pelo próprio código (`abort()`) fica marcado à parte, antes, para não se
confundir com ele.

**Evidência:** `tests/UpdateCheckerTest.cpp`, caso
`reportsNetworkProblems(demora)`: vermelho com só o cancelamento, verde com os
dois, no Qt 6.10.2 do Kubuntu 26.04 (2026-12-03).
