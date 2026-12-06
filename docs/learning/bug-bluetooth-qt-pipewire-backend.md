---
name: The Bluetooth headset microphone vanished from the list: Qt's PipeWire backend is to blame
description: Qt's PipeWire backend hides the bluez_input loopback; surr forces QT_AUDIO_BACKEND=pulseaudio and only says "recording" on the first non-zero sample.
type: project
category: bug
date: 2026-10-28
---
<!-- Migrated from the old LEARNING.md on 2026-11-30 (plan 0.2, F1.4), with the original text preserved below. -->

### 2026-10-28 — The Bluetooth headset microphone vanished from the list: Qt's PipeWire backend is to blame

**Category:** Bugs and solutions

**Problem/Context:** On a Kubuntu 26.04 just like this one, a user's Bluetooth
headset was not recognized as a microphone. The initial suspicion ("surr only
accepts USB and P2") does not hold: `AudioEngine` filters nothing, it uses
whatever `QMediaDevices` lists. The one doing the filtering was Qt itself.

WirePlumber 0.5.13 gives every Bluetooth headset a microphone that exists even
in A2DP (the profile with no microphone): a `bluez_input.*` loopback, and when
someone records from it, the headset switches to HFP within 500 ms. But Qt
6.10's **native PipeWire** backend — the default, with no warning — only lists
a node after reading its formats, and that loopback, with nothing connected
behind it, never answers. The headset disappears from the list; without
recording from it, the switch to HFP never happens. A chicken-and-egg problem.

Reproduced without a headset, with a `pw-loopback` like the one in `bluez.lua`
(command and output in `docs/ENVIRONMENT-FINDINGS.md` §15): the
`qt.multimedia.pipewire.registry` log shows the node arriving, and the list
does not include it.

**Solution or insight:** `AudioRecorder::selectAudioBackend()` sets
`QT_AUDIO_BACKEND=pulseaudio` before the `QApplication` — in every mode,
because the settings window also lists microphones. PulseAudio is served by
`pipewire-pulse`, lists the loopback, and the ids (`node.name`) are the same,
so the microphone saved by someone who already used surr remains valid. Whoever
already set the variable in the environment decides. Verified: the list now
includes the simulated headset, recording comes from it through a
`Stream/Input/Audio` (what `autoswitch-bluetooth-profile.lua` watches), and
`--settings` opened from the tray inherits `QT_AUDIO_BACKEND=pulseaudio`.

Later, with a real Galaxy Buds2 Pro: the native backend indeed does not list
it, PulseAudio does, and the switch to HFP happens by itself. But every
dictation starts with **~1.1 s of exact zeros** (the profile switch), and
`AudioEngine` considered the capture live at the first buffer — the capsule
said "recording" and the speech in that stretch was lost. "Live" became the
first non-zero sample, capped at 2.5 s (`kLiveFallbackMs`) so a mute
microphone does not trap the cycle in "Preparing". A wired microphone also
opens with ~210 ms of zeros and none afterwards, so it only gains 0.2 s of
"Preparing" — which is the stretch where nothing was being captured anyway.

**Why it matters:** There is no error anywhere — the device simply does not
exist for the app. And "the first buffer arrived" does not mean "the
microphone is listening": exact zero is the signature of something that is not
yet delivering audio, because a real microphone always has noise. And it does
not show up on any machine without a Bluetooth headset, like the two where surr
was developed. To imitate a device you do not have, build the node with the
same properties WirePlumber builds (the script is in
`/usr/share/wireplumber/scripts/`) and compare the two backends with
`QT_AUDIO_BACKEND`.
