---
name: A barra de rolagem que aparece e some travava a janela
description: o ScrollView do org.kde.desktop tira a largura da barra do conteúdo; com texto que quebra, a barra entrava e saía sem fim (polish infinito).
type: project
category: bug
date: 2026-12-01
---
Página rolável cuja barra aparece e some não pode tirar largura do conteúdo:
a barra é sobreposição, com `leftPadding`/`rightPadding`/`bottomPadding` 0 no
`SurrPage`.

**Problema/Contexto:** a release 0.3.0 não gerou pacote. No teste de
instalação do CI, o `surr-snapshot --exemplos` travou na página Aplicativo e
foi morto 18 min depois (exit 137). Aqui, com Noto Sans, nunca acontecia; no
contêiner do CI (DejaVu Sans, sem o tema do KDE), sempre.

**Causa:** o `ScrollView` do `org.kde.desktop` põe a largura da barra no
`rightPadding` quando ela está visível e é interativa. A barra própria
(`ScrollBarThin`) só aparece quando o conteúdo transborda. Numa altura de
conteúdo bem no limite, o ciclo fecha:

1. o conteúdo transborda e a barra aparece;
2. a largura útil cai 11 px e o texto quebra em mais linhas;
3. a altura muda e a barra some;
4. a largura volta, e o ciclo recomeça.

O `gdb` mostrou a thread principal presa em `QQuickWindowPrivate::polishItems`
→ `QQuickLayout::updatePolish` → quebra de texto do HarfBuzz, sem fim.

**Solução:** padding 0 no `SurrPage`. A barra passa por cima da margem direita
da coluna (1,6 gridUnit), e a largura do conteúdo não depende mais dela.

**Como aplicar:** em rolador com barra que aparece e some, a largura do
conteúdo nunca pode depender da visibilidade da barra. Travamento que só
acontece em outra máquina é métrica de fonte: reproduza com o contêiner do CI
(`gotcha-teste-do-pacote-sem-tema-do-kde.md`).

**Evidência:** `tst_componentes.qml`, caso `barraDeRolagemNaoRoubaLargura`.
Sem a correção, falha com 349 contra 360. No contêiner do CI, antes, a página
Aplicativo dava rc 124 (tempo esgotado). A bisseção tirando cada bloco da
página fazia o travamento sumir, o que é a assinatura de um laço que depende do
tamanho total. Depois da correção, 9 tamanhos de janela × 10 páginas, sem falha
nem aviso.
