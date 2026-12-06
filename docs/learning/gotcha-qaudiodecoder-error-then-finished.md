---
name: QAudioDecoder can report an error and then "finished" for the same file
description: the two signals fired plan B (ffmpeg) twice and the second killed the first process.
type: project
category: gotcha
date: 2026-12-01
---
**Problem/Context:** transcribing an `.mp3` that was not audio printed
`QProcess: Destroyed while process ("/usr/bin/ffmpeg") is still running` and
exited with code 0.

**Cause:** with Qt Multimedia's FFmpeg backend, `QAudioDecoder` emits `error`
and then `finished` for the same file. Both paths called plan B, and the second
destroyed the first's `QProcess`.

**Solution:** on entering plan B, the decoder is disconnected and stopped, and an
`ffmpeg` already running is not replaced (`AudioFileDecoder::runFfmpeg`).

**How to apply:** with `QAudioDecoder`, treat `error` and `finished` as mutually
exclusive on your own.

**Evidence:** `surr --transcribe junk.mp3` now exits 1 with "Could not read the
audio from this file." (F9.5).
