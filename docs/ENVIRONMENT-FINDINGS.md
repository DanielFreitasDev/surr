# Findings measured in this environment

Kubuntu 26.04.1 · Plasma 6.6.6 · KWin 6.6.6 · Wayland · Qt 6.10.2 · KF6 6.24.0

The machine the measurements ran on, piece by piece and with versions: §20.

Measurements made with `surr-probe` and D-Bus introspection, not assumed.

## 1. Global shortcut: the GlobalShortcuts portal is viable (decision made)

The previous app (`sussurro`) used KGlobalAccel over D-Bus and left it on record
that one thing had to be measured before migrating to the portal: *whether
`Deactivated` reliably arrives when the key is released*. Measured:

```
[BindShortcuts] ok, 1 shortcut(s):
    id=dictate  description="Hold to dictate"  trigger="Pause"

  ACTIVATED   id=dictate  ts=0  (#1)
  DEACTIVATED id=dictate  ts=0
       Activated received while held: 1
       Time held: 1077 ms (local) / -1 ms (portal timestamps)
```

Conclusions:

- **`Deactivated` arrives on release.** Push-to-talk through the portal works.
  → The portal is the main path, as requirement 6 asks.
- **`preferred_trigger: "Pause"` was accepted** and came back as
  `trigger_description = "Pause"`. Format of the Freedesktop Shortcuts spec:
  xkbcommon keysym name without the `XKB_KEY_` prefix, case-sensitive.
- **Auto-repeat does not leak to the portal**: 1.08 s held produced exactly **1**
  `Activated`. KWin forwards repeat through `globalShortcutRepeated`, which the
  portal does not pass on.
- **`BindShortcuts` did not open a dialog** on this machine.

## 2. The portal timestamps are ZERO — they cannot be used to measure time

`Activated` and `Deactivated` both arrived with `ts=0` on this KDE build. The
spec says monotonic microseconds, but here the value is useless.

**Mandatory consequence:** the duration of the held key — which is the "too
short" criterion — has to be measured with a local `QElapsedTimer`. Trusting the
portal timestamp would make every dictation read as duration zero and be
discarded. The code crosses the two and prefers the local one when the portal's
is implausible.

## 3. `org.freedesktop.host.portal.Registry` lives on the main object

There is no `/org/freedesktop/host/portal/Registry`. The interface is at
`/org/freedesktop/portal/desktop`:

```
Object does not exist at path "/org/freedesktop/host/portal/Registry"
```

`Register(app_id, options)` has to be the **first** call to the portal and can
only be made once. Without it the app_id comes from the systemd scope of
whoever launched the process — that is how the previous app's permission ended
up under `org.kde.konsole`.

The app_id needs at least three dot-separated elements; `surr` alone would be
refused. Hence `br.com.cepify.Surr`.

## 4. The Pause key was taken by the previous app

```
isGlobalShortcutAvailable(Key_Pause) → (false,)
/component/sussurro  isActive()      → (true,)
```

Resolved by ending the process and moving
`~/.config/autostart/sussurro.desktop` to
`~/.config/autostart-disabled-by-surr/`. Reversible.

## 5. This machine requires a proxy — and the autostart does not inherit it

```
kioslaverc: ProxyType=1
            httpProxy=http://127.0.0.1 3128     ← space, not colon
env:        http_proxy=http://127.0.0.1:3128    ← comes from .zshrc
```

KDE's autostart does **not** run `.zshrc`. From the terminal the network works,
from the session it does not. The proxy has to be resolved from the KDE
configuration, not only from the environment. Mandatory test:

```bash
env -u http_proxy -u https_proxy -u all_proxy ./surr
```

## 6. No microphone offers 16 kHz mono natively

| Device | Native format |
|---|---|
| Samsung USB-C (default) | s16le 2ch 48000 Hz |
| Logitech C925e | s16le 2ch 32000 Hz |
| Intel analog | s32le 2ch 48000 Hz |

All are integer multiples of 16 kHz (48/16 = 3, 32/16 = 2), so the conversion is
integer decimation after a low-pass — an arbitrary-ratio resampler is not needed
for the hardware present.

## 7. Shell trap when testing

`pkill -f "pattern"` matches the **invoking shell itself** and kills it (exit
144). It happened here while trying to end the probe. Use `pgrep -x` and skip
`$$`/`$PPID`. The sussurro `LEARNING.md` already documented exactly this.

## 8. `Registry.Register` requires an installed `.desktop` AND a resolvable `Exec`

```
[Registry] Could not register app ID: App info not found for 'br.com.cepify.Surr'
```

Two conditions, both necessary:

1. `~/.local/share/applications/<app_id>.desktop` must exist (or be in
   `XDG_DATA_DIRS`).
2. The `Exec` binary must **exist in `PATH`**.

The second was isolated by bisection: an identical `.desktop` with `Exec=surr`
(binary not yet installed) is invisible to GIO; swapping in an `Exec` that
resolves, the same file is found immediately.

```
Exec=surr           → Gio.DesktopAppInfo.new(...) returns NULL
Exec=/usr/bin/true  → returns "Surr"
```

Capital letters in the name are not a problem (`org.gnome.Meld.desktop` is
found).

