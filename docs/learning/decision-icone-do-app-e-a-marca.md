---
name: O ícone do app é a marca, desenhado na grade de cada tamanho
description: o quadrado violeta com o microfone branco do banner e da janela, um SVG por tamanho (16, 22, 24, 32 e o escalável de 48) gerado pelo icone.py; o check icone compara.
type: project
category: decision
date: 2026-12-02
---
O ícone do surr é a marca (o quadrado com o gradiente violeta e o microfone
branco, o mesmo do banner e da `BrandMark` da janela), desenhado em cada
tamanho em que o Plasma o pede, com medidas inteiras daquele tamanho.

**Problema/Contexto:** o ícone era um microfone monocromático que saía preto
(`gotcha-icone-do-app-no-plasma.md`). Três desenhos foram vistos lado a lado,
nos dois temas: A, o mesmo traço com a classe `ColorScheme-Text` (segue o tema,
mas é glifo, não ícone de app); B, a marca; C, o microfone violeta sem o
quadrado (fraco no escuro). Ficou o B: é a identidade aprovada, e o banner já o
chama de "o mesmo microfone do app".

**Por que importa:** um SVG só, escalado, borra nos pequenos: com o microfone
na grade de 48, a 22 px cada traço cai em 1,375 px e toda borda reta vira
meia-tinta. Pixels de meia-tinta nos cortes das bordas retas, escalado → na
grade: 16: 12 → 6; 22: 11 → 4; 24: 13 → 4; 32: 11 → 2; 48: 9 → 1.

**Como aplicar:** o desenho mora na tabela `TAMANHOS` do
`tools/design/icone.py`, que recusa borda reta fora do pixel inteiro; nos
pequenos o microfone ocupa mais do quadrado (tamanho óptico). Nunca edite o
`data/icons/` à mão: o check `icone` gera de novo e compara, e o `instala` exige
os quatro tamanhos. Os ícones da bandeja continuam os do Breeze, monocromáticos,
como pede o Plasma.

**Evidência:** `3c67f2b` (gerador, ícones e checks), `b49c04b` (a janela manda
este ícone); provas vermelhas `tools/plano/vermelhos.sh icone instala`.
