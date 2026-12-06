---
name: Medir contraste de texto numa imagem tem quatro armadilhas
description: borda suavizada e franja de subpixel parecem fundo, cópias de brilho parecem texto apagado e um piscar pega a fase apagada; o tst_contraste.qml contorna as quatro.
type: project
category: gotcha
date: 2026-12-02
updated: 2026-12-02
---
Contraste de texto medido em imagem compara a cor declarada do texto com o que
está desenhado atrás dele, fileira por fileira; o fundo de cada fileira é a
mediana dos pixels a até 5 % da maior razão tinta × pixel, não o pior pixel.

**Problema/Contexto:** o `tools/capsulas/tst_contraste.qml` mede 10 estilos × 2
temas × 4 papéis de parede × as fases com texto, por software e na GPU (1552
medidas). As armadilhas, todas no cabeçalho da ferramenta:
1. o pior pixel de um grupo é a borda suavizada da letra, não o fundo;
2. uma fileira quase toda de traço (o "INIT" em negrito) dá a franja de
   subpixel no lugar do corpo;
3. o brilho do Neon e do Terminal gera cópias do texto que parecem texto
   apagado: mede-se só a mais opaca de cada grupo;
4. um piscar pode ser fotografado na fase apagada: mede-se a cena parada,
   como a miniatura.

**Por que importa:** sem isso, a ferramenta reprova estilos certos ou aprova
errados. Com isso, achou um defeito real: no Terminal claro, a linha do cristal
escurecia a fileira e as etiquetas ficavam a 4,3–4,4:1.

**Como aplicar:** medida de contraste a partir de imagem usa a ferramenta ou o
mesmo método. A tabela medida está no `docs/design/SISTEMA-VISUAL.md`. Meça
na GPU e por software: o vidro translúcido sai mais escuro na GPU sobre papel
escuro (o sinal do aviso no Vidro claro deu 3,08:1 por software e 2,69:1 na
GPU, sobre o papel preto).

**Evidência:** `4cab75b` (a ferramenta), `723001b` (o Terminal corrigido,
provado vermelho com ela), `3b68ab3` (o Vidro, achado só na GPU).
