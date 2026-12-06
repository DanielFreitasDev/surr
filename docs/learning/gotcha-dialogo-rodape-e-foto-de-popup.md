---
name: O rodapé do T.Dialog encosta na borda, e foto de popup espera o opened
description: o footer do T.Dialog fica fora do padding, rente à borda de baixo; e foto tirada com espera fixa pegava o diálogo no meio da entrada (67 % dos pixels diferentes).
type: project
category: gotcha
date: 2026-12-02
---
Dois fatos do `T.Dialog`: o `footer` não recebe o `padding`, fica rente à borda
de baixo e precisa do próprio recuo; e a animação de entrada pode durar mais que
uma espera fixa, então foto e medida esperam o `opened`.

**Problema/Contexto:** no diálogo de confirmação, os botões encostavam na borda
de baixo: 36 px de vão acima deles, −1 px abaixo (A24 do
`docs/design/PLANO.md`). Ao medir, o laboratório de componentes fotografava o
estado "aberto" depois de 400 ms fixos e, no Xvfb, às vezes pegava o diálogo
entrando: duas fotos da mesma versão diferiam em 67 % dos pixels, e uma medida
de recuo saiu errada por isso.

**Por que importa:** recuo medido numa foto do meio da animação é número falso,
e decisão de desenho em cima dele também.

**Como aplicar:** o `ConfirmDialog.qml` usa um passo só (o `padding`, 22 px) no
topo, nos lados, no vão até os botões e embaixo (`bottomPadding: padding` e o
rodapé com `implicitHeight` de botões + `padding`). Teste ou ferramenta que
fotografa popup: `tryCompare(popup, "opened", true)` antes da foto.

**Evidência:** `c763d93` (teste `test_botoesDoDialogoComRecuoIgual`, vermelho na
versão antiga: "recuo de baixo 0, o passo é 22"); `2babc96` (duas fotos
seguidas passam a 0 pixel de diferença).
