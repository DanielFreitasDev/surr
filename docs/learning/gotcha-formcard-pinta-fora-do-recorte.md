---
name: O cartão do FormCard pinta por cima do rodapé, mesmo com clip
description: o ShadowedRectangle do Kirigami Addons ignora o clip da área rolável; layer.enabled na página corta de verdade.
type: project
category: gotcha
date: 2026-11-30
---
**Problema/Contexto:** na janela nova (Kirigami + FormCard), rolando uma página
em 760×520, o cartão rolado para fora aparecia **por cima** do rodapé com OK,
Aplicar e Cancelar.

**Causa:** o fundo do `FormCard` é um `ShadowedRectangle`, desenhado por um nó
próprio do scene graph que não respeita o `clip` do `ScrollView` nem o do
`Loader`. Medido nos dois renderizadores (RHI e software) pelo `surr-snapshot`.

**Solução:** `layer.enabled: true` na página (`SurrPage.qml`) — a camada vira
uma textura recortada na borda da página —, mais `clip` no `Loader` e um fundo
opaco atrás do rodapé (`z` acima da página).

**Como aplicar:** página nova herda de `SurrPage` e ganha isso de graça. Ao
mexer no rodapé, confira no instantâneo de 760×520 rolado.

**Evidência:** antes e depois no `surr-snapshot --tamanho 760x520`
(`docs/plano/EVIDENCIAS.md`, F2.4).

**Nota de 2026-12-01:** o FormCard saiu da janela (ver
`decision-janela-com-visual-proprio.md`), mas o `Card.qml` novo usa o mesmo
`Kirigami.ShadowedRectangle`, então a camada da página (`SurrPage.qml`)
continua, pelo mesmo motivo. Não foi remedido sem ela; a barra de ações agora
flutua por cima da página, o que esconderia um vazamento no rodapé — confira
também as bordas laterais se um dia tirar a camada.
