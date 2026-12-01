---
name: O brilho que segue o mouse aparecia cortado num quadrado
description: um recorte retangular (clip) ou uma forma que acaba antes do gradiente zerar deixa borda reta no brilho; desenhe o gradiente com a forma exata e deixe-o zerar dentro dela.
type: project
category: bug
date: 2026-12-01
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

**Como aplicar:** brilho é gradiente que termina em alfa 0 dentro da forma
onde é desenhado. Para conferir, amplie os pixels na borda do brilho.

**Evidência:** `tst_componentes.qml`, caso
`brilhoChegaNaBordaERespeitaOCanto`. Ele fica vermelho com o recorte de 6 px
(lia 0 logo abaixo da borda) e com cantos retos (lia 0,996 fora do canto).
