---
name: The start sound mutes the beginning of the recording
description: the sound comes out of the speaker and returns through the microphone; the capture zeroes what arrives up to 380 ms after it plays.
type: project
category: decision
date: 2026-12-01
---
**Problem/Context:** the request demanded start, end and error sounds, and that
the start sound **not leak** into the recording. The microphone opens at the
same time the sound plays.

**Decision:** instead of delaying the recording until the sound ends (the user
would lose the beginning of the speech if they spoke right away), the capture
starts immediately and what arrives up to `FeedbackSounds::startSoundGuardMs()`
(130 ms of sound + 250 ms of output and capture latencies) becomes zero
(`AudioEngine::muteUntil`). The end sound plays when the capture has already
stopped. The sounds are synthesized (no third-party file) and are born turned
off.

**Discarded alternatives:** play the sound and only then open the microphone
(it would delay every dictation by ~400 ms with the sounds on); filter the sound
by correlation (too complex for 130 ms).

**Evidence:** a virtual microphone whose monitor receives the sounds' output
(worst case): without the guard, RMS ~4600 in the first 150 ms; with the guard,
zero (`docs/ENVIRONMENT-FINDINGS.md` §18, F10.1). `SURR_SOUND_GUARD_MS` exists
only to redo this measurement.
