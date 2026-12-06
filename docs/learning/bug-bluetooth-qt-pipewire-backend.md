---
name: O microfone do fone Bluetooth sumia da lista: culpa do backend PipeWire do Qt
description: o backend PipeWire do Qt esconde o loopback bluez_input; o surr força QT_AUDIO_BACKEND=pulseaudio e só diz "gravando" na 1ª amostra não nula.
type: project
category: bug
date: 2026-10-28
---
<!-- Migrado do LEARNING.md antigo em 2026-11-30 (plano 0.2, F1.4), com o texto original preservado abaixo. -->

### 2026-10-28 — O microfone do fone Bluetooth sumia da lista: culpa do backend PipeWire do Qt

**Categoria:** Bugs e soluções

**Problema/Contexto:** Num Kubuntu 26.04 igual a este, o fone Bluetooth de um
usuário não era reconhecido como microfone. A suspeita inicial ("o surr só
aceita USB e P2") não se sustenta: o `AudioEngine` não filtra nada, usa o que o
`QMediaDevices` lista. Quem filtrava era o próprio Qt.

O WirePlumber 0.5.13 dá a todo fone Bluetooth um microfone que existe mesmo em
A2DP (perfil sem microfone): um loopback `bluez_input.*`, e quando alguém grava
dele, o fone troca para HFP em 500 ms. Só que o backend **PipeWire nativo** do
Qt 6.10 — o padrão, sem aviso — só lista um nó depois de ler os formatos dele,
e esse loopback sem nada ligado atrás nunca responde. O fone some da lista;
sem gravar dele, a troca para HFP nunca acontece. Um ovo e galinha.

Reproduzido sem fone, com um `pw-loopback` igual ao do `bluez.lua` (comando e
saída em `docs/ENVIRONMENT-FINDINGS.md` §15): o log
`qt.multimedia.pipewire.registry` mostra o nó chegando, e a lista não o traz.

**Solução ou insight:** `AudioRecorder::selectAudioBackend()` põe
`QT_AUDIO_BACKEND=pulseaudio` antes do `QApplication` — em todos os modos,
porque a janela de configurações também lista microfones. O PulseAudio é
servido pelo `pipewire-pulse`, lista o loopback, e os ids (`node.name`) são os
mesmos, então o microfone salvo de quem já usava continua valendo. Quem já
definiu a variável no ambiente decide. Verificado: a lista passa a trazer o
fone simulado, a gravação sai dele por um `Stream/Input/Audio` (o que o
`autoswitch-bluetooth-profile.lua` vigia), e o `--settings` aberto pela
bandeja herda `QT_AUDIO_BACKEND=pulseaudio`.

Depois, com um Galaxy Buds2 Pro de verdade: o backend nativo de fato não o
lista, o PulseAudio lista, e a troca para HFP acontece sozinha. Mas cada ditado
começa com **~1,1 s de zeros exatos** (a troca de perfil), e o `AudioEngine`
dava a captura por viva no primeiro buffer — a cápsula dizia "gravando" e a
fala desse trecho se perdia. O "vivo" passou a ser a primeira amostra
diferente de zero, com teto de 2,5 s (`kLiveFallbackMs`) para um microfone mudo
não prender o ciclo em "Preparando". Microfone com fio também abre com ~210 ms
de zeros e nenhum depois, então ele só ganha 0,2 s de "Preparando" — que é o
trecho em que nada era captado mesmo.

**Por que importa:** Não há erro em lugar nenhum — o dispositivo
simplesmente não existe para o app. E "o primeiro buffer chegou" não quer dizer
"o microfone está ouvindo": zero exato é a assinatura de quem ainda não
entrega áudio, porque microfone de verdade sempre tem ruído. E não aparece em nenhuma máquina sem fone
Bluetooth, como as duas em que o surr foi desenvolvido. Para imitar um
dispositivo que não se tem, monte o nó com as mesmas propriedades que o
WirePlumber monta (o script está em `/usr/share/wireplumber/scripts/`) e
compare os dois backends com `QT_AUDIO_BACKEND`.
