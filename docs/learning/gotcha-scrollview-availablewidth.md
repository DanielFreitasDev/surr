---
name: O filho de um ScrollView precisa de availableWidth, não de parent.width
description: dentro de ScrollView o filho se amarra a availableWidth; com a largura da janela a barra de rolagem cobre a margem direita.
type: project
category: gotcha
date: 2026-08-31
---
<!-- Migrado do LEARNING.md antigo em 2026-11-30 (plano 0.2, F1.4), com o texto original preservado abaixo. -->

### 2026-08-31 — O filho de um `ScrollView` precisa de `availableWidth`, não de `parent.width`

**Categoria:** Pegadinhas de ambiente, dependências ou bibliotecas

**Problema/Contexto:** Na janela de configurações, os botões da borda direita
(*Apagar*, *Alterar atalho...*, *Autorizar...*) encostavam na barra de
rolagem, apesar de o layout ter `Layout.rightMargin: root.pad` (18px) em todos
os itens. A margem existia; o que faltava era espaço para ela.

O `Settings.qml` fazia `ColumnLayout { width: root.width }` dentro do
`ScrollView`. Medido em execução, com a janela no tamanho padrão:

```
width= 640   availableWidth= 619   rightPadding= 21   vbarW= 21
```

O `ScrollView` põe a largura da barra vertical no próprio `rightPadding`, e é
isso que separa `width` de `availableWidth`. Amarrando a coluna a `root.width`
ela ia até 640, os últimos 21px ficavam debaixo da barra, e a folga real na
direita virava 18 − 21 = **−3px**.

**Solução ou insight:** Dentro de um `ScrollView`, o filho se amarra a
`availableWidth`, nunca à largura da janela:

```qml
ScrollView {
    id: scroller
    contentWidth: availableWidth
    ColumnLayout { width: scroller.availableWidth }
}
```

Note que `contentWidth: availableWidth` **já estava lá** e não resolvia: ele
governa o `Flickable`, não a largura do item filho — o QQC2 não amarra o filho
sozinho. São duas ligações distintas, e é fácil ver a primeira e achar que a
segunda veio junto.

**Por que importa:** O sintoma parece "faltou margem" e leva a mexer no
`pad` — que só piora, porque o problema é a coluna larga demais, não a margem
estreita demais. E a medição é o jeito de decidir: se `rightPadding` for igual
à largura da barra, o desconto existe e o conserto é trocar a ligação; se for
0, o estilo não reserva espaço e seria preciso descontar a barra à mão.
