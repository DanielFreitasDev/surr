---
name: Caixa de várias linhas cresce com o texto; quem rola é a página
description: TextArea com altura fixa escondia o fim da lista sem barra; a caixa cresce (GrowingTextArea) e a página acompanha o cursor.
type: project
category: decision
date: 2026-12-01
---
Caixa de texto de várias linhas nas Configurações usa `GrowingTextArea`: altura
mínima dada por quem chama (`Layout.minimumHeight`), sem máximo, e a página
rola até o cursor enquanto se digita.

**Problema/Contexto:** As Palavras personalizadas, as Substituições e o editor
de prompt tinham `Layout.preferredHeight` fixo. Um `TextArea` do QQC2 fora de
`ScrollView` não rola sozinho nem mostra barra: passou do limite, o fim da
lista some (relato do Daniel; instantâneo mostrava até "Termo4" de 15 linhas).

**Por que importa:** Duas saídas foram pesadas. Barra dentro da caixa põe um
rolador dentro de outro (a página já rola): a roda do mouse fica presa na
caixa, o mesmo motivo do `NoWheelComboBox`. Crescer é o que o próprio
`FormCard.FormTextAreaDelegate` do Kirigami Addons 6 faz (sem altura fixa nem
barra própria); não usamos ele porque não tem altura mínima nem acompanha o
cursor. Sem acompanhar o cursor, digitar no fim de uma lista comprida joga o
cursor para baixo da área visível.

**Como aplicar:** Caixa nova de várias linhas editável vai como
`GrowingTextArea`, nunca `TextArea` com altura fixa. Para achar a página,
suba os pais com `item as Flickable` e função tipada (`: Flickable`):
`instanceof` e um `let` sem tipo fazem o `qmllint` acusar `contentY`/
`contentHeight` em `QQuickItem` (check `qml` vermelho, medido).

**Evidência:** `src/qml/pages/GrowingTextArea.qml`;
`tests/qml/tst_growingtextarea.qml` (ctest `qmlcomponents`) falha em "a página
rolou" com o acompanhamento removido; `surr-snapshot --exemplos --paginas
vocabulario` mostra a lista inteira; `verificar.sh` rc 0 em 2026-12-01.
