---
name: No laboratório, o estado de um controle composto se simula no filho
description: hover no meio do segmentado pega a opção marcada (sem fundo de hover, de propósito) e foco forçado na raiz não acende anel; mire a opção que recebe o mouse e o Tab.
type: project
category: gotcha
date: 2026-12-02
---
Foto de estado de um controle feito de vários botões (o `Segmented`) simula o
estado no filho que o recebe, não na raiz.

**Problema/Contexto:** no `tools/design/tst_componentes_lab.qml`, o hover e o
foco do segmentado saíam iguais ao repouso, e a revisão "olho fresco" da 0.7
apontou como defeito do componente.

**Causa:** o laboratório levava o mouse ao meio do controle, que é a opção já
marcada, e ela, por desenho, não ganha fundo de hover. E dava o foco à raiz
(um `Item`), que não desenha anel: o anel é da opção (`visualFocus`), e o Tab
leva o foco ao botão da opção marcada (`focusPolicy` forte só nela).

**Solução:** no segmentado, o hover vai na primeira opção (não marcada) e o
foco no botão da opção marcada. Os dois temas mostram o fundo de hover e o anel
(`build-design/f7/segmentado/`).

**Como aplicar:** antes de chamar de defeito um estado que não aparece na
foto, confira se a simulação acerta o filho que o recebe na janela de verdade.
Controle composto novo no laboratório ganha o mesmo cuidado.

**Evidência:** `aa29878`.
