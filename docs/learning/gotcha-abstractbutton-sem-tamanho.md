---
name: T.AbstractButton não tira tamanho do conteúdo
description: botão sobre QtQuick.Templates sem implicitWidth/implicitHeight nasce 0 × 0, sem aviso; os chips "Fixar uma fase" da Cápsula ficaram invisíveis da 0.4 à 0.6.
type: project
category: gotcha
date: 2026-12-02
---
Componente que herda de `T.AbstractButton` (QtQuick.Templates) declara
`implicitWidth` e `implicitHeight` a partir do conteúdo e das margens. O
template não faz isso: é papel do estilo, e a janela não usa estilo nenhum.

**Problema/Contexto:** desde os dez estilos (`a117929`, 0.4), os chips que fixam
uma fase no palco da página Cápsula (Ciclo, Gravando, Transcrevendo…) mediam
0 × 0. Ficava uma faixa vazia entre o palco e "Estilo". Nenhum aviso do QML,
nenhum teste falhava; só a imagem mostrava (A17 do `docs/design/PLANO.md`).

**Por que importa:** a janela tem visual próprio sobre os templates
(`decision-janela-com-visual-proprio.md`); todo controle novo herda de um, e o
defeito é silencioso.

**Como aplicar:** veja o `Chip.qml` (`implicitWidth: row.implicitWidth +
margens`). Controle novo se confere no instantâneo (`surr-snapshot`), não só no
teste.

**Evidência:** `b53980e`; a pílula "Só favoritos", feita do mesmo jeito,
sempre apareceu porque já declarava o tamanho.
