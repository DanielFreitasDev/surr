.pragma library
// A foto inteira de um item, em pixels de verdade, pelo grabImage do QtTest.
//
// Por software (QT_QPA_PLATFORM=offscreen) com QT_SCALE_FACTOR=2, o
// grabImage recorta a janela dobrada pelas medidas lógicas do item e devolve
// só o quarto de cima à esquerda: a imagem da janela chega sem a razão de
// pixels. Medido num retângulo de 200 × 100 com um quadrado no canto de baixo:
// 200 × 100 e sem o quadrado por software; 400 × 200 e com ele na GPU (xcb no
// Xvfb). Até 2026-12-02, o laboratório da cápsula e o dos componentes saíam
// assim no retrato por software em escala 2, no antes e no depois.
//
// Quando o tamanho não bate, fotografa `frame`, um Item vazio na mesma origem
// do item, com posição e tamanho já multiplicados pela razão: o recorte lógico
// passa a cobrir o item inteiro na imagem dobrada.
function whole(test, item, frame, dpr) {
    const img = test.grabImage(item)
    if (img.width === Math.round(item.width * dpr))
        return img
    frame.x = item.x * dpr
    frame.y = item.y * dpr
    frame.width = item.width * dpr
    frame.height = item.height * dpr
    return test.grabImage(frame)
}
