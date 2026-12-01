---
name: Redimensionar uma janela viva e destruí-la em seguida perde o tamanho
description: com a janela de plataforma criada, QWindow::resize só vale quando a plataforma confirma; destroy() antes disso descarta o tamanho novo. Destrua antes, redimensione depois.
type: project
category: gotcha
date: 2026-12-01
---
Para recriar a superfície com outro tamanho, chame `destroy()` **antes** de
`resize()`.

**Problema/Contexto:** a cápsula recria a superfície do layer-shell quando o
tamanho muda, porque numa superfície já criada o tamanho novo não pega de forma
confiável. A primeira versão do `applyGeometry()` fazia `resize()` e depois
`destroy()`, e a janela continuava com o tamanho velho.

**Causa:** com a janela de plataforma existindo, `QWindow::resize()` só repassa o
pedido a ela. O `geometry()` do `QWindow` muda quando a plataforma confirma, num
evento posterior. O `destroy()` logo em seguida apaga a janela de plataforma
antes da confirmação, e o tamanho novo se perde. Sem janela de plataforma, o
`resize()` grava o tamanho na hora.

**Como aplicar:** destrua primeiro e redimensione depois; o próximo `show()`
cria a superfície já no tamanho certo. Vale para qualquer janela que se recria
para mudar tamanho ou âncora.

**Evidência:** `tests/OverlayAppearanceTest.cpp`, caso
`geometryWaitsForTheCapsuleToHide`, falhou com a ordem antiga (a janela ficou
com 560 de largura depois do `dismiss()`) e passa com a nova (2026-12-01,
plataforma `offscreen`).
