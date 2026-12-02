---
name: Capturas para o README — tools/design/readme.sh, no KWin aninhado e na escala 2
description: desde a 0.6 as cinco imagens saem de um comando, no KWin aninhado (texto em cinza), na escala 2 e nos dois temas; a cápsula com fundo transparente, a janela num cartão com o palco. O inkscape ainda confere os SVG.
type: project
category: gotcha
date: 2026-10-28
updated: 2026-12-02
---
Desde a 0.6, as imagens de `docs/assets/` saem de
`tools/design/readme.sh <pasta>` (1 min 18 s), sem tocar na tela nem na sessão:
tudo roda num KWin aninhado na escala 2, e só depois de olhar se copia para
`docs/assets/`.

**Problema/Contexto:** as imagens da 0.4 eram de um Xvfb na escala 1: texto com
a franja de cor do subpixel (78 % dos pixels de uma linha do Histórico com croma
acima de 40), barras da miniatura fora da grade, e só o tema escuro na cápsula.

**Por que importa:** o README é visto em qualquer tela e nos dois temas do
GitHub. Na saída virtual do KWin o texto sai em tons de cinza (ela não informa
subpixel) e fica limpo em qualquer tela.

**Como aplicar:**
- A cápsula sai do próprio QML (`tools/design/tst_readme.qml`), fotografada
  sobre preto e sobre branco; o `readme.py` tira dali o fundo transparente exato
  e recusa a imagem se as duas fotos diferem além do fundo. Por isso a cápsula
  fica parada (`live: false`).
- A janela sai do `surr-snapshot --exemplos --sem-aviso --atalho Pause --segurar`
  (dados inventados), fotografada pelo KWin com a sombra e o desfoque, num cartão
  com o palco atrás. Fundo transparente não serve para ela: a barra lateral é
  translúcida, e a página do GitHub apareceria através dela.
- Nada de dado pessoal: o `surr-snapshot` roda em XDG temporário, e as frases do
  Histórico são inventadas.

**Evidência:** `d3dc805` (o gerador); medidas e alternativas na F6.2 do
`docs/design/PLANO.md`.

## Antes (até a 0.5), preservado

<!-- Migrado do LEARNING.md antigo em 2026-11-30 (plano 0.2, F1.4), com o texto original preservado abaixo. -->

### 2026-10-28 — Capturas para o README: cápsula pelo `--preview`, janela pelo `spectacle -a`

**Categoria:** Pegadinhas de ambiente, dependências ou bibliotecas

**Problema/Contexto:** As imagens de `docs/assets/` precisavam mostrar a cápsula
e a janela reais, sem expor o resto da tela nem nenhum endereço ou chave.

**Solução ou insight:**

- Cápsula: `surr --preview` em segundo plano e `spectacle -b -n -f -o s.png` a
  cada ~1 s. A tela inteira (3 monitores, 5760×1080) fica fora do repositório;
  entra só o recorte de 322×60 com máscara arredondada
  (`magick ... -compose CopyOpacity`), em fundo transparente.
- Janela: `surr --settings` e `spectacle -b -n -a -e` (janela ativa, sem
  decoração). Com o serviço em Groq, o campo *Endereço* nem aparece.
- `inkscape arquivo.svg -o arquivo.png` serve para conferir os SVG antes do
  GitHub. Foi assim que apareceu um gradiente sumindo: numa linha reta a caixa
  tem altura zero, e o gradiente em `objectBoundingBox` não é desenhado. A
  saída é `gradientUnits="userSpaceOnUse"`.

**Por que importa:** No Wayland nenhum programa consegue capturar a tela "por
fora" sem o portal, mas o `spectacle` é do próprio KDE e captura direto.
E o recorte rente é o que impede vazar o conteúdo dos outros monitores.
