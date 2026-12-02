---
name: A cápsula desenha em cada tamanho, em pixels inteiros, nunca com scale
description: o Loader ampliava o desenho pronto (0,85 e 1,2) e as miniaturas usavam transform Scale, tirando as barras da grade; agora cada estilo desenha em unit com px(), e o teste exige designWidth/designHeight.
type: project
category: decision
date: 2026-12-02
---
Cada estilo da cápsula desenha no tamanho pedido: toda medida passa por `px()`
(pixels inteiros na escala `unit`), e nem o `CapsuleView`, nem o palco, nem a
galeria ampliam o desenho pronto. A galeria e o palco passam o `unit` deles.

**Problema/Contexto:** os tamanhos Pequena (0,85) e Grande (1,2) eram o desenho
Médio ampliado pelo `scale` do `Loader`, e as miniaturas usavam
`transform: Scale` (A02–A04 do `docs/design/PLANO.md`). Medido na Clássica, na
linha do meio das barras: no Grande, larguras 3, 4, 4, 4, 3, 3… e passos 7, 7,
7, 8… → 4 em todas e passo 8; no Pequeno, 3, 3, 2, 2… e passos 5, 6, 5… → 3 e
6. Na miniatura da imagem do README da 0.4: larguras 3, 3, 4, 3… e passos 5, 5,
6, 5… → 18 barras de 6 px a cada 12 px na escala 2.

**Por que importa:** "sem pixelamento" é critério de aceite do refino. A franja
colorida do texto em 1:1 é o subpixel do sistema e segue a configuração dele; o
defeito era o texto e a geometria escalados depois de desenhados.

**Como aplicar:** estilo novo declara `designWidth`/`designHeight` e desenha
tudo com `px()`; nada de `scale` nem `transform: Scale` na cápsula ou na
miniatura. O teste das medidas inteiras (`tests/qml/tst_capsulas.qml`) exige os
dois de todo estilo.

**Evidência:** `0e08cb8` (`unit` e `px()` no contrato), `ed0cbed` (Clássica,
medidas acima), `e8b76b0` (sai o recurso provisório; teste vermelho zerando a
largura da Clássica).
