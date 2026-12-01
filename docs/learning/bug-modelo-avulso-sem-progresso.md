---
name: Modelo avulso chegava à página sem "progress" e o QML avisava
description: o C++ montava o avulso sem os campos do catálogo; a barra escondida avisava "Unable to assign [undefined] to double" a cada abertura.
type: project
category: bug
date: 2026-12-01
---
Registro que vai para o QML com propriedade tipada precisa trazer o campo,
mesmo quando o controle que o usa está escondido: ligação avalia com o item
invisível.

**Problema/Contexto:** o log do surr 0.2.1 instalado mostrou
`PageModels.qml: Unable to assign [undefined] to double` às 09:07 e às 09:28
de 2026-12-01, sem nada errado na tela. A barra de download (`value:
modelData.progress`) existe em todo cartão, escondida fora do download.

**Causa:** `ModelsBackend::entries()` montava os modelos do catálogo com
`progress`, mas os avulsos (um `.gguf` posto à mão na pasta de modelos) só com
id, nome, descrição, tamanho, estado e `custom`. Os instantâneos não pegavam:
rodam em pasta isolada, sem modelo avulso.

**Solução:** o avulso sai com os mesmos campos lidos pela página (`progress`
0, `isDefault` e `recommendedCpu` falsos). O `surr-snapshot --exemplos` passou
a pôr um modelo avulso na pasta isolada, para o check `qml` do `verificar.sh`
pegar esse tipo de aviso dali em diante.

**Como aplicar:** campo novo lido pela página entra nos dois laços de
`entries()`. Página com caso que os exemplos do instantâneo não cobrem é ponto
cego do check `qml`: acrescente o caso em `--exemplos`.

**Evidência:** `tests/ModelsPageTest.cpp` (ctest `modelspage`) falha sem a
correção (`progress` com tipo 0, esperado 6 = double) e passa com ela;
`surr-snapshot --exemplos --paginas modelos` saía 1 com 3 avisos e passou a
sair 0.