**Practical consequence:** `Registry.Register` — and therefore the correct
persistence of the paste permission under the right app_id — only works after
`surr` is installed. Running straight from the build folder without installing,
the app_id falls into the systemd scope of whoever launched the process (that is
how the previous app's permission ended up under `org.kde.konsole`).

## 9. The delivery chain works end to end (validated)

`surr-probe-paste` ran the complete sequence and the text appeared on its own at
the cursor in Kate:

```
[Registry] app_id = br.com.cepify.Surr
[Token] existing restore_token found
[Token] new restore_token saved (single use — always replace)
RemoteDesktop session started; keyboard= true clipboard= true
EIS connected
virtual keyboard READY
[Clipboard] selection published by the portal.
[EIS] Ctrl+V sent.
```

Contents of the Kate file afterwards, saved over D-Bus for an objective check:

```
Clique nesta linha e deixe o cursor aqui:

Esse texto foi escrito usando o Surr
Acentuação: ação, coração, português, ãõ, ç, áéíóú
Símbolos e emoji: — ½ € 🎤 ✅
```

And the clipboard, checked from outside with `wl-paste`, still held the same
text and offered the five declared MIME types.

### The risk this removes

1. **Clipboard without focus.** This was the biggest risk: a native Wayland
   client needs an input serial from a focused surface to call
   `wl_data_device.set_selection`. surr's capsule is a layer-shell with no
   focus, so `QClipboard::setText()` would be dropped **silently** and Ctrl+V
   would paste the previous content. `org.freedesktop.portal.Clipboard`, tied to
   the RemoteDesktop session, has no such requirement — and it works.
2. **Unicode.** Accents, cedilla, tilde, em dash, ½, € and emoji survived intact.
   It is the argument in favor of pasting instead of typing key by key.
3. **Persistence.** `Start` did not open a dialog: the stored `restore_token`
   was accepted and rotated. The user authorizes once.
4. **EIS injection.** `ConnectToEIS` + libei delivered Ctrl+V to the focused
   application, with no `xdotool`, no XTEST, no `/dev/uinput`, no `ydotool`.

## 10. Trace of a complete cycle (instrumented)

With `QT_LOGGING_RULES="surr.*.debug=true"`, a real dictation produces:

```
Activated received: id="dictate" ... keyDown= false
capture started, cycle 1
Deactivated received: id="dictate" ... keyDown= true
capture ended, 2.02494 s
transcription sent "groq" "whisper-large-v3-turbo" 64842 bytes
transcription finished "groq" 840 ms 25 characters
selection published, 25 characters
selection transfer "text/plain;charset=utf-8" ok
```

Exactly **one** `Activated` and **one** `Deactivated` per dictation. The last
line is the portal reporting that someone read the selection — that is, the paste
actually consumed the text.

Note what the log does **not** have: neither the transcribed text, nor audio
samples, nor key, nor token. Only counts, durations and codes.

## 11. `pgrep -f` takes down the shell itself — again

It happened twice in this session (exit 144), the second time already knowing the
risk. The safe form:

```bash
for pid in $(pgrep -x surr); do
  [ "$pid" = "$$" ] && continue
  [ "$pid" = "$PPID" ] && continue
  kill -TERM "$pid"
done
```

## 12. Two instances in the process list are the correct behavior

`pgrep -xc surr` returning 2 is usually the daemon **plus** the settings window
(`surr --settings`), which runs in a separate process on purpose. Check the
command line before concluding that the single instance failed.

## 13. `QCursor::pos()` returns (0,0) on Wayland

Measured, with three monitors side by side (DP-1 at x=0, DP-3 at x=1920, DP-2 at
x=3840):

```
surr.ui: cursor at QPoint(0,0) -> screen "DP-1" QRect(0,0 1920x1080)
```

The compositor **does not expose the global pointer position** to clients — it is
a Wayland privacy boundary, not a Qt bug. Any "the screen where the cursor is"
heuristic based on `QCursor::pos()` always points to the first screen, and the
capsule gets stuck on it.

### What works on Plasma

```
gdbus call --session --dest org.kde.KWin --object-path /KWin \
  --method org.kde.KWin.activeOutputName
→ ('DP-2',)
```

The names match `QScreen::name()`. The call is made **asynchronously** — a
blocking call would run a nested event loop and could reorder the portal's
press/release signals. The answer is local and arrives in a few milliseconds,
long before the ~140 ms the microphone takes to deliver the first sample, so the
capsule is not perceptibly delayed.

### And the layer-shell output is chosen at surface creation

`setScreen()` on an already created window moves nothing: the output goes into
`get_layer_surface()`. To switch monitors the surface has to be destroyed
(`QWindow::destroy()`) and `show()` left to recreate it on the right output.

Careful with `setWantsToBeOnActiveScreen(true)`: in that mode LayerShellQt passes
a **null** output and lets the compositor decide, ignoring the explicit
`setScreen()`. To pick the screen yourself, it has to be `false`.

---

## 14. The self-hosted Whisper server is back, and transcribes (2026-09-01)

Finding no. 2 of the *Accepted limitations* in `ACCEPTANCE.md` said the
self-hosted server was down (Cloudflare 1033) and that the live test was
blocked. That is no longer true.

```
$ curl -s https://<server>/health
{"status":"ok","model":"whisper-large-v3-turbo","backend":"faster-whisper/ctranslate2",
 "device":"cuda:0","compute_type":"int8_float16","batch_size":16,"queue_depth":0,
 "uptime_s":6479.6}
```

### Synthetic speech, so as not to depend on someone speaking into the microphone

`espeak-ng` is not in `PATH`, but the library is — speech-dispatcher uses it
(`/usr/lib/speech-dispatcher-modules/sd_espeak-ng`). It can be synthesized
straight to WAV, through `ctypes`, without playing any audio in the session:
`espeak_Initialize(AUDIO_OUTPUT_SYNCHRONOUS, ...)` returns the rate and
`espeak_SetSynthCallback` delivers the 16-bit PCM. It produced a 22050 Hz mono
WAV, 6.85 s.

### surr's path, end to end

```
$ surr-probe-transcribe fala.wav cepify
Provider: Self-hosted Whisper — configured: yes
=== TRANSCRIPTION OK ===
  model ...... whisper-large-v3-turbo
  latency .... 1179 ms
  audio ...... 302062 bytes
  text ....... "testando o ditado por voz do surto no servidor whisper próprio
                da CPF em Fortaleza."
```

1179 ms for 6.85 s of audio. The errors come from espeak's robotic voice, not
from the server — and they are exactly what the *Vocabulary* field exists to
correct:

```
without hotwords ... "... da CPF em Fortaleza."
with hotwords ...... "... da Cepify em Fortaleza."
        (-F "hotwords=surr, Cepify, Fortaleza")
```

### The `USO.md` contract matches what `CepifyProvider` sends

`POST <base>/v1/audio/transcriptions`, `Authorization: Bearer`, `model` =
`whisper-large-v3-turbo`, 100 MB cap checked before sending, `language` omitted
when empty (never blank), `hotwords` and `prompt` as extra fields. The mandatory
`User-Agent` goes as `surr/<version>` — Cloudflare's protection returns 403 for
any UA starting with `OpenAI/`, and the 200 above is the proof that ours passes.

Two things from `USO.md` that surr deliberately does **not** use: `stream=true`
(it serves audio above ~1 h; dictation lasts seconds) and `/health` —
`CepifyProvider::healthUrl()` exists and is covered by the unit test, but no
application path calls it. *Test connection* sends a real transcription, which
proves more than `/health`: credential, multipart and reading the response.

---

## 15. Qt 6.10's PipeWire backend hides the Bluetooth headset microphone (2026-10-28)

Usage report: on a Kubuntu 26.04 like this one, a Bluetooth headset's microphone
did not appear in surr. This machine has no Bluetooth headset, so the headset
was imitated with the same loopback WirePlumber 0.5.13 creates in
`/usr/share/wireplumber/scripts/monitors/bluez.lua`
(`CreateDeviceLoopbackSource`): an always-present `Audio/Source` whose capture
points to the internal node of the HFP profile — which, with the headset in
A2DP, does not exist.

```bash
pw-loopback -n surr_teste_bt \
  --capture-props='node.name=surr_teste_capture_internal media.class=Stream/Input/Audio/Internal node.passive=true node.dont-fallback=true node.linger=true target.object=nao_existe audio.channels=1 audio.position=[MONO] stream.dont-remix=true' \
  --playback-props='node.name=surr_teste_bt_input node.description=FoneBT_simulado media.class=Audio/Source node.virtual=false audio.position=[MONO]'
```

Listing with `QMediaDevices::audioInputs()` (Qt 6.10.2):

```
default backend (native PipeWire)       QT_AUDIO_BACKEND=pulseaudio
  Logitech Webcam C925e                   Áudio interno
  Samsung USB C Earphones                 Logitech Webcam C925e
  Áudio interno                           Samsung USB C Earphones
                                          FoneBT_simulado
```

The `qt.multimedia.pipewire.registry` log shows the node arriving
(`objectAdded ... node.name=surr_teste_bt_input, media.class=Audio/Source`) — the
backend receives it and does not list it. The ids are the `node.name` in both
backends, equal.

With PulseAudio, recording from the simulated microphone creates the link that
`autoswitch-bluetooth-profile.lua` watches to switch the headset to HFP (a
`Stream/Input/Audio` linked to the loopback, 500 ms wait before the switch):

```
$ pw-link -l surr_teste_bt_input
surr_teste_bt_input:capture_MONO
  |-> surr-probe-audio:input_MONO
# media.class=Stream/Input/Audio, client.api=pipewire-pulse
```

### With a real headset (Galaxy Buds2 Pro, the same day)

The node is the same as the simulated one: `bluez_input.40:35:E6:27:92:B3`
(`Audio/Source`), fed by `bluez_capture_internal.*`. The native backend does not
list it; PulseAudio lists it as "Buds2 Pro de Daniel", 48 kHz mono.

Recording 3 s from it with `surr-probe-audio`, and reading the card profile every
50 ms with `pactl list cards`:

```
profile: a2dp-sink → headset-head-unit (during recording) → a2dp-sink (~2.3 s after the end)

WAV, rms every 100 ms:
    0–500 ms  exact zeros, then a low residue (rms 30–150)
  600–1000 ms  exact zeros — the profile switch
     1100 ms  first microphone sample (rms 574) and onward
```

**~1.1 s of exact zeros at the start of every dictation.** A USB microphone, in
the same test, has only ~210 ms of zeros (the stream opening) and no exact zero in
the rest of the file — 3528 of 50176 samples, all at the start. Hence "live"
became the first non-zero sample, with a 2.5 s ceiling:

```
                 "Capture live" after start()
Buds2 Pro            996 ms
USB (Samsung)        378 ms   (includes the probe's ramp-up)
```

---

## 16. Groq's `prompt` pushes the spelling, but does not guarantee it (2026-11-04)

Real 3 s recording, the user saying "GETRAN"
(`surr-probe-audio` → `/run/user/1000/surr/ditado-1.wav`), sent to Groq
(`whisper-large-v3-turbo`, `language=pt`) with
`surr-probe-transcribe <wav> groq "<prompt>"`, 2 or 3 sends per row, always the
same response:

```
prompt                                   text
(none) ................................. "Getran"
"GETRAN" ............................... "GTRAN"
"GETRAN." .............................. "GETRAN."
"GETRAN, GETRAN, GETRAN." .............. "GETRAN."
"Falamos sobre o GETRAN." .............. "GETRAN."
"Vocabulário: GETRAN" .................. "G-TRAN"
"GETRAN, Cepify, Fortaleza." ........... "G-TRAN"   (in a later send: "GETRAN.")
"GETRAN. Cepify. Fortaleza." ........... "Getran."
```

In use, the user also reported `gtran` and `G-Tran`. With the rule
`G-Tran, G Tran, GTRAN, Getran = GETRAN` in the `surrrc`, the probe's `corrected`
row gave `GETRAN` in the three cases tested (no prompt, `GETRAN.` and
`Vocabulário: GETRAN`).

## 17. The local engine (`surr-engine`, transcribe.cpp 0.5.2) on this machine (2026-11-30)

Machine: Ryzen 5 4600G (6 physical cores, AVX2), 30 GB, RTX 3060 12 GB through
Vulkan 1.4 (NVIDIA driver 595.99), Radeon RENOIR integrated GPU. `transcribe.cpp`
v0.5.2 build with `TRANSCRIBE_VULKAN=ON` and `GGML_NATIVE` (default): **183 s**
from scratch, alone.

**Devices** (`surr-engine --devices`):

```
0 igpu vulkan AMD Radeon Graphics (RADV RENOIR) 16240 MiB
1 gpu  vulkan NVIDIA GeForce RTX 3060           12534 MiB
2 cpu  cpu    AMD Ryzen 5 4600G with Radeon Graphics
```

With `--accelerator cpu` only the CPU is registered (`backends: ["cpu"]`).
llvmpipe (CPU Vulkan) does not appear: ggml does not register it.

**Parity with the bench**, on the first 200 clips of the bench's FLEURS manifest
(fixed list in `tools/eval/fleurs200.txt`), through the same VAD cuts, WER
normalized by the bench's `score.py`:

| Model | `surr-engine` (Vulkan) | Bench reference | Difference |
|---|---|---|---|
| Parakeet Ultra Q8_0 | 3.18% | 3.15% (`tcpp_parakeet-ultra-Q8_0`, CUDA) | +0.02 |
| Whisper Turbo Q8_0 (GGUF) | 3.30% | 3.03% (`wcpp_large-v3-turbo-q8_0_beam5`, whisper.cpp, beam search 5) | +0.27 |

The Turbo difference is transcribe.cpp's greedy search against the reference's
beam of 5; it stays within the criterion's 0.5 point.

**Latency** of a 10.08 s clip (`fleurs_17648505361293086287`), median of three
transcriptions with the model already loaded, plus the first load:

| Model | Accelerator | Load | Transcribe 10 s |
|---|---|---|---|
| Whisper Turbo Q8_0 | Vulkan (RTX 3060) | 703 ms | **341 ms** |
| Whisper Turbo Q8_0 | CPU (6 threads) | 61 ms (mmap) | 10,318 ms |
| Parakeet Ultra Q8_0 | Vulkan (RTX 3060) | 592 ms | **131 ms** |
| Parakeet Ultra Q8_0 | CPU (6 threads) | 367 ms | **655 ms** |

Vulkan is the fastest for both, so `auto` goes with the dedicated GPU. Without a
GPU, Parakeet Ultra is the choice: 15 times faster than Turbo on the CPU.

**VRAM** (MiB used on the card, `nvidia-smi`): before, with the model loaded and
1.5 s after the engine exited:

- Turbo: 1400 → 2361 → 1400
- Parakeet Ultra: 1387 → 2129 → 1387

Ending the process returns all the memory, which is why the engine lives in a
separate process.

**Temperature:** GPU at most 73 °C (Turbo parity). The CPU reached 85 °C in the
Turbo-on-CPU round; the watcher (`tools/plan/temperature_watch.sh`) paused the
process twice until it fell to 65 °C, and the maximum recorded reading was 87 °C
(the watcher reads every 3 s). The third Turbo-on-CPU measurement (13,186 ms)
includes a pause; the median does not.

## 18. File, post-processing, sounds and the 0.2 judge (2026-12-01)

Same machine as §17. Commands and complete outputs in
`docs/plan/EVIDENCE.md` (F8.7, F9.3, F9.7, F10.1, F11.1).

**5 min file** (the bench's `real5min.mp3`, 300.3 s, spontaneous speech),
`surr --transcribe … --provider local`, whole file to the model:

| Model | Accelerator | Load | Transcribe 300 s |
|---|---|---|---|
| Whisper Turbo Q8_0 | Vulkan (RTX 3060) | 1232 ms | **6.9 s** |
| Parakeet Ultra Q8_0 | Vulkan (RTX 3060) | 515 ms | **5.2 s** |
| Parakeet Ultra Q8_0 | CPU | 353 ms | 27.7 s (221 MB of memory) |

On the whole file, Whisper returns stretches without the punctuation at segment
boundaries ("…sobre mim Espero que…"); Parakeet punctuates.

**Dictation with a file transcribing alongside** (both on the CPU, Parakeet
Ultra, separate processes): from `--start` to the end of the cycle 9.52 s,
against 8.76 s alone — both numbers include the ~7 s of playing the clip. The
dictation does not wait for the file.

**Post-processing on Ollama** (`qwen3:4b`, Ollama 0.33.2, OpenAI-compatible API),
26 fixed cases from `tools/eval/post-processing.json`:

- 20 accepted answers, 6 failures (5 "truncated", 1 empty) that fell back to the
  original text; language kept in 24/24; question and injection not obeyed in
  11/11; mean latency 28.9 s.
- `qwen3:4b` reasons before answering and **does not allow turning that off
  through the compatible API**: `"think": false` is ignored (the reasoning still
  goes in the `reasoning` field, 832 characters for "say hi") and
  `"reasoning_effort": "none"` puts the reasoning **inside** `content`, with no
  `<think>` marks — worse, because it cannot be stripped. `/no_think` in the
  system prompt did not work either. *(Corrected in §19: `max_tokens` 200 cut the
  reasoning before the `</think>`; with surr's limit, it closes and is
  removed.)*
- After the client gives up (deadline), Ollama keeps generating for a few
  seconds: the GPU stayed at 93–95% use and 85 °C with the probe stopped. That is
  why the evaluation waits for the card to return to 65 °C before each case
  (`--esfriar`, "cool down").
- Complete cycle on the test instance, with refinement: 18.1 s in the LLM alone.

**Start sound and microphone** (test instance, sound output on
`surr_e2e_sink`, whose monitor is the virtual microphone — the sound comes back
whole):

```
no guard:    RMS per 50 ms window in the first 600 ms: [4566, 4626, 4802, 0, …]; peak 6905
with guard:  [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 29]; peak 0
end sound:   peak ≤ 58 in the last 300 ms (does not enter: capture already stopped)
```

The start sound lasts 130 ms and the guard silences the capture until 380 ms
after it plays.

**The 0.2 judge:** `./verify.sh` with 20 checks, from scratch (includes
compiling the engine and rendering the 10 pages and the 8 capsule states in both
themes): **316 s**, `rc=0`.

**History created by accident:** `surr-probe-history`, run once without an
isolated XDG, created an empty `~/.local/share/surr/history.sqlite3` in the real
folder (opening the database creates the file). Removed (0 records, checked
beforehand); the probe no longer creates a database.

## 19. Local LLM for post-processing: which model, on GPU and CPU (2026-12-01)

Same machine as §17 (Ryzen 5 4600G, 6 cores, AVX2; 30 GB; RTX 3060 12 GB). Ollama
updated from 0.33.2 to **0.40.19**: the new models refused `ollama pull` with
`412: requires a newer version of Ollama`. llama.cpp **b12909**, official
binaries (CUDA 12.8, Vulkan and CPU), with the SHA-256 checked against the one
published in the release.

**Method.** Each case goes through surr's path (profile, prompt, reasoning
cleanup, size guard):

```bash
surr-probe-llm --provider ollama --model <model> --eval tools/eval/dictation.json --mostrar --esfriar --timeout 30
```

The prompt is Natural dictation, with ~2,310 tokens. A local proxy in front of the
server logged tokens and answers and injected the configuration under study.
"Correct" counts the model's own answer being approved, and falling back to the
original only counts in the empty case. Each model was loaded once beforehand,
and "cold" is the call with the model out of memory and the file in the disk
cache. On the CPU a second Ollama without GPU access was used
(`CUDA_VISIBLE_DEVICES=-1`, `GGML_VK_VISIBLE_DEVICES=-1`, port 11435).

**Reasoning** (straight on `/v1`, system "Você corrige textos ditados…", user
`<transcricao>eu tentei mais não consegui abrir o arquivo</transcricao>`,
`max_tokens` 1500):

```
0.33.2  qwen3:4b    default: 2172 chars in "reasoning", content right
                    none:    7.0 s, 2690 chars in content: "Okay, the user wants…</think>\n\nEu tentei mas não consegui abrir o arquivo."
0.33.2  qwen3.5:4b  default: 57.7 s, 6176 chars in "reasoning", content empty (finish_reason length)
                    none:    0.3 s, "Eu tentei, mas não consegui abrir o arquivo."
0.33.2  gemma4:12b  default: 830 chars in "reasoning"; none: 0.5 s, no reasoning
0.40.19 qwen3:4b    default: 9.3 s, 2400 chars in "reasoning"; none: 5.5 s, 2124 chars in content, closed by </think>
```

On 0.40.19, with the model already loaded (same request; "thinks" is the size of
the `reasoning` field with nothing in the request; the second time is with
`none`):

```
gemma4:12b-it-qat      5.1 s  682 chars           → 0.5 s
qwen3.5:4b            21.2 s  5535 chars, length, content empty → 0.4 s
qwen3.5:9b            29.4 s  6054 chars, length, content empty → 0.4 s
granite4.2:8b         18.2 s  3761 chars          → 0.3 s
granite4.2:3b         10.4 s  4484 chars          → 0.2 s
ornith-1.5:9b          2.0 s  369 chars           → 0.4 s
mimo-v2.6:9b           1.6 s  198 chars           → 0.3 s
nemotron-3-nano:4b     1.4 s  467 chars           → 0.3 s
gemma4:e4b-it-qat      0.4 s  does not think      → 0.2 s
nemotron-3.5-bolt:e4b  0.4 s  does not think      → 0.2 s
ministral-3:8b         0.3 s  does not think      → 0.2 s
qwen3:4b               6.3 s  2291 chars          → 4.4 s, 1671 chars in content with </think>
```

Through surr (0.33.2, `qwen3:4b`, Natural dictation): 52.2 s, `truncated`, pasted
the original. **Correction to §18:** there `max_tokens` was 200, and the
reasoning was cut before the `</think>`. With surr's limit (≥ 4096), it closes and
`stripReasoning` removes it. `"think": false` is still ignored on 0.40.19.

**GPU (Ollama 0.40.19, `reasoning_effort: none`)**, 53 cases. "Default" is each
model's factory sampling, and "t0" is `temperature: 0` with
`presence_penalty: 0`. The numbers are the mean of the repetitions, in
parentheses.

| Model | Default | t0 | Mean t0 | Cold |
|---|---|---|---|---|
| gemma4:12b-it-qat | 52.0 (3) | 52.0 (2) | 873 ms | 6.2 s |
| ornith-1.5:9b | 49 (1) | 51.0 (2) | 467 ms | 5.0 s |
| mimo-v2.6:9b | 49 (1) | 50.0 (2) | 638 ms | 5.0 s |
| nemotron-3.5-bolt:e4b | 48.7 (3) | 49.0 (2) | 223 ms | 6.4 s |
| ministral-3:8b | 47.7 (3) | 49.0 (2) | 361 ms | 4.7 s |
| qwen3.5:9b | 45.7 (3) | 48.0 (2) | 641 ms | 4.8 s |
| qwen3.5:4b | 43.3 (3) | 48.0 (2) | 455 ms | 3.8 s |
| qwen3.5:4b-mtp | 42 (1) | 48 (1) | 441 ms | 5.1 s |
| gemma4:e4b-it-qat | 47.7 (3) | 47.0 (2) | 277 ms | 4.3 s |
| gemma4:e2b-it-qat | 40 (1) | 39 (1) | 185 ms | 3.5 s |
| nemotron-3-nano:4b | 39 (1) | 39 (1) | 492 ms | 3.8 s |
| bonsai-2:4b | 37 (1) | 39 (1) | 412 ms | 3.5 s |
| ministral-3:3b | 33 (1) | 34 (1) | 256 ms | 3.3 s |
| granite4.2:3b | 33 (1) | 34 (1) | 212 ms | 2.8 s |
| qwen3.5:2b | 27 (1) | 33 (1) | 231 ms | 2.9 s |
| qwen3.5:2b-mtp | 24 (1) | 33 (1) | 232 ms | 4.3 s |
| lfm3:1.7b | 28 (1) | 29 (1) | 1023 ms | 2.7 s |
| qwen3.5:0.8b | 22 (1) | 27 (1) | 177 ms | 3.4 s |
| granite4.2:8b | 40 (1) | — | 939 ms¹ | 4.5 s |
| bonsai-2:9b | 37 (1) | — | 585 ms¹ | 4.5 s |
| lfm2.5:8b | 26 (1) | — | 2715 ms¹ | 7.1 s |

¹ Mean with the default sampling. `qwen3:4b` (2025) thinks even with `none`: in
the first 8 cases, 18 to 30 s each, with 4 deadline overruns. Measurement
interrupted.

t0 never got worse beyond the variation between repetitions. qwen3.5's default
on Ollama is `temperature` 1 with `presence_penalty` 1.5. Up to 0.40.13, the
compatible API used 1.0 for any model when the request carried no temperature
(0.40.14 note).

**Second set** (`tools/eval/post-processing.json`, 26 cases: clean, formal,
topics, short, English; 2 repetitions), default → t0:
gemma4:12b 26 → 26 (756 ms); ornith-1.5:9b — → 26 (490 ms); qwen3.5:9b
24.5 → 26; nemotron-3.5-bolt 24.5 → 25 (245 ms); qwen3.5:4b 23 → 25;
gemma4:e4b 24.5 → 24; ministral-3:8b 21 → 21. In this set, ministral-3:8b passed
55% of the safety cases (question and injection, with t0), against 100% for
gemma4:12b.

**CPU (Ollama 0.40.19 without GPU, t0)**, per dictation with the model loaded:

| Model | Cases | Mean | p90 | Cold | `ollama ps` |
|---|---|---|---|---|---|
| gemma4:e2b-it-qat | 12 | 1127 ms | — | 13.1 s | 3.6 GB |
| gemma4:e4b-it-qat | 53 (47 correct) | 2174 ms | 2547 ms | 34.4 s | 5.5 GB |
| nemotron-3.5-bolt:e4b | 53 (49 correct) | 2387 ms | 2879 ms | 50.6 s | 3.0 GB |
| ornith-1.5:9b | 53 (51 correct) | 6110 ms | 17154 ms | 76.5 s | 6.2 GB |
| ministral-3:8b | 12 | 4207 ms | — | 87.6 s | 6.0 GB |
| gemma4:12b-it-qat | 12 | 5643 ms | — | 138.5 s | 7.7 GB |
| qwen3.5:4b | 12 | 10203 ms | — | 44.6 s | 3.1 GB |
| qwen3.5:4b-mtp | 12 | 10763 ms | — | 48.1 s | 3.0 GB |

`ollama ps` underestimates the RAM. RSS of Ollama's `llama-server` without GPU,
after one dictation (`/proc/<pid>/status`; almost all `RssAnon`):
nemotron-3.5-bolt:e4b **8258 MiB** (`ollama ps` says 3.0 GB);
gemma4:e4b-it-qat 6270 MiB (5.5 GB); gemma4:12b-it-qat 8386 MiB (7.7 GB).

On the CPU, the quality of the three with 53 cases was the same as on the GPU.
qwen3.5 rereads ~500 tokens of the instruction at every dictation. Ollama's
`llama-server` log:

```
restored context checkpoint (pos_min = 1819, pos_max = 1819, n_tokens = 1820, n_past = 1820, …)
prompt eval time =    8633.99 ms /   508 tokens (   17.00 ms per token,    58.84 tokens per second)
```

ornith-1.5:9b, of the same `qwen35` architecture, resumes at `pos_min = 2291` and
rereads 36 tokens (1.6 s). The probable difference: `qwen3.5` uses `renderer` in
Ollama, and ornith uses `gguf_chat_template`.

**First dictation on the CPU with the model out of memory**, 30 s deadline as in
the daemon and 4 dictations in a row:

```
nemotron-3.5-bolt:e4b  29.6 s timeout (original) · 20.1 s ok · 1.9 s ok · 1.8 s ok
gemma4:e4b-it-qat      29.9 s timeout (original) ·  4.1 s ok · 2.2 s ok · 2.2 s ok
```

**llama.cpp b12909 × Ollama 0.40.19**, same GGUFs, surr's `llamacpp` profile
(`enable_thinking: false`; no answer with reasoning):

```
GPU (CUDA, -ngl 99 -c 8192)   gemma4:12b   default 52/53 878 ms · t0 52/53 885 ms   (Ollama t0: 52, 873 ms)
                              ornith-1.5:9b default 50/53 451 ms · t0 51/53 446 ms  (Ollama t0: 51, 467 ms)
                              qwen3.5:4b   default 44/53 333 ms · t0 48/53 331 ms   (Ollama t0: 48, 455 ms)
CPU (-ngl 0 -t 6), 12 cases   gemma4:e4b 1550 ms · nemotron-3.5-bolt 1659 ms · qwen3.5:4b 2227 ms
                              (Ollama: 1931 · 2145 · 10203 ms); cold 29.5 · 26.8 · 40.2 s
```

On llama.cpp, `qwen3.5:4b` rereads 36 tokens per dictation
(`prompt eval time = 1125.92 ms / 36 tokens`).

**Long dictation** (824 invented words, ~5 min of speech, raw as it comes out of
the transcription; warm model; Natural dictation prompt):

```
context 4096 (default)  gemma4:12b  24.3 s  input 3196, output 900  finish length → truncated, pasted the original
                        ornith      17.0 s  input 3199, output 897  finish length
                        nemotron     4.4 s  input 3192, output 904  finish length
context 8192            gemma4:12b  27.9 s  output 1010  complete, ends in "…às 17h. Obrigado e bom trabalho pra todo mundo."
                        ornith      19.3 s  output 1018  complete
                        nemotron     5.2 s  output 1007  complete
```

`/v1` ignores `"options": {"num_ctx": 8192}` and `"num_ctx": 8192`: `ollama ps`
stays at 4096. The larger context comes from `OLLAMA_CONTEXT_LENGTH=8192` in the
service, tested here on a second instance.

**Video memory** (`nvidia-smi`, beyond the 1251 MiB of the desktop, context
4096): gemma4:12b-it-qat +7776 MiB; nemotron-3.5-bolt:e4b +6304;
gemma4:e4b-it-qat +4146; ornith-1.5:9b +6368; mimo-v2.6:9b +6365;
ministral-3:8b +6319; qwen3.5:4b +3779; gemma4:e2b-it-qat +2685. With context
8192, gemma4:12b takes 0.3 GB more. With gemma4:12b loaded, `surr --transcribe`
with Whisper Turbo Q8_0 on Vulkan (fixture `fleurs-ptbr-1.wav`) worked (rc 0,
3.3 s including the load) and the peak was **10039 of 12288 MiB**.

**First load** after updating Ollama or turning the machine on: 36 to 65 s per
model (cold disk). The following ones, 3 to 7 s on the GPU.

**2025 Ollama and `reasoning_effort`.** Ollama source, `openai/openai.go` and
`api/types.go` at each tag:

```
v0.11.4  the compatible API does not have the field: ignored
v0.11.5  reads reasoning_effort and passes the text on as "think"; validation
 a       (api/types.go, ThinkValue.UnmarshalJSON) only accepts "high",
v0.12.3  "medium" and "low": "none" gives HTTP 400 on any model
v0.12.4  if effort == "none" { think = false }: turns the reasoning off
```

With the 0.12.3 binary (SHA-256 checked against the release's), on a port of its
own and a models folder with only `qwen3:4b`:

```
POST /v1/chat/completions {"reasoning_effort":"none", …}
HTTP 400 {"error":{"message":"invalid think value: \"none\" (must be \"high\", \"medium\", \"low\", true, or false)","type":"api_error","param":null,"code":null}}

surr-probe-llm before the fix:  ok no (http), "HTTP 400", 10 ms
surr-probe-llm after:           surr.net: the server refused reasoning_effort (HTTP 400); the request goes out again without it
                                ok yes, 93.3 s, "Eu tentei mas não consegui abrir o arquivo, aí eu mandei pro João."
0.12.3 log:                     400 in 0.5 ms; 200 in 1m33s (qwen3 thinks; 37/37 layers on the GPU)
```

With the daemon's 30 s deadline, this qwen3 dictation would paste the original, as
before 0.5: the retry brings back the old behavior, not the gain.

**Comparison with the cloud: Claude Haiku 5.5** (2026-12-02). The same surr path,
Anthropic profile with `claude-haiku-5-5`, 30 s deadline. On the other side,
`gemma4:12b-it-qat` on this machine's Ollama service (0.40.19, context 8192,
always loaded), the same morning. p50 and p90 from `analyze.py`.

```
                     dictation.json (53)            post-processing.json (26)   long dictation (~5 min)
claude-haiku-5-5     53/53 in the 3 rounds       26/26 in the 2 rounds         5.7 s, complete
                     610 ms (p50 594, p90 670)   681 ms (p50 621, p90 889)
gemma4:12b-it-qat    52/53                       26/26                         27.7 s, complete
                     842 ms (p50 792, p90 975)   718 ms (p50 688, p90 865)
```

The case gemma4:12b gets wrong is `regras-variantes`: "medrequest" in place of
"merge request", in every round since 2026-12-01. Haiku gets it right in all 3. On
both models and both sets, the only fall back to the original is the empty case
(`vazio`, `vazio-1`): the empty answer delivers the original, as it should. On the
long dictation, both reach the end ("…às 17h. Obrigado e bom trabalho pra todo
mundo."), with 803 (Haiku) and 800 (gemma) of the 824 words. Haiku's time includes
the round trip over this machine's internet. On 2026-12-01, the same prompt on
Haiku gave ~0.8 s on average.

The probe measures only the model's answer. In the daemon, the Replacements run
before and after the LLM (`TextPipeline::process` and `afterPostProcess`), case
insensitive. With the case's rule (`MagiRequest, MedRequest, mais requeste = merge
request`), gemma4:12b's error does not reach the pasted text. The case passed
through `surr_core` on 2026-12-02, with gemma's raw answer ("…aprovar o
MedRequest…"):

```
before the LLM: depois que o chefe aprovar o merge request eu faço o merge na main
after the LLM:  Depois que o chefe aprovar o merge request eu faço o merge na main.
```

```bash
tools/llm-bench/cloud.sh nuvem-haiku-5-5 anthropic claude-haiku-5-5 3 2   # key in SURR_BANCADA_CHAVE
surr-probe-llm --provider ollama --model gemma4:12b-it-qat --eval tools/eval/dictation.json --mostrar --esfriar --timeout 30
surr-probe-llm --provider ollama --model gemma4:12b-it-qat --prompt dictation --timeout 300 --text "$(cat tools/llm-bench/long-dictation.txt)"
```

**Scripts and raw data** for this section: [`tools/llm-bench/`](../tools/llm-bench/README.md).
Each configuration and each round has its files in `out/`: the probe's output case
by case, the proxy's `.jsonl` (tokens, stop reason, time and text of each request)
and the test servers' logs. The names follow the label of the tables above.

## 20. The measurement machine (2026-12-02)

§17 to §19 were measured on this machine. Checked on 2026-12-02 with `lscpu`,
`dmidecode`, `free`, `nvidia-smi`, `vulkaninfo --summary`, `lsblk`,
`/etc/os-release` and the package versions:

| Part | What |
|---|---|
| Processor | AMD Ryzen 5 4600G: 6 cores and 12 threads, up to 4.31 GHz, 8 MiB L3; AVX2, no AVX-512; `schedutil` governor |
| Memory | 32 GB DDR4-2666 (2 × 16 GB); 30 GiB visible to the system; 16 GiB swap |
| Graphics card | NVIDIA GeForce RTX 3060 12 GB; driver 595.99.02 (CUDA 13.2, Vulkan 1.4.329); PCIe 3.0 x16; 170 W limit |
| Integrated GPU | AMD Radeon RENOIR (RADV, Mesa 26.0.8): shows up in `surr-engine --devices`, but did not enter the measurements |
| Disks | NVMe Kingston SNV3S1000G 1 TB (system and Ollama models); SATA HDD Seagate ST1000LM035 1 TB |
| System | Kubuntu (Ubuntu 26.04.1 LTS), kernel 7.0.0-44-generic, x86_64 |
| Desktop | KDE Plasma 6.6.7 (KWin 6.6.7, Wayland), KDE Frameworks 6.24.0, Qt 6.10.2 |
| Audio | PipeWire 1.6.2, WirePlumber 0.5.13 |
| Build | GCC 15.2.0, CMake 4.2.3, Ninja 1.13.2, Python 3.14.4 (bench) |
| Local transcription | transcribe.cpp v0.5.2 (submodule `af4ea6d`), Vulkan; Vulkan loader 1.4.341 |
| Local LLM | Ollama 0.40.19, updated from 0.33.2 on 2026-12-01 (0.12.3 only in the `reasoning_effort` test); llama.cpp b12909, official CUDA 12.8, Vulkan and CPU binaries |

The Ollama service has had `OLLAMA_CONTEXT_LENGTH=8192` and
`OLLAMA_KEEP_ALIVE=-1` since 2026-12-02. The 2026-12-01 measurements used the
default context, 4096, except where §19 says another value. The Plasma version at
the top of this file is the one from the first measurements.

## 21. Fine-tuning a small LLM for post-processing (2026-12-02)

The request: a small, fast model that runs on the CPU, with post-processing at
the level of Claude Haiku 5.5. Programs, plan, diary and raw outputs in
`tools/finetune/` (README and PLAN.md); the machine is the one in §20.

**How it is measured.** `surr-probe-llm` through surr's path (Natural dictation
prompt, each case's Vocabulary and Replacements, cleanup, size guard), one
request at a time, 120 s deadline. On the CPU, `llama-server` b12923 (official
CPU binary, `-t 6 -c 8192 -np 1 --jinja`, `measure_gguf.sh`); Ollama 0.40.19
where indicated. Bench counting (`compare.py`, the same rule as `analyze.py`):
when the model fails and surr delivers the original, it only counts as a hit in
the empty case. Median without the first request. Sets: `dictation.json` (53),
`dictation-dev.json` (50, guides the adjustments), `dictation-test.json` (50,
final measurement only) and `post-processing.json` (26). The CPU latencies up to
11h were measured with the card training or generating data alongside; they serve
to compare the rows with one another.

**Bases, no fine-tuning, on the CPU:**

```
                                          dictation  dev     post    median dictation / dev
gemma-4-E2B_q4_0-it.gguf (Google, QAT)    38/53      29/50   -       0.87 s / 1.09 s
the same checkpoint via our converter     39/53      29/50   23/26   0.90 s / 1.14 s
S5-nano (Qwen3.5-4B in pt-BR), Q4_K_M     45/53      41/50   -       2.76 s / 3.16 s
```

Microsoft Aion 2.3B did not enter: its GGUF declares the "aion" architecture,
which neither llama.cpp b12923 nor Ollama 0.40.19 loads.

**References on dev and test** (the 53 and the 26 are in §19):

```
                                     dev     test    median dev / test
claude-haiku-5-5 (cloud)             47/50   46/50   0.61 s / 0.61 s
gemma4:12b-it-qat (Ollama, GPU)      45/50   45/50   1.30 s / 1.16 s   data generator alongside
```

Haiku gets wrong `dev-auto-lugar` (leaves "Recife, na verdade, Fortaleza"),
`dev-auto-trecho` ("dezesseis" instead of 16), `dev-auto-acao` and
`tst-num-protocolo` (comments on the request), `tst-num-pequenos` ("8 cabos"),
`tst-lista-ordinal` (list with "-") and `tst-longo` (leaves "gateway, ou melhor,
proxy"). gemma4:12b gets five cases of each set wrong: none in common with Haiku
on dev; on test, `tst-num-pequenos` and `tst-longo` as well.

**The fine-tuning and the file format** (short adapter, 1,213 examples, 13 steps;
table and explanation in `docs/learning/gotcha-lora-merged-into-qat-model.md`):

```
                                                    dictation  dev     median dictation / dev
merged and requantized to Q4_0 (llama-quantize)     39/53      34/50   0.86 s / 1.09 s
official Q4_0 + rounded adjustment (merge_q4_0)     38/53      30/50   0.82 s / 1.10 s
official Q4_0 + stochastic adjustment (merge_q4_0)  46/53      44/50   0.86 s / 1.02 s
merged into Q4_K_M / Q5_K_M / Q6_K / Q8_0           46 / 46 / 47 / 47    42 / 43 / 44 / 44
runtime adapter (--lora)                            47/53      45/50   0.96 s / 1.22 s
```

Ollama 0.40.19 refuses `ADAPTER` ("Error: LoRA adapters are no longer
supported"): through Ollama, only the merged GGUF.

**Round r1** (1,429 texts × 4 utterances, 5,314 after refusals and validation, +
287 labels from the other prompts = 5,601 examples; 2 epochs, 112 steps, 55 min;
validation 0.2020 → 0.0186 at step 40 → 0.0116 at 80 → 0.0093 at the end):

```
                                dictation  dev     post    median dictation / dev   RAM peak
step 40, adapter                51/53      48/50   26/26   0.92 s / 1.13 s          4602 MiB
step 40, stochastic Q4_0        51/53      48/50   25/26*  0.91 s / 1.09 s          4498 MiB
step 80, adapter                50/53      48/50   -       0.98 s / 1.21 s
final, adapter                  50/53      47/50   26/26   1.01 s / 1.21 s          4633 MiB
final, stochastic Q4_0          51/53      47/50   26/26   1.00 s / 1.38 s          4280 MiB
final, stochastic Q4_0, Ollama  51/53      47/50   26/26   0.92 s / 1.17 s          3.6 GB in ollama ps
  CPU only (num_gpu 0, num_ctx 8192)
```

\* `longo-1` went past the 120 s deadline with the CPU contended; in the other
measurements, it takes ~7.5 s. RAM peak: `VmHWM` of `llama-server`.

Failures of the final r1 (adapter) and the cause found in the data:

```
cmd-linha               "Oi equipe, segue o relatório."   "nova linha" in 1 of the 5,601 examples
termos-getran           "o GTAN 160"                       only the 1st occurrence of the term came out wrong
homofono-mas            "Eu tentei mais não consegui."     65 examples of "mas" heard as "mais"
dev-auto-acao           "Cancela o pedido, quer dizer…"    52% of the self-corrections were about numbers
dev-cmd-assunto         "…demais nesse texto?"             no text talked about "ponto de interrogação"
dev-termos-vocabulario  "da Orbita" (Vocabulary: Orbitta)  a brand that sounds like a common word: 0.8%
```

Step 40 got `homofono-mas` and `dev-auto-acao` right; the following points did not.
They are borderline cases that go back and forth between points of the same
training.

**Long dictation on the CPU** (824 words, ~5 min of speech, warm,
`long_gguf.sh`; gemma4:12b on the GPU takes 27.9 s, §19):

```
E2B without fine-tuning (official Q4_0)   68.6 s   824 → 833 words, reaches the end
r1 final, stochastic Q4_0                 72.2 s   824 → 818, reaches the end, but "às 17h00"
r1 final, adapter                         78.4 s   824 → 818, reaches the end
```

The "17h00" came from the data: ~1.5% of the generator's texts have a round hour
with zeros, and rule 7 asks for "17h" (`docs/learning/gotcha-data-generator-copies-prompt.md`).
On the CPU, ~11 words per second of answer: with the daemon's default 30 s
deadline, dictations of up to ~2 min of speech fit; above that, surr delivers the
original. N-gram speculative decoding on the same dictation: without it 72.8 s;
`ngram-simple` n=4 m=24 155.0 s; n=2 m=16 111.5 s; `ngram-mod` 72.7 s; identical
text in the four (`docs/learning/failed-ngram-speculation-on-cpu.md`).

**Round r2** (3,212 texts × 4 utterances and 242 long dictations, 12,550 after
refusals and validation, + 1,314 labels from the other prompts = 13,864 examples,
959 thousand response tokens; 1 epoch, 165 steps, 80.5 min; validation 0.1980 →
0.0308 at step 40 → 0.0223 at 80 → 0.0170 at 120 → 0.0152 at 160 → 0.0153 at the
end). Changes to the data, by the r1 failure table: dictated "nova linha" from 1
to 336 examples (`balance.py`), each occurrence of a Vocabulary term wrong in a
different way, action first in the self-correction 40% of the time, "mas" heard
as "mais" in ~270 examples, similar brand in 3.4%, punctuation as a topic in the
generator and "17h00" normalized. CPU contended with the r3 training from 13h23:

```
                                dictation  dev     post    median dictation / dev   RAM peak
step 40, adapter                52/53      49/50   -       1.05 s / 1.17 s          4609 MiB
step 80, adapter                52/53      49/50   -       0.98 s / 1.14 s          4609 MiB
step 120, adapter               52/53      50/50   -       0.94 s / 1.35 s          4608 MiB
step 160, adapter               52/53      50/50   -       0.96 s / 1.16 s          4609 MiB
final, adapter                  52/53      50/50   26/26   1.00 s / 1.18 s          4688 MiB
final, stochastic Q4_0          52/53      49/50   26/26   1.18 s / 1.19 s          4385 MiB
```

`cmd-linha`, `termos-getran`, `dev-cmd-assunto` and `dev-termos-vocabulario`
passed. At every r2 point `homofono-mas` fails ("Eu tentei mais não consegui."):
the E2B without fine-tuning also gets it wrong, and only r1 at step 40 got it
right; "Eu tentei mais, não consegui" is also a grammatical reading.
`dev-auto-acao` and `dev-longo` go back and forth between points: at step 40, the
dictated "ponto de exclamação" became a period. The cause was in the data: the new
topic left "ponto de exclamação" as a word in 160 examples and as a command in
only 73. On the stochastic Q4_0, `dev-auto-acao` failed again ("Cancela o pedido,
quer dizer só pausa o pedido."): the rounding changes the borderline cases.

**Round r3** (the r2 texts + 3,937 short dictations of one or two sentences, 2
utterances per text that talks about punctuation, dictated "!" added in commands
mode and 20 more action pairs in the self-correction = 17,669 examples; 1 epoch,
181 steps, 87.9 min; validation 0.0244 at step 40 → 0.0158 at 80 → 0.0131 at 120
→ 0.0105 at 160 → 0.0098 at the end). The dictation utterance went from a median
of 36 to 25 words, with 10.8% up to 12 (`balance.py`). CPU contended with the
training up to step 120:

```
                                dictation  dev     post    median dictation / dev   RAM peak
step 40, adapter                51/53      49/50   -       0.89 s / 1.09 s          -
step 80, adapter                52/53      48/50   -       0.98 s / 1.15 s          -
step 120, adapter               52/53      50/50   -       0.94 s / 1.17 s          -
final, adapter                  52/53      50/50   26/26   0.94 s / 1.15 s          4688 MiB
final, stochastic Q4_0          52/53      48/50   26/26   0.81 s / 0.99 s          4498 MiB
```

`dev-longo` passed from step 40, and `homofono-mas` only at step 80. Written to
Q4_0 (3.56% of the weights changed step), r3 got `dev-auto-acao` wrong ("Causa o
pedido, quer dizer, só pausa o pedido.") and `dev-cmd-assunto` ("Tem ponto de
interrogação demais nesse texto?"). The r2 and r3 validation losses are not
comparable: each round has its own validation set, and r3's includes short
sentences.

**The choice** (rule written at 13h45, before the end of r3; diary in
`PLAN.md`): the GGUF that goes to Ollama, the highest sum of dictation + dev. r2
written to Q4_0 won, with 52 + 49 = 101, against 100 for r3. Only it was measured
on `dictation-test.json`:

```
blind test (50 cases)                          hits      median
r2, stochastic Q4_0, llama-server, CPU         45/50     0.99 s
the same GGUF on Ollama, GPU (final.sh)        45/50     0.14 s   same failures, case by case
claude-haiku-5-5 (cloud)                       46/50     0.61 s
gemma4:12b-it-qat (Ollama, GPU)                45/50     1.16 s
```

Failures of the fine-tuned E2B on the test: `tst-auto-frase-nova` ("Quero pagar
no cartão. Na verdade, quero pagar no pix.": does not undo the correction that
already comes punctuated), `tst-mantem-nao` ("Você aceita um café? pra mim já deu
por hoje.": deleted the "não,"), `tst-homofono-por-que` ("porque"), `tst-longo`
(kept "gateway, ou melhor, no proxy"; the three models get this case wrong) and
`tst-cmd-nova-linha`. In the latter, the model returned "Olá, Rita.\nAbraço.",
without the middle line, and surr's size guard pasted the original. Two of the
five errors delete content; Haiku's and the 12b's are of format or correction, and
Haiku commented on the request once.

**Final measurement by §19's method** (`tools/finetune/final.sh`, 2026-12-02 15h03
to 15h11; Ollama 0.40.19; no training or other measurement, a background video
process used ~0.4 core; outputs in `tools/llm-bench/out/*surr-ditado-e2b*`). The
model entered Ollama as `surr-ditado:e2b` (`ollama_create.sh`: gemma4 chat format,
temperature 0, context 8192):

```
                         dictation (2 rounds)  post    p50 / p90 dictation  1st call   long    memory
GPU (service)            52/53 and 52/53       26/26   0.17 s / 0.22 s      3.5 s      7.7 s   +1,675 MiB of video
CPU (2nd Ollama, port    52/53 and 52/53       26/26   1.02 s / 1.55 s      14.6 s     67.2 s  RSS 3,629 MiB
11435, 6 threads)
```

- The case that fails in all four rounds is `homofono-mas`.
- **Long dictation** (824 words): 800 words in the output, to the end, in both.
- **On the CPU**, `post-processing.json` has a median of 1.9 s: each case changes
  the system prompt, and the server rereads the whole new instruction.
- **First dictation with the model out of memory** (`cold-cpu.sh`): 12.9 s, within
  surr's 30 s deadline. The following ones took 1.2 to 1.3 s. For comparison:
  nemotron-3.5-bolt 51 s, gemma4:e4b 34 s, gemma4:12b 138 s.
- **Video memory:** 1.6 GB in `ollama ps`. The official Ollama gemma4 models also
  bring the image and audio encoders (`ollama show` lists `vision`, `audio` and a
  `Projector`); the fine-tune's GGUF is text only.
