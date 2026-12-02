---
name: A sombra do KWindowShadow aparece através da parte translúcida da janela
description: o KWin pinta a sombra depois do desfoque e antes da janela; o canto do ladrilho que entra por baixo da barra lateral virava um quadrado escuro. A sombra é zero por dentro da forma da janela, e a lateral sai de uma linha fora do arco.
type: project
category: gotcha
date: 2026-12-02
---
**O que se viu.** Na captura do KWin aninhado (lupa de 8×), cada canto da
esquerda da janela de Configurações tinha um quadrado de 12 × 12 px mais
escuro, nos dois temas (`build-design/f5/sombra-janela/lupa-antes-cantos.png`).

**Por quê.** Os ladrilhos de canto do KWindowShadow entram `radius` px por
baixo da janela, para a sombra aparecer atrás dos cantos arredondados (que são
transparentes). O KWin pinta, nesta ordem: o desfoque atrás da janela, a sombra
dela e a superfície. A barra lateral é translúcida (alfa 0,70 no claro, 0,74 no
escuro, para o desfoque aparecer), então a sombra que continuava por baixo dela
aparecia através dela, cortada reto na borda do ladrilho.

**Correção (`src/ui/WindowShadow.cpp`).** A sombra é multiplicada por
`1 − cobertura da janela`, calculada pela distância até o retângulo
arredondado, com a borda suave do arco por pixel físico: zero por dentro,
inteira por fora. É o que o Breeze faz na decoração dele
(`CompositionMode_DestinationOut`).

**Segunda pegadinha, no mesmo código.** A sombra com deslocamento para baixo
tem o arco de cima mais baixo que o da janela. Se a imagem dos ladrilhos for a
de uma janela mínima de `2r + 1` px, a linha que vira a lateral (1 px, que o
KWin estica) cai **dentro do arco** da camada deslocada, e a lateral sai mais
clara que o certo, engrossando de repente perto do canto de baixo. A janela
mínima precisa de `2r + 1 + deslocamento` de altura, e a linha do meio fica em
`deslocamento + r`.

**Como se garante.** O `WindowShadowTest` monta os oito ladrilhos como o KWin e
compara com a sombra calculada direto para uma janela de 300 × 200, nas escalas
1 e 2 (no máximo 1 nível de diferença). Plantando a linha do meio antiga, a
diferença sobe a 8–10 níveis; tirando a máscara, aparece sombra por baixo da
janela. Os dois ficam vermelhos.

**Aplicabilidade.** Toda sombra de cliente (KWindowShadow) em janela com
alguma parte translúcida, e toda sombra com deslocamento cortada em ladrilhos.
