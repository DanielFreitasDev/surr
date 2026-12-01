---
name: O QAudioDecoder pode avisar erro e depois "terminou" do mesmo arquivo
description: os dois sinais disparavam o plano B (ffmpeg) duas vezes e o segundo matava o primeiro processo.
type: project
category: gotcha
date: 2026-12-01
---
**Problema/Contexto:** transcrever um `.mp3` que não era áudio imprimia
`QProcess: Destroyed while process ("/usr/bin/ffmpeg") is still running` e
saía com código 0.

**Causa:** com o backend FFmpeg do Qt Multimedia, o `QAudioDecoder` emite
`error` e, em seguida, `finished` para o mesmo arquivo. Os dois caminhos
chamavam o plano B, e o segundo apagava o `QProcess` do primeiro.

**Solução:** ao entrar no plano B, o decoder é desconectado e parado, e um
`ffmpeg` já rodando não é substituído (`AudioFileDecoder::runFfmpeg`).

**Como aplicar:** com o `QAudioDecoder`, trate `error` e `finished` como
mutuamente exclusivos por conta própria.

**Evidência:** `surr --transcribe lixo.mp3` passou a sair 1 com "Não foi
possível ler o áudio deste arquivo." (F9.5).
