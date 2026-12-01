---
name: O surr-snapshot desenha por software; efeito de GPU só aparece no Xvfb
description: offscreen cai no renderizador software (MultiEffect e ShaderEffect somem sem aviso); Xvfb + xcb + llvmpipe mostra a janela de verdade.
type: project
category: gotcha
date: 2026-12-01
---
O `surr-snapshot` com `QT_QPA_PLATFORM=offscreen` usa o renderizador por
software do Qt Quick. Ali `MultiEffect`, `ShaderEffect` e partículas não
desenham nada — e não avisam. Para ver a janela como na sessão, rode o mesmo
binário num Xvfb, com OpenGL por software (llvmpipe):

```
xvfb-run -a -s "-screen 0 1920x1200x24" env QT_QPA_PLATFORM=xcb \
    build-dev/bin/surr-snapshot <pasta> --tema escuro --exemplos --sem-aviso
```

**Problema/Contexto:** com `QSG_INFO=1`, o offscreen imprime
`Warning: fallback to QtQuick software backend.`; no Xvfb, `Creating QRhi with
backend OpenGL … llvmpipe`. O desfoque de vidro da barra de ações só aparece no
segundo.

**Por que importa:** o check `qml` do `verificar.sh` roda no offscreen. Efeito
que depende de GPU precisa degradar para algo legível ali (a barra de ações usa
`GraphicsInfo.api === GraphicsInfo.Software` para ficar quase opaca), e a
conferência visual de efeito precisa do Xvfb, senão se aprova o que não se viu.

**Como aplicar:** brilho difuso se faz com gradiente radial (`Glow.qml`, Shapes),
que sai igual nos dois; blur, sombra de conteúdo arbitrário e shader, só com
recuo explícito para o software. O desfoque do compositor (KWindowEffects) não
aparece em nenhum dos dois: é o KWin que o desenha.

**Evidência:** `QSG_INFO=1 build-dev/bin/surr-snapshot …` (software) e o mesmo
sob `xvfb-run … QT_QPA_PLATFORM=xcb` (OpenGL, llvmpipe), em 2026-12-01.
