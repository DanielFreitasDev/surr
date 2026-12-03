---
name: O combo editável do Qt troca o texto pelo item da lista
description: ComboBox editable reescreve editText com o item atual ao terminar de carregar e a cada troca de modelo; o valor posto no onCompleted some, e um onEditTextChanged que grava salva o item errado.
type: project
category: gotcha
date: 2026-12-03
updated: 2026-12-03
---
No `ComboBox` editável do Qt Quick (e no `Select`, que herda dele), o
`editText` é reescrito com o texto do item atual sempre que a lista muda e
logo depois de carregar. O que se põe no `Component.onCompleted` não fica: com
lista, vira o primeiro item; com lista vazia, vira "".

**Problema/Contexto:** na página de Transcrição da 0.8, o campo Modelo (combo
editável com as sugestões do catálogo) abria com `gpt-transcribe` para quem
tinha `whisper-1` gravado, e vazio no Personalizado. Um teste mínimo com o
`qmltestrunner`, fora do projeto, mostrou o mesmo: `editText = "whisper-1"` no
`onCompleted` → `gpt-transcribe`, índice 0; lista vazia → ""; trocar a lista →
o primeiro item da nova; pôr `currentIndex` no item certo → o texto certo.

**Por que importa:** com um `onEditTextChanged` que grava no rascunho, o valor
trocado vai para o `surrrc` sem a pessoa mexer, e o Aplicar acende sozinho.

**Como aplicar:** campo de texto (`Field`) para o valor e uma lista separada
que só preenche o campo, como a Transcrição faz desde a 0.8.0 e o
Pós-processamento desde a 0.8.1; ou manter o `currentIndex` no item igual ao
valor, com o valor dentro da lista. No Pós-processamento, o defeito era real:
"Buscar a lista de modelos" trocava o modelo escolhido pelo primeiro da lista e
o gravava no rascunho. Ao abrir, a página funcionava, porque a lista do C++
começa vazia; com uma lista em JavaScript, até abrir apagava o modelo.

**Evidência:** `tst_combo.qml` no scratchpad da sessão de 2026-12-03
(`lista: gpt-transcribe indice: 0`, `vazio:  indice: -1`, `depois de trocar a
lista: outro`, `com o índice certo: whisper-1`); instantâneos da página com
`--surrrc` antes e depois da troca para `Field`; `tests/qml/tst_posprocessamento.qml`,
vermelho na página da 0.8.0 (o modelo virou `gemma4:12b-it-qat`, o primeiro da
lista) e verde na 0.8.1.
