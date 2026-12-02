---
name: O media-record-symbolic do Breeze é colorido e não segue o tema por software
description: é um link para o media-record vermelho, sem classe ColorScheme; só o tingimento por shader o recolore, que o renderizador por software não tem. O PageGlyph desenha o disco.
type: project
category: gotcha
date: 2026-12-02
---
O `media-record-symbolic` do Breeze não é recolorido ao rasterizar: é um link
para o `media-record.svg`, com o vermelho `#da4453` gravado e sem a classe de
cor do tema. O `Kirigami.Icon` com `color` só o tinge por shader (`isMask`),
que o renderizador por software não tem.

**Problema/Contexto:** o ponto da página Cápsula (barra lateral e cabeçalho)
saía vermelho por software, e vermelho sobre laranja no quadrado do cabeçalho
(A14 do `docs/design/PLANO.md`). Na GPU parecia certo.

**Por que importa:** o `surr-snapshot`, o `verificar.sh` e o teste do pacote
desenham por software; um ícone que só fica certo na GPU engana a prova.

**Como aplicar:** o `PageGlyph.qml` usa o ícone do tema e, para esse ponto,
desenha o mesmo disco (raio 6 em 16, diâmetro par) na cor pedida. Ícone novo de
página ou de linha se confere por software e na GPU
(`tools/design/retrato.sh`); ícone colorido do tema passa pelo `PageGlyph`.

**Evidência:** `645e4b6`; `ls -la /usr/share/icons/breeze/actions/16/media-record-symbolic.svg`
→ `media-record.svg` (Breeze desta máquina, 2026-12-02).
