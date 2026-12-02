---
name: Negrito de estado alarga o rótulo e empurra os vizinhos
description: marcar uma pílula engrossava o texto e a alargava 3–4 px numa Flow, empurrando as vizinhas; o ToggleLabel reserva sempre a largura do negrito.
type: project
category: gotcha
date: 2026-12-02
---
Texto que fica em negrito num estado (marcado, selecionado) muda de largura. O
`ToggleLabel.qml` reserva sempre a largura do negrito (`TextMetrics`) e centra
o texto nela; o controle não cresce no clique.

**Problema/Contexto:** "Só favoritos" e os chips de fase da Cápsula ficam em
negrito quando marcados. O negrito é 3–4 px mais largo: a pílula crescia no
clique e, numa `Flow`, empurrava as vizinhas.

**Por que importa:** salto de layout no clique parece defeito e tira o próximo
alvo do lugar. O sistema visual (`docs/design/SISTEMA-VISUAL.md`) pede estados
sem salto.

**Como aplicar:** controle cujo texto muda de peso por estado usa o
`ToggleLabel`. Os negritos de estado da barra lateral, do combo, do segmentado
e do botão ficaram como estavam: largura fixa ou fora de fluxo, não mudam a
posição de ninguém.

**Evidência:** `e58d07e`; teste no `tests/qml/tst_componentes.qml`, provado
vermelho trocando a reserva pela largura do texto regular.
