---
name: O som de início silencia o comecinho da gravação
description: o som sai na caixa e volta pelo microfone; a captura zera o que chega até 380 ms depois de tocar.
type: project
category: decision
date: 2026-12-01
---
**Problema/Contexto:** o pedido exigia sons de início, fim e erro, e que o som
de início **não vazasse** para a gravação. O microfone abre ao mesmo tempo que o
som toca.

**Decisão:** em vez de atrasar a gravação até o som acabar (o usuário perderia
o começo da fala se falasse logo), a captura começa na hora e o que chega até
`FeedbackSounds::startSoundGuardMs()` (130 ms de som + 250 ms de latências de
saída e de captura) vira zero (`AudioEngine::muteUntil`). O som de fim toca
quando a captura já parou. Os sons são sintetizados (sem arquivo de terceiros) e
nascem desligados.

**Alternativas descartadas:** tocar o som e só então abrir o microfone
(atrasaria em ~400 ms cada ditado com os sons ligados); filtrar o som por
correlação (complexo demais para 130 ms).

**Evidência:** microfone virtual cujo monitor recebe a saída dos sons (pior
caso): sem guarda, RMS ~4600 nos primeiros 150 ms; com guarda, zero
(`docs/ENVIRONMENT-FINDINGS.md` §18, F10.1). `SURR_SOUND_GUARD_MS` só existe
para refazer essa medição.
