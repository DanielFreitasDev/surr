---
name: O brilho que segue o mouse aparecia cortado num quadrado
description: um recorte retangular (clip) ou uma forma que acaba antes do gradiente zerar deixa borda reta no brilho; desenhe o gradiente com a forma exata e deixe-o zerar dentro dela. Vale para o recorte da página (o brilho do cabeçalho mora na janela).
type: project
category: bug
date: 2026-12-01
updated: 2026-12-02
---
Brilho nunca é recortado por `clip` nem desenhado numa forma que acaba antes de
o gradiente chegar a zero: as duas coisas deixam uma borda reta visível.

**Problema/Contexto:** nos cartões da página Transcrição, com o mouse perto da
borda, o brilho que segue o ponteiro mostrava um "quadrado" (captura do Daniel
em 2026-12-01).

**Causa:** o brilho (um gradiente radial num quadrado) ficava dentro de um
`Item { clip: true }` 6 px para dentro da borda, para não encostar nos cantos
arredondados. Perto da borda, o corte reto aparecia. Nos pixels da captura, a
cor do cartão (`201f31`) saltava direto para o brilho (`32415b`) entre uma
linha e a de baixo.

**Solução:** o `Spotlight.qml` desenha o brilho com a forma do próprio cartão
(`PathRectangle` com `radius`), e o gradiente radial centrado no mouse se apaga
sozinho. A borda acende num anel: dois retângulos arredondados no mesmo
`ShapePath`, com `fillRule: ShapePath.OddEvenFill`. Funciona igual por
software.

**A mesma armadilha em brilho elíptico:** um `RadialGradient` circular dentro
de uma pílula ou elipse achatada acaba antes de zerar nas bordas de cima e de
baixo. A aura da cápsula Aurora mostrava essa faixa reta. A saída é desenhar o
gradiente num quadrado, com `centerRadius` igual a meio lado (zera no círculo
inscrito), e achatar com `transform: Scale`.

**O recorte pode ser de um pai, e o fundo continua atrás dele:** o brilho
atrás do ícone do cabeçalho de cada página (2,4 vezes o quadrado) passava da
borda de cima da página, que recorta tudo (`clip` e `layer.enabled` no
`SurrPage`, por causa da sombra dos cartões). A aurora e a grade continuam por
trás da faixa de título, então o corte era uma reta no meio do fundo (degrau
de 10,6 níveis no escuro e 14,7 no claro; revisão "olho fresco" da 0.7). A
saída foi a página informar o centro e o diâmetro (`glowCenter`, `glowSize`)
e a janela desenhar o brilho atrás dela, fora do recorte, junto da aurora,
acompanhando a entrada e a rolagem (1,6 e 2,0 níveis). Menor, o brilho
cabia, mas virava um contorno; descido, uma sombra colorida.

**Como aplicar:** brilho é gradiente que termina em alfa 0 dentro da forma
onde é desenhado e de todo pai que recorta. Se o fundo continua além do
recorte, desenhe o brilho na camada do fundo. Para conferir, amplie os
pixels na borda do brilho.

**Evidência:** `tst_componentes.qml`, caso
`brilhoChegaNaBordaERespeitaOCanto`. Ele fica vermelho com o recorte de 6 px
(lia 0 logo abaixo da borda) e com cantos retos (lia 0,996 fora do canto).
O do cabeçalho: `7ba3816`, caso `brilhoDoCabecalhoSegueOIcone`, e as
alternativas em `build-design/f7/brilho/`.
