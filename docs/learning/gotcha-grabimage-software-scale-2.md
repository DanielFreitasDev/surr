---
name: O grabImage do QtTest, por software em escala 2, guarda só um quarto
description: com QT_QPA_PLATFORM=offscreen e QT_SCALE_FACTOR=2, o grabImage recorta a janela dobrada pelas medidas lógicas; a foto tem o tamanho da escala 1 e mostra o canto de cima à esquerda. Use o tools/design/capture.js.
type: project
category: gotcha
date: 2026-12-02
---
Por software (`QT_QPA_PLATFORM=offscreen`) com `QT_SCALE_FACTOR=2`, o
`grabImage(item)` de um `TestCase` devolve a foto com as medidas **lógicas**
do item, cortada da janela já dobrada: só o quarto de cima à esquerda. Sem
erro e sem aviso.

**Problema/Contexto:** no resumo da mesa de luz da 0.7, 55 pares do
laboratório da cápsula por software em escala 2 saíram idênticos entre o
antes e o depois, inclusive o pronto e o erro da Ilha, cujas cores mudaram.
As fotos tinham 760 × 240, o tamanho da escala 1 (na GPU em escala 2,
1520 × 480), e a cápsula ficava fora delas ou aparecia só uma ponta. O
laboratório dos componentes tinha o mesmo defeito (640 × 300 contra
1280 × 600). O retrato antes e o depois saíram assim; as partes do
`surr-snapshot` (cápsula e janela) não, porque ele fotografa a janela inteira
pelo C++.

**Causa:** o `grabImage` fotografa a janela e corta o retângulo do item
multiplicado pela razão de pixels **da imagem**. Na GPU (xcb no Xvfb), ela
chega com a razão 2 e o corte sai certo. Por software, chega com 1, e o
corte usa as medidas lógicas. Medido num retângulo de 200 × 100 com um
quadrado no canto de baixo: 200 × 100 e sem o quadrado por software, 400 × 200
e com ele na GPU. O `grabToImage` não substitui: desenha o item de novo, fora
da janela, e multiplica o tamanho pedido pela razão (400 × 200 pedidos viraram
800 × 400, nos dois renderizadores).

**Solução:** `tools/design/capture.js` confere o tamanho da foto e, quando não
é o do item vezes `Screen.devicePixelRatio`, fotografa uma moldura vazia na
mesma origem, com posição e tamanho já multiplicados: o corte lógico passa a
cobrir o item inteiro. Em escala 1, nada muda (46 fotos da Ilha e 10 do botão
primário idênticas às de antes da correção); na GPU o tamanho já bate, e a
foto é a do `grabImage`, como antes.

**Como aplicar:** foto de laboratório QML por `qmltestrunner` passa pelo
`Captura.whole(test, item, moldura, Screen.devicePixelRatio)`. Ao ver
imagens iguais onde deveria haver mudança, confira primeiro o tamanho da foto
contra o esperado em pixels de dispositivo.

**Evidência:** `96700d2`; teste mínimo e folha em `build-design/` da 0.7
(fora do git).
