---
name: Capturas para o README: cápsula pelo --preview, janela pelo spectacle -a
description: cápsula pelo surr --preview com spectacle -f recortado; janela com spectacle -a; inkscape confere os SVG antes do GitHub.
type: project
category: gotcha
date: 2026-10-28
---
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
