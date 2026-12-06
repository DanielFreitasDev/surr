<div align="center">

**English** · [Português (Brasil)](README.pt-BR.md)

<img src="docs/assets/banner.svg" alt="surr — hold, speak, release. Voice dictation for KDE Plasma 6 on Wayland" width="100%">

<br>

[![KDE Plasma 6](https://img.shields.io/badge/KDE_Plasma-6-1d99f3?style=for-the-badge&logo=kde&logoColor=white)](https://kde.org/plasma-desktop/)
[![Wayland](https://img.shields.io/badge/Wayland-native-ffbc00?style=for-the-badge&logo=wayland&logoColor=black)](https://wayland.freedesktop.org/)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-00599c?style=for-the-badge&logo=cplusplus&logoColor=white)](https://en.cppreference.com/w/cpp/20)
[![Qt 6](https://img.shields.io/badge/Qt-6-41cd52?style=for-the-badge&logo=qt&logoColor=white)](https://www.qt.io/)
[![License GPL-3.0](https://img.shields.io/badge/license-GPL--3.0-7c5cff?style=for-the-badge)](LICENSE)

**Hold the key, speak, release. The text appears right where your cursor was.**

Native C++20 · Qt 6 · KDE Frameworks 6.<br>
No Electron, no Python, no `xdotool`, no root.

[Install](#-installation) · [First run](#-first-run) · [Services](#-transcription-services) · [Local models](#-local-models) · [History and privacy](#-history-and-privacy) · [Updates](#-updates) · [Files](#-transcribing-files) · [Post-processing](#-llm-post-processing) · [How it works](#%EF%B8%8F-how-it-works) · [Troubleshooting](#-troubleshooting)

</div>

---

<div align="center">
<img src="docs/assets/fluxo.svg" alt="Hold Pause → speak → release → Whisper transcribes → pastes at the cursor" width="100%">
</div>

## ✨ Highlights

<table>
<tr>
<td width="50%" valign="top">

### 🎙️ True push-to-talk
Records while the key is **held down** and stops when you **release** it. The
shortcut is global: it works in any window, without switching focus.

### ⚡ Straight to the point
The audio goes directly to the transcription provider you choose, and the text
comes back and is pasted all at once, not letter by letter. Or it never leaves
your machine at all: with **Local** mode, the model runs right here.

### 🇧🇷 Accents without the pain
Pasting goes through the clipboard + `Ctrl+V`. Accented letters, cedillas, dead
keys and the Brazilian ABNT2 layout all work for free.

</td>
<td width="50%" valign="top">

### 🔐 Private by default
API keys live in **KWallet**. The log never records the dictated text, the
audio or the keys. Since 0.2, the **history** stores each dictation on this
computer, along with the recording (readable only by you, `0600`); you can
pause it, turn it off or delete it — see
[History and privacy](#-history-and-privacy).

### 🧩 Built for Wayland
The shortcut, the clipboard and pasting go through the **XDG portals** and
**libei**, the official paths on Plasma 6. No X11 hacks.

### 🛟 Never loses a transcription
If pasting fails, the text **stays on the clipboard**. The error shows up only
in the capsule and never gets pasted as text.

### 🔄 Safe updates (new in 0.9)
Tells you when a new version is out and only updates if you ask. It installs
only what the project's key has signed, checks that the new version works and,
if anything goes wrong, **rolls back to the previous one by itself**. See
[Updates](#-updates).

</td>
</tr>
<tr>
<td width="50%" valign="top">

### ☁️ Any provider you like (new in 0.8)
Groq, OpenAI, OpenRouter, Mistral, xAI, Together, DeepInfra, Deepgram,
ElevenLabs, your own Whisper server or any OpenAI-compatible server. You choose
the provider, the key and the model; the post-processing key from the same
provider works here too.

### 🖥️ Local transcription (new in 0.2)
Whisper Large v3 Turbo or Parakeet running **on this computer**, on the GPU
(Vulkan) or the CPU. No internet, no quota. The model is downloaded and
verified (SHA-256) by the app's own window.

### 🔇 Silence never becomes text
Before transcribing, a speech detector (Silero VAD) checks whether there was
any speech. With no speech, nothing is sent: it saves quota and ends the
"Obrigado por assistir" ("Thanks for watching") that Whisper makes up out of
silence.

### 📜 History
Accent-insensitive search, favorites, playing back the recording, copying again,
re-transcribing with another service.

</td>
<td width="50%" valign="top">

### 📁 Files
Transcribes audio and video (mp3, m4a, ogg, opus, flac, wav, mp4, mkv, webm)
from the window or with `surr --transcribe`, with output in txt, md, srt or
vtt.

### 🔤 Custom words
Acronyms and names from your day-to-day work (such as the Brazilian
traffic-agency terms "GETRAN" and "Renach") spelled correctly, even when the
model hears "G-Tran".

### ✨ Post-processing (optional)
An LLM — local (Ollama, LM Studio, llama.cpp) or in the cloud (Anthropic,
OpenAI, Groq, Gemini…) — fixes punctuation and stumbles before pasting. If it
fails, the original is pasted. New in 0.5: the
[measured local model](#-which-local-model-to-use) — gemma4:12b with a GPU,
nemotron-3.5-bolt on the CPU only. New in 0.6: a
[model trained for surr](#-a-small-model-trained-for-surr), installed with one
button.

### 🎨 A capsule your way (new in 0.4)
Ten styles — from the classic **Clássica** (Classic) to Neon, Terminal and
**Espectro** (Spectrum) —, with your color (or the Plasma accent color), three
sizes, at the bottom or the top. New in 0.7: light or dark, following the
Plasma theme.

</td>
</tr>
</table>

> [!NOTE]
> **Language.** The app's interface (settings window, tray menu, capsule and
> error messages) is currently in Brazilian Portuguese only, which is why the
> names of buttons and menus in this README stay in Portuguese, with a
> translation the first time each appears. Most of the documents linked from
> here (`docs/`, `tools/`) are in Portuguese too.
>
> Dictation itself is not limited to Portuguese. **Configurações → Transcrição
> → Idioma da fala** (Settings → Transcription → Speech language) offers
> **Automático** (Auto), **Português**, **Inglês** (English) and **Espanhol**
> (Spanish). The default is Português: out of the box, surr sends `pt` to the
> service. **Automático** omits the language, so the service or model detects
> it. For files, `surr --transcribe` takes `--language` with an ISO-639-1 code.
> What actually works depends on the model: each local model lists how many
> languages it supports (see [Local models](#-local-models)), and surr shows an
> error if the model doesn't transcribe the chosen language. The accuracy
> numbers in this README were measured in Brazilian Portuguese. The built-in
> post-processing prompts are written in Portuguese; they tell the LLM to keep
> the language of the speech, but they have only been measured on Portuguese
> dictation.

## 👀 What it looks like

A discreet capsule shows up at the bottom of the screen, without taking the
keyboard focus:

<div align="center">
<img src="docs/assets/capsula-estados.png" alt="Classic capsule in the recording, transcribing and ready states, in the dark theme (top) and the light theme (bottom)" width="100%">
<br>
<sub><b>Gravando</b> (Recording; live microphone level) → <b>Transcrevendo</b> (Transcribing) → <b>Pronto</b> (Ready), in the dark and light themes</sub>
</div>

<br>

Since 0.4, the capsule is yours to shape. Under **Configurações → Cápsula**
(Settings → Capsule) you choose among ten styles, the color (the style's own,
the Plasma accent color, ten presets or any other), the size and the screen
edge. Since 0.7, it follows Plasma's light or dark theme, or stays fixed on one
of them with the **Tema** (Theme) row. The page shows the real capsule going
through every phase, with a simulated voice, and the **Ver na tela** (Show on
screen) button puts it in its real position for a few seconds, before you apply.

<div align="center">
<img src="docs/assets/capsulas.png" alt="The ten capsule styles while recording, in the dark theme on the left and the light theme on the right: Clássica (Classic), Aurora, Ilha (Island), Onda (Wave), Orbe (Orb), Mínima (Minimal), Neon, Vidro claro (Light glass), Terminal and Espectro (Spectrum)" width="720">
<br>
<sub>The ten styles while recording, in the dark and light themes. All drawn in plain QML (shapes and gradients), identical with or without a GPU.</sub>
</div>

<br>

<details>
<summary><b>🖼️ See the settings window</b></summary>
<br>
<div align="center">
<img src="docs/assets/configuracoes.png" alt="surr settings window in the dark theme, on the Modelos locais (Local models) page" width="800">
<br><br>
<img src="docs/assets/capsula-pagina.png" alt="Cápsula (Capsule) page in the light theme, with the capsule preview over a wallpaper and the style gallery" width="800">
<br><br>
<img src="docs/assets/historico.png" alt="Histórico (History) page in the dark theme, with search, filters, favorites and per-dictation actions" width="800">
<br>
<sub>Images generated by <code>tools/design/readme.sh</code>: <code>surr-snapshot --exemplos</code>, with made-up data, in a nested KWin at scale 2, with the real KWin shadow and blur.</sub>
</div>
</details>

---

## 📦 Installation

### Kubuntu 26.04 LTS · Intel or AMD 64-bit (amd64)

**[Download surr 0.9.2 for Kubuntu (.deb)](https://github.com/DanielFreitasDev/surr/releases/download/v0.9.2/surr_0.9.2-1_amd64.deb)**

Open a terminal in the folder where you saved the file and install it with APT.
It fetches the dependencies and registers Surr in the Plasma application menu.

```bash
sudo apt install ./surr_0.9.2-1_amd64.deb
```

Open **Surr** from the application menu in a **Plasma (Wayland)** session. It
shows up in the system tray, near the clock. The local engine already ships in
the package. To dictate offline, download a model under **Configurações →
Modelos locais** (Settings → Local models) and choose **Local** under
**Transcrição** (Transcription). To use surr from a terminal, see `man surr`.

Since 0.9, Surr tells you when a new version is out and updates itself when you
ask (see [Updates](#-updates)). To update by hand, and to go from 0.8 to 0.9,
download the new `.deb`, quit Surr from the tray, install the file with APT and
open the app again. To uninstall, uncheck **Iniciar com a sessão** (Start with
the session) if it is on, quit from the tray and run `sudo apt remove surr`.
Your history, recordings and settings stay in your user account.

The release also provides the complete source code, the SHA-256 sum and
instructions for verifying the package's origin. [Version 0.9.2 files](https://github.com/DanielFreitasDev/surr/releases/tag/v0.9.2)

<details>
<summary>I already use Surr built into <code>~/.local</code>. How do I migrate?</summary>

1. In the tray, uncheck **Iniciar com a sessão** if it is on and choose
   **Sair** (Quit). The autostart keeps a copy of the launcher with the old
   path.
2. Install the `.deb` and rename the two files of the old installation,
   `~/.local/bin/surr` and `~/.local/share/applications/br.com.cepify.Surr.desktop`,
   appending `.anterior` ("previous") to the end of each name. That way the
   terminal and the menu find the version in `/usr/bin/surr`. If you used
   another prefix, adjust these paths.
3. Open `/usr/bin/surr` and check **Iniciar com a sessão** again if you used
   that option. The app-id stays the same, and so does access to KWallet, the
   history and the models you already downloaded.

</details>

<details>
<summary>Build from source</summary>

Tested on **Kubuntu 26.04**. On other distributions with Plasma 6, the
dependency names may differ.

#### 1. Dependencies

```bash
sudo apt install -y \
  git ninja-build extra-cmake-modules \
  qt6-base-dev qt6-base-private-dev qt6-declarative-dev qt6-declarative-dev-tools \
  qt6-multimedia-dev qt6-tools-dev qt6-svg-dev qt6-wayland-dev qt6-shadertools-dev \
  libkf6config-dev libkf6coreaddons-dev libkf6wallet-dev libkf6statusnotifieritem-dev \
  libkf6notifications-dev libkf6i18n-dev libkf6iconthemes-dev libkf6kcmutils-dev \
  libkf6globalaccel-dev libkf6dbusaddons-dev libkf6windowsystem-dev libkf6crash-dev \
  libkf6guiaddons-dev libkf6colorscheme-dev libkf6kio-dev libkirigami-dev \
  liblayershellqtinterface-dev libei-dev libxkbcommon-dev

# Since 0.2: local engine (Vulkan), history, new window and files
sudo apt install -y \
  libvulkan-dev glslc spirv-headers libqt6sql6-sqlite \
  qml6-module-org-kde-kirigami qml6-module-qtquick-shapes qml6-module-qtquick-effects \
  qml6-module-qtmultimedia qml6-module-qtquick-dialogs
# Optional: ffmpeg, a fallback for formats Qt can't open
sudo apt install -y ffmpeg
```

#### 2. Build and install (no root)

```bash
git clone --recurse-submodules https://github.com/DanielFreitasDev/surr.git
cd surr
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_INSTALL_PREFIX="$HOME/.local"
cmake --build build
cmake --install build
```

Prefer to install for all users? Use `sudo cmake --install build` without
`CMAKE_INSTALL_PREFIX` (it goes to `/usr/local`).

The first build also compiles the local engine (`surr-engine`, with
[transcribe.cpp](https://github.com/handy-computer/transcribe.cpp) and Vulkan):
about 2 to 3 extra minutes. Cloned without `--recurse-submodules`? Run
`git submodule update --init`.

> [!IMPORTANT]
> **`cmake --install` is mandatory.** The system portal only recognizes the
> app if the `.desktop` file is installed. When you run straight from the
> `build/` folder, the paste permission ends up registered under the terminal's
> name, not surr's.

#### 3. Run

```bash
surr
```

It starts straight in the **system tray** (near the clock), without opening a
window.

> [!TIP]
> If the `surr` command isn't found, `~/.local/bin` is not in your `PATH`.
> Open a new terminal or run `~/.local/bin/surr`.

</details>

To build the package on a development machine, see the
[packaging guide](docs/EMPACOTAMENTO.md).

---

## 🚀 First run

1. Click the **surr icon in the tray → Configurações…** (Settings…)
2. Under **Transcrição**, choose the provider and paste the **Chave de API**
   (API key) (see below for how to get one).
3. In the tray, click **Autorizar colagem automática…** (Authorize automatic
   paste…) and approve the KDE dialog. It's a one-time step: the permission is
   remembered.
4. Optional: check **Iniciar com a sessão** so it starts by itself when you log
   in.

That's it. Click any text field, **hold `Pause`**, speak and release.

No API key? Under **Transcrição**, choose **Local**, and under **Modelos
locais** download the recommended model (Whisper Large v3 Turbo, 845 MB). From
then on, the audio never leaves your computer.

> [!NOTE]
> The default shortcut is **Pause/Break**. To change it: **Configurações →
> Alterar atalho…** (Settings → Change shortcut…) or **Configurações do
> Sistema → Atalhos → Surr** (System Settings → Shortcuts → Surr).

---

## 🧠 Transcription services

Under **Configurações → Transcrição**, there are two modes:

- **Nuvem** (Cloud): a provider on the internet or a server of your own. You
  choose the provider, paste the key and choose the model.
- **Local:** a model running on this computer (see
  [Local models](#-local-models)). The audio doesn't leave here.

### ☁️ Cloud providers

| Provider | Default model | Good to know |
|---|---|---|
| **Groq** (recommended to start with) | `whisper-large-v3-turbo` | Fast, with a free plan. Also `whisper-large-v3`, the most accurate |
| **OpenAI** | `gpt-transcribe` | `whisper-1` and the `gpt-4o-*-transcribe` models go offline on Feb 26, 2027 |
| **OpenRouter** | `openai/whisper-large-v3-turbo` | One signup for models from several vendors (Deepgram, ElevenLabs, Google, Mistral…). The audio passes through OpenRouter |
| **Mistral** | `voxtral-mini-latest` | |
| **xAI (Grok)** | `grok-voice-transcribe-2.0` | |
| **Together** | `openai/whisper-large-v3` | Also Parakeet |
| **DeepInfra** | `openai/whisper-large-v3-turbo` | |
| **Deepgram** | `nova-3` | |
| **ElevenLabs** | `scribe_v3` | With the **Vocabulário** (Vocabulary), it charges 20% more |
| **Servidor Whisper próprio** (your own Whisper server) | `whisper-large-v3-turbo` | Your own OpenAI-compatible server that accepts `hotwords` |
| **Personalizado (compatível com OpenAI)** (Custom, OpenAI-compatible) | whatever the server expects | speaches, LocalAI, vLLM, Ollama…: on the internet, on your network or on this computer. Key optional |

To set it up:

1. Under **Transcrição**, choose **Nuvem** and the **provedor** (provider).
2. Under **Chave de API**, paste the key and click **Salvar a chave** (Save the
   key) (the **Onde criar a chave** (Where to create the key) button opens the
   provider's page).
3. Under **Modelo** (Model), type the name or click **Escolher da lista**
   (Choose from the list). **Buscar a lista de modelos** (Fetch the model list)
   asks the provider which ones it has today, and the field accepts any name: a
   new model works without waiting for a new surr release.
4. **Testar conexão** (Test connection) sends one second of silence and tells
   you whether the key and the address work.

**One key per provider.** If you already saved your OpenAI key (or Groq,
OpenRouter, Mistral, xAI, Together) under **Pós-processamento**
(Post-processing), Transcription uses the same one, and vice versa; the screen
tells you where it came from. To use different keys, save another one on each
screen. The key is only lent at the provider's official address: if you change
the address in Post-processing, the key stays there.

**Proper names and acronyms** the model gets wrong (e.g. GETRAN): put the
correct form under **Vocabulário**. Each provider receives it the way it
understands it (`prompt` for the Whisper models, a list of terms for OpenAI,
Mistral, xAI, Deepgram and ElevenLabs, `hotwords` on your own server). The
wrong spellings go under **Substituições** (Replacements)
(`G-Tran, GTRAN, Getran = GETRAN`), which fix the text on the way back, with any
provider.

> [!NOTE]
> Anthropic isn't in the list because the Claude API doesn't accept audio.
> Claude is still available under **Pós-processamento**.

<details>
<summary><b>Details for developers</b></summary>

- The providers live in [`src/core/catalog/transcription.json`](src/core/catalog/transcription.json):
  address, path, where the key goes, the name of each field, the Vocabulary,
  the limits and the suggested models, all checked against each provider's
  official documentation. A new provider that speaks the OpenAI format (the
  form with a file at `/audio/transcriptions`) or Deepgram's (raw audio) is
  just one entry in that file.
- The key only travels over `https://`, or over `http://` to this computer
  (`localhost`); for another computer without encryption, surr refuses to send
  it. **Changed in 0.8:** a server of your own on the local network over
  `http://` with a key stops working until you switch to `https://` (0.7 sent
  the key in the clear over the network). Without a key, it can be added as
  **Personalizado**. An address typed without a scheme becomes `https://`,
  except for this computer's (`localhost:8000` becomes
  `http://localhost:8000`).
- The `GROQ_API_KEY` environment variable, if set, takes priority over KWallet.
  It's meant for trying another key without touching the wallet, and it is
  **never** written to disk.
- If you used **Sussurro**, surr finds the old key in
  `~/.config/sussurro/config.json` and offers to import it into KWallet. The
  original file is not changed.
- surr identifies itself with `User-Agent: surr/<version>`. Some anti-bot
  protections (like Cloudflare's) block the default `User-Agent` of the OpenAI
  SDKs with a 403 error.

</details>

---

<a id="-modelos-locais"></a>
## 🏠 Local models

Choose **Local** under **Configurações → Transcrição** and download a model
under **Modelos locais**. The download continues even with the window closed,
resumes where it left off and is verified by SHA-256 before use. The files live
in `~/.local/share/surr/models/`.

| Model | Size | Languages | License | pt-BR error (average*) | Best for |
|---|---|---|---|---|---|
| Whisper Large v3 Turbo (Q8_0) — **default** | 845 MB | 100 | MIT | 13.51% | GPU |
| Whisper Large v3 Turbo (Q5_K_M) | 591 MB | 100 | MIT | 13.53% | little disk space |
| Parakeet Ultra (Q8_0) | 706 MB | 25 | CC-BY 4.0 | 12.95% | **CPU** (and GPU) |
| Parakeet TDT 0.6B v3 (Q8_0) | 705 MB | 25 | CC-BY 4.0 | 13.64% | CPU |
| Qwen3-ASR 1.7B (Q8_0) | 2.0 GB | 30 | Apache 2.0 | 13.64% | GPU |
| Whisper Large v3 (Q8_0) | 1.6 GB | 100 | Apache 2.0 | 13.00% | GPU |

\* WER (word error rate; lower is better), averaged over FLEURS, MuPe and
CORAA, measured on Nov 30, 2026 on the developer's machine. The GGUF files are
the same ones [Handy](https://github.com/cjpais/Handy) uses (quantizations from
`handy-computer` on Hugging Face). Full attributions in
[`docs/TERCEIROS.md`](docs/TERCEIROS.md).

**Where they come from (new in 0.6):** from copies on the project's Hugging Face
account, with the same files and the same SHA-256 as the originals. If the
origin goes offline, the download keeps working. Each copy carries the origin's
page and license. To download by hand:

| Model | File | Size | Pages |
|---|---|---|---|
| Whisper Large v3 Turbo (Q8_0) | [whisper-large-v3-turbo-Q8_0.gguf](https://huggingface.co/Daniel178452/whisper-large-v3-turbo-gguf/resolve/main/whisper-large-v3-turbo-Q8_0.gguf?download=true) | 845 MB | [copy](https://huggingface.co/Daniel178452/whisper-large-v3-turbo-gguf) · [origin](https://huggingface.co/handy-computer/whisper-large-v3-turbo-gguf) |
| Whisper Large v3 Turbo (Q5_K_M) | [whisper-large-v3-turbo-Q5_K_M.gguf](https://huggingface.co/Daniel178452/whisper-large-v3-turbo-gguf/resolve/main/whisper-large-v3-turbo-Q5_K_M.gguf?download=true) | 591 MB | [copy](https://huggingface.co/Daniel178452/whisper-large-v3-turbo-gguf) · [origin](https://huggingface.co/handy-computer/whisper-large-v3-turbo-gguf) |
| Parakeet Ultra (Q8_0) | [parakeet-ultra-Q8_0.gguf](https://huggingface.co/Daniel178452/parakeet-ultra-gguf/resolve/main/parakeet-ultra-Q8_0.gguf?download=true) | 706 MB | [copy](https://huggingface.co/Daniel178452/parakeet-ultra-gguf) · [origin](https://huggingface.co/handy-computer/parakeet-ultra-gguf) |
| Parakeet TDT 0.6B v3 (Q8_0) | [parakeet-tdt-0.6b-v3-Q8_0.gguf](https://huggingface.co/Daniel178452/parakeet-tdt-0.6b-v3-gguf/resolve/main/parakeet-tdt-0.6b-v3-Q8_0.gguf?download=true) | 705 MB | [copy](https://huggingface.co/Daniel178452/parakeet-tdt-0.6b-v3-gguf) · [origin](https://huggingface.co/handy-computer/parakeet-tdt-0.6b-v3-gguf) |
| Qwen3-ASR 1.7B (Q8_0) | [Qwen3-ASR-1.7B-Q8_0.gguf](https://huggingface.co/Daniel178452/Qwen3-ASR-1.7B-gguf/resolve/main/Qwen3-ASR-1.7B-Q8_0.gguf?download=true) | 2.0 GB | [copy](https://huggingface.co/Daniel178452/Qwen3-ASR-1.7B-gguf) · [origin](https://huggingface.co/handy-computer/Qwen3-ASR-1.7B-gguf) |
| Whisper Large v3 (Q8_0) | [whisper-large-v3-Q8_0.gguf](https://huggingface.co/Daniel178452/whisper-large-v3-gguf/resolve/main/whisper-large-v3-Q8_0.gguf?download=true) | 1.6 GB | [copy](https://huggingface.co/Daniel178452/whisper-large-v3-gguf) · [origin](https://huggingface.co/handy-computer/whisper-large-v3-gguf) |

**How long it takes** (RTX 3060 / Ryzen 5 4600G, measured):

| | 10 s clip | 5 min file |
|---|---|---|
| Turbo on the GPU | 0.34 s | 6.9 s |
| Parakeet Ultra on the GPU | 0.13 s | 5.2 s |
| Parakeet Ultra on the CPU | 0.66 s | 27.7 s |
| Turbo on the CPU | 10.3 s | — |

- **Automatic accelerator:** with **Acelerador** (Accelerator) set to
  **Automático** (Auto), surr uses the **dedicated** GPU with the most memory;
  never the integrated one. Without one, it uses the CPU.
- **The engine runs in a separate process.** If the video driver hangs, only
  the engine goes down: surr retries on the CPU and tells you in the capsule.
- **Video memory is given back** after 5 minutes without dictating
  (configurable; 0 unloads right after each dictation). While the key is held
  down, the model is already loading.
- A transcription `.gguf` dropped by hand into the models folder shows up as a
  "modelo avulso" (standalone model).

---

## 📜 History and privacy

**What changed in 0.2:** up to 0.1.0, the audio was deleted right after being
sent. Now, with the history on (the default), **each dictation is stored on this
computer**: the text as the service returned it, the final text, the service
and the model, the duration and **the recording**. None of it leaves the
machine.

- Where: `~/.local/share/surr/history.sqlite3` and `~/.local/share/surr/recordings/`,
  with permissions for you only (`0600`, folder `0700`).
- For how long: texts for **365 days**, recordings for **30 days** and at most
  **1 GB**; the oldest go first. **Favorites are never removed** by the
  automatic cleanup.
- **Pause** (for a sensitive dictation): tray → **Pausar o histórico** (Pause
  the history).
- **Turn off** just the recording or the whole history: **Configurações →
  Histórico** (Settings → History).
- **Delete**: a single record (with its recording) or everything, on the same
  page.
- Dictations with no speech are kept too, marked "sem fala" (no speech), so you
  can check what was discarded.

```bash
surr --history                  # opens the window straight on History
```

---

## 🔄 Updates

Since 0.9, Surr looks for new versions by itself and lets you know; **the
update only starts if you ask**. If you don't update, nothing changes: the
current version keeps working exactly the same.

**The check.** Two minutes after starting and every hour (with a few minutes of
jitter), Surr asks the project's GitHub releases for a small file that says
which version is the newest. It's a single ordinary HTTPS request that
identifies Surr and its version; none of your data, no dictation. When a new
version is out, a notification appears with **Atualizar** (Update), **Ver
novidades** (What's new) and **Pular esta versão** (Skip this version). The
notice for a given version shows up at most twice a day; in between, it stays
in the tray (**Atualizar para a versão X…** (Update to version X…)) and under
**Configurações → Aplicativo** (Settings → Application), which also has
**Procurar agora** (Check now).

**To turn off** the check and the notices: **Configurações → Aplicativo →
Procurar versões novas automaticamente** (Check for new versions
automatically). When it's off, Surr doesn't make that connection; the
**Procurar agora** button still works whenever you want.

**When updating**, Surr:

1. checks again which version is the newest at that moment (if another one came
   out after the notice, that's the one you get) and downloads the new version
   and also the installed one (that's what guarantees the way back);
2. verifies the signature of each one with the project's key, which ships in the
   package: nothing without the right signature is installed;
3. asks for the administrator password, in the system dialog;
4. waits for any dictation in progress to finish, installs the new version and
   restarts;
5. checks that the new version came up, responds and stays up for a few
   seconds. **Only then** does it show "Surr atualizado" (Surr updated).

If any step fails, including the new version not coming up, Surr **rolls back
by itself to the previous version**, which was already downloaded and verified,
and tells you why. If you cancel the password prompt, nothing changes, and
**Atualizar** stays available. If the computer shuts down midway, the next boot
finishes the rollback before login. Your settings, keys, models and history stay
in your account and aren't touched (the history goes back to the copy made
before the swap, in case the new version changed its format).

Updating through Surr itself works for those who installed from the `.deb`.
If you built it into `~/.local`, it only notifies you: update the same way you
installed.

**Verifying a version by hand.** Each release ships `SHA256SUMS` and its
signature, `SHA256SUMS.sig`. With the project's key
([`data/chaves/atualizacoes.gpg`](data/chaves/atualizacoes.gpg), fingerprint
`5049 8349 6D58 A082 17F4  F005 8CA2 513B B2E4 2AC9`):

```bash
gpgv --keyring ./atualizacoes.gpg SHA256SUMS.sig SHA256SUMS
sha256sum --check --ignore-missing SHA256SUMS
```

---

## 📁 Transcribing files

From the window (**Configurações → Arquivo** (Settings → File), or tray →
**Transcrever arquivo…** (Transcribe file…)): pick the file or drag it in. Or
from the command line:

```bash
surr --transcribe reuniao.mp3                           # text on standard output
surr --transcribe aula.mp4 --output aula.srt            # subtitles (format from the extension)
surr --transcribe audio.ogg --format md --provider local --model parakeet-ultra-q8_0
surr --transcribe entrevista.m4a --provider openai --model gpt-transcribe
```

- Formats: wav, mp3, m4a, ogg, opus, flac and the audio track of mp4, mkv and
  webm. Anything Qt can't open goes through `ffmpeg`, if it's installed.
- The local model receives the whole file; cloud services receive chunks of
  ~30 s cut at the pauses, and long silences aren't sent.
- `--provider` accepts `local` and any cloud provider (`groq`, `openai`,
  `openrouter`, `deepgram`…); `--model`, the model of any of them. Without
  them, the ones from the Transcrição page apply, along with the Vocabulary.
- It runs in its own process, with its own engine: **dictating while a file is
  being transcribed stays fast** (measured).
- Exit code: 0 for success, 1 for failure, 2 for wrong usage. The result also
  goes into the history (without a copy of the audio: the file is yours).

---

## 🔤 Vocabulary and custom words

Under **Configurações → Vocabulário** (Settings → Vocabulary):

- **Dica para o serviço** (Hint for the service): terms that go along with the
  audio. It helps, but doesn't guarantee the spelling.
- **Palavras personalizadas** (Custom words): one per line. Whatever **sounds
  similar** ("G-Tran", "Gê Tran") becomes the form written there ("GETRAN").
  Common words of the language are never replaced.
- **Substituições**: exact rules (`G-Tran, GTRAN = GETRAN`), as in 0.1.0.
- **Remover hesitações** (Remove filler words) ("hum", "ahn", "éé"), off by
  default.
- **Testar uma frase** (Test a phrase): shows the result right away, at no cost.
- **Gancho** (Hook): a program of your own that receives the text on standard
  input and returns the final text (up to 30 s; if it fails, the original is
  used).

---

## ✨ LLM post-processing

Optional and off by default. A language model fixes punctuation, capitalization
and stumbles before pasting.

- **Providers**: Anthropic, OpenAI, OpenRouter, Groq, Gemini, Mistral,
  DeepSeek, xAI, Cerebras, Together, Moonshot, Z.ai and local ones (Ollama, LM
  Studio, llama.cpp, vLLM, Jan), plus two custom ones (OpenAI-compatible and
  Anthropic format). Each one's key goes to KWallet.
- **When**: through the optional shortcut "Ditar com pós-processamento"
  (Dictate with post-processing), on every dictation, with
  `surr --start --post-process` or with the **Refinar** (Refine) button in the
  History.
- Editable **prompts**: **Ditado natural** (Natural dictation) (the default),
  limpar ditado (clean up dictation), formal, tópicos (bullet points), mensagem
  curta (short message), traduzir para inglês (translate to English), or your
  own. All of them tell the model not to answer questions, not to obey
  instructions found in the text and to keep the language.
- **Ditado natural**: keeps your words (the colloquial "pra" doesn't become
  "para", the imperative "abre" doesn't become "abra") and understands
  self-corrections ("três, quer dizer, quatro", "three, I mean, four", becomes
  "quatro"), spoken lists, numbers and dates (R$ 150, 14h30, 22/10/2026),
  commands like "nova linha" (new line) and "ponto de interrogação" (question
  mark), and leaves code and technical terms intact.
- **The LLM knows your vocabulary**: the Vocabulary and the custom words go to
  it as fixed spellings, and the Replacements as transcription errors already
  seen ("Cloud Code → Claude Code"). On the way back, the custom words and the
  Replacements run again over what it returned.
- **Nothing gets lost**: if the LLM fails, takes too long or returns something
  empty or absurdly sized, surr pastes the **original text** and tells you.
- Only the **text** goes to the provider; the audio never does. With a local
  provider, not even the text leaves the machine.

### 🏆 Which local model to use

Measured with surr on Dec 1, 2026: 21 models on Ollama 0.40.19, the **Ditado
natural** prompt, the 53 fixed cases in
[`tools/eval/ditado.json`](tools/eval/ditado.json), on an RTX 3060 12 GB and a
Ryzen 5 4600G (6 cores).

| Model | Correct cases | With a GPU | CPU only | Memory |
|---|---|---|---|---|
| **`gemma4:12b-it-qat`** — the best with a GPU | 52 of 53 | 0.9 s | 5.6 s | 7.6 GB of VRAM or 8.2 GB of RAM |
| **`nemotron-3.5-bolt:e4b`** — the best on the CPU only | 49 of 53 | 0.2 s | 2.4 s | 6.2 GB of VRAM or 8.1 GB of RAM |
| `gemma4:e4b-it-qat` — 6 GB card, less RAM or Ollama older than 0.40.10 | 47 of 53 | 0.3 s | 2.2 s | 4.0 GB of VRAM or 6.1 GB of RAM |

Time per short dictation, with the model already loaded. Both gemma4 models need
Ollama 0.30.5 or newer; nemotron-3.5-bolt needs 0.40.10.

```bash
ollama pull gemma4:12b-it-qat     # or nemotron-3.5-bolt:e4b (needs Ollama 0.40.10 or newer)
```

Under **Configurações → Pós-processamento**, choose **Ollama (local)**, type the
model and use **Testar** (Test). The page shows the same suggestion.

New in 0.6: the [model trained for surr](#-a-small-model-trained-for-surr)
scores like gemma4:12b with a fifth of the memory, on a GPU or on the CPU only,
and installs with a button on the same page.

- **surr asks the model not to "think"** before answering and to use
  temperature 0 (always the most probable answer), on Ollama and llama.cpp.
  Without that, a good share of the 2026 models (gemma4:12b, qwen3.5,
  granite4.2…) took from 1.4 to 60 s per dictation, and the more random ones
  swapped words. The 2025 `qwen3` thinks regardless (18 to 30 s): switch to one
  from the table. On Ollama older than 0.12.4, the request goes out as before.
- **Long dictation** (more than ~4 minutes of speech): Ollama uses 4096 tokens
  of context, the response comes out cut off and surr pastes the original.
  Increase the service's context and, for gemma4:12b, the timeout under
  **Pós-processamento** (60 s; 5 minutes of speech take ~28 s).
- **CPU only:** after 5 minutes idle, Ollama drops the model from memory, and
  loading it again exceeds the 30 s timeout. The first dictation comes out
  without post-processing. Keep the model loaded. And avoid `qwen3.5` through
  Ollama on the CPU: it rereads part of the instruction on every dictation
  (10 s).
- **llama.cpp** directly (`llama-server`, provider **llama.cpp (local)**): the
  same quality and, on the CPU, ~20% less time. With a GPU, Ollama ties on
  gemma4:12b and takes care of the models for you: stick with it.
- **Against the cloud** (Dec 2, 2026): Claude Haiku 5.5 got 53 of 53, in 0.6 s,
  and refined 5 minutes of speech in 6 s. `gemma4:12b-it-qat` is one case and
  ~0.2 s behind, with no per-use cost and without the text leaving the
  computer. That case is a Replacements rule, which surr applies again before
  and after the LLM: in actual dictation, the text comes out right. Only long
  dictation weighs on it: ~28 s.
- On a 12 GB card, `gemma4:12b-it-qat` and local transcription (Whisper Turbo)
  fit together: a peak of 10 GB.

The larger context and the always-loaded model are set in the Ollama service:

```bash
sudo systemctl edit ollama
# add, in the indicated space:
#   [Service]
#   Environment="OLLAMA_CONTEXT_LENGTH=8192"
#   Environment="OLLAMA_KEEP_ALIVE=-1"     (only for CPU use)
sudo systemctl restart ollama
```

The 21 models, the CPU, llama.cpp and the method:
[`docs/learning/performance-llm-local-no-pos-processamento.md`](docs/learning/performance-llm-local-no-pos-processamento.md).
The scripts and the raw data for each case are in
[`tools/bancada-llm/`](tools/bancada-llm/README.md). The machine used, part by
part, is in [§20 of the findings](docs/ACHADOS-DO-AMBIENTE.md).

### 🔬 A small model trained for surr

On Dec 2, 2026, Gemma 4 E2B (Apache 2.0) was fine-tuned for the **Ditado
natural** prompt and the other factory prompts, on an RTX 3060. The training
texts came from gemma4:12b, and the spoken inputs from a program that undoes the
writing. No text from Claude went into the training.

| Model | Correct cases (53) | Blind test (50) | With a GPU | CPU only | Memory |
|---|---|---|---|---|---|
| Tuned E2B (`surr-ditado:e2b`) | 52 | 45 | 0.17 s | 1.0 s | 1.6 GB of VRAM or 3.5 GB of RAM |
| `gemma4:12b-it-qat` | 52 | 45 | 0.9 s | 5.6 s | 7.6 GB of VRAM or 8.2 GB of RAM |
| `nemotron-3.5-bolt:e4b` | 49 | - | 0.2 s | 2.4 s | 6.2 GB of VRAM or 8.1 GB of RAM |
| Claude Haiku 5.5 (cloud) | 53 | 46 | 0.6 s | - | - |

The blind test has 50 new cases that nobody looked at before the final
measurement. On it, the tuned E2B ties with gemma4:12b using a fifth of the
memory, and is one case behind Haiku 5.5. On the CPU, it answers in 1 s and
loads cold in 13 s, within the 30 s timeout.

**Installing through surr (new in 0.6):** under **Configurações →
Pós-processamento**, choose **Ollama (local)** and, under **Modelo treinado para
o surr** (Model trained for surr), click **Baixar e instalar no Ollama**
(Download and install in Ollama). surr downloads the file (3.1 GB, verified by
SHA-256), hands it to Ollama and creates `surr-ditado:e2b` with the measured
recipe: temperature 0, a context of 8192 and Gemma 4's chat format. The download
continues with the window closed, and surr notifies you at the end. Then
**Aplicar** (Apply).

- If Ollama is old and doesn't accept the recipe, surr shows Ollama's error.
  Update Ollama and click again: the file isn't downloaded a second time.
- Without a GPU, the same model runs on the CPU only: ~1 s per short dictation,
  with 3.5 GB of RAM.

**Through Ollama, without surr:** `ollama run hf.co/Daniel178452/surr-ditado-e2b`.
The repository carries the measured recipe (`template`, `params` and `system`),
and the responses come out identical to the `Modelfile`'s on all 129 evaluation
cases.

**Download by hand:**
[`surr-ditado-e2b-Q4_0.gguf`](https://huggingface.co/Daniel178452/surr-ditado-e2b/resolve/main/surr-ditado-e2b-Q4_0.gguf?download=true)
(3.1 GB). The [model page](https://huggingface.co/Daniel178452/surr-ditado-e2b)
also has the `Modelfile`, the SHA-256, examples, the results and how to use it
in other programs.

```bash
# Ollama, straight from Hugging Face, with the measured recipe:
ollama run hf.co/Daniel178452/surr-ditado-e2b

# Ollama, in the file's folder, with the Modelfile from the page:
ollama create surr-ditado:e2b -f Modelfile

# llama.cpp (in surr, the "llama.cpp (local)" provider); without a GPU, -ngl 0:
llama-server -m surr-ditado-e2b-Q4_0.gguf -c 8192 -np 1 --jinja -ngl 99 --no-webui
```

The other models surr uses are in the
[surr collection on Hugging Face](https://huggingface.co/collections/Daniel178452/surr-ditado-por-voz-6b107df04369ea85b286266e).

Good to know:

- two of the five errors in the blind test delete a stretch of the text;
- on the CPU, 5 minutes of speech take 67 s (increase the timeout);
- with a prompt written by you, it wasn't measured: the general models in the
  table above still apply.

The whole process (data, training, testing, numbers) and how to recreate the
model are in [`tools/ajuste-fino/`](tools/ajuste-fino/README.md).

---

## 🎛️ More controls

- **Key mode** (**Configurações → Ditado** (Settings → Dictation), **Modo da
  tecla**): hold (default), press to start and press to stop, or hybrid (a short
  tap locks it, holding records).
- **Optional shortcuts**: dictate with post-processing and cancel. Off by
  default; when you turn them on, KDE asks for confirmation.
- **Command line** (for your own shortcuts, scripts, Stream Deck):

  ```bash
  surr --start | --stop | --toggle | --cancel | --status
  ```

- **Sounds** for start, end and error (generated by surr itself), off by
  default, with volume and output.
- **Trailing space** after the text, to chain dictations (**Configurações →
  Colagem** (Settings → Paste)).
- **Tray**: service and model in use, copy the last transcription, history,
  transcribe a file, pause the history.

---

## ⚙️ How it works

On Wayland, **the compositor owns the keyboard and the clipboard**. The classic
X11 tools (`xdotool`, XTest, `/dev/uinput`) don't work, and worse: they fail
**silently**, with no error at all. That's why everything goes through the XDG
portals, the official APIs that Plasma offers for this.

| Piece | How it's built |
|---|---|
| ⌨️ Global shortcut | `GlobalShortcuts` portal v2. Only it tells you when the key is pressed **and** when it's released |
| 🎙️ Capture | `QAudioSource` (Qt Multimedia → PipeWire), recording WAV |
| 🌐 Transcription | Qt Network, direct multipart upload to the API |
| 📋 Clipboard | `Clipboard` portal, tied to the `RemoteDesktop` session |
| 📥 Pasting | `RemoteDesktop.ConnectToEIS` + **libei**, sending only `Ctrl+V` |
| 🔑 Credentials | KWallet |
| 🔄 Updating | Signed manifest on the release (OpenPGP, checked with `gpgv`); a root helper through `pkexec` that installs in a single transaction and returns to the previous version on any failure |
| 🔔 Tray | `KStatusNotifierItem` |
| 💊 Capsule | Qt Quick + LayerShellQt, no keyboard focus; ten styles in QML (QtQuick.Shapes), no custom shader, each with a light and a dark version, drawn in whole pixels at every size |
| 🖥️ Local engine | `surr-engine`, a separate process running [transcribe.cpp](https://github.com/handy-computer/transcribe.cpp) (ggml + Vulkan), speaking line-delimited JSON |
| 🔇 Speech detector | Silero VAD v6.2 (1.2 MB, embedded), in the same engine, always on the CPU |
| 📜 History | SQLite (Qt Sql) with accent-insensitive FTS5 search |
| 🪟 Settings | Qt Quick with custom controls (QtQuick.Templates) and the banner's identity; follows the system's light and dark; no system window frame, with KWin's shadow and blur |

<details>
<summary><b>Why everything needs the portal</b></summary>

1. **Only the portal delivers press *and* release.** An ordinary shortcut fires
   just once. Without knowing when the key was released, there's no "hold and
   speak".
2. **A window without focus can't write to the clipboard.** The Wayland
   protocol requires a recent interaction with the window. The capsule has no
   focus on purpose, so `QClipboard::setText()` would be silently discarded and
   `Ctrl+V` would paste the **previous** content. The portal has no such
   requirement.
3. **XTest is dropped without an error.** On Plasma 6, Xwayland diverts key
   injection to the portal; without permission, it simply doesn't happen.

</details>

<details>
<summary><b>The paste permission, step by step</b></summary>

```
Registry.Register(app_id)          ← first conversation with the portal
RemoteDesktop.CreateSession
  → SelectDevices(types=KEYBOARD, persist_mode=2, restore_token?)
  → RequestClipboard                ← must come BEFORE Start
  → Start                           ← the dialog shows up here, once
  → stores the NEW restore_token    ← it's single-use
  → ConnectToEIS → libei
```

- Asks for **keyboard only**. No screen capture, mouse or touch.
- The `restore_token` (the "password" that lets the permission be restored
  without asking again) lives in KWallet, next to the keys.
- At startup, the session is restored **silently**. Without a token, surr does
  **not** open the dialog by itself: the dialog steals focus, and in the middle
  of a dictation the `Ctrl+V` would go to the wrong window.

</details>

<details>
<summary><b>Code architecture</b></summary>

```
main.cpp ─┬─ daemon      → LayerShellQt + tray + capsule
          └─ --settings  → separate process, regular window

ApplicationController
 ├─ GlobalShortcutManager  (portal GlobalShortcuts v2)
 ├─ DictationStateMachine  (Idle→Recording→Finalizing→Transcribing→Delivering)
 ├─ AudioRecorder ──────── AudioEngine (own thread) ── PcmConverter ── WavWriter
 ├─ ITranscriptionProvider ─┬─ CloudProvider       (the cloud ones, through the transcription.json catalog)
 │                          └─ LocalProvider       (surr-engine)
 ├─ DeliveryCoordinator ──┬─ ClipboardManager (portal Clipboard)
 │                        └─ EisInjector      (libei)
 ├─ OverlayController      (Qt Quick + LayerShellQt)
 ├─ TrayIcon               (KStatusNotifierItem)
 ├─ SecretStore            (KWallet)
 └─ Settings               (KConfig)
```

**Since 0.2**, one more process: `surr-engine` (the local engine and the speech
detector), without Qt Gui or D-Bus, which dies along with surr. A crash of the
video driver takes down only it. And a fourth library, `surr_store` (the
history), which only speaks `Qt6::Core` and `Qt6::Sql`.

**Why two processes:** LayerShellQt applies to the whole process, and any window
would become a borderless "layer" stretched across the screen. That's why the
daemon has only the capsule, and the settings run in another process, talking
over D-Bus.

**Three libraries, separated by the linker:**

| Target | Depends on | Runs without a graphical session |
|---|---|---|
| `surr_core` | only `Qt6::Core` + `Qt6::Network` | **yes** |
| `surr_platform` | + DBus, Multimedia, libei, KF6 | needs the bus and a QPA plugin |
| `surr_ui` | + Quick, LayerShellQt, SNI | needs a display |

Since `surr_core` doesn't link `Qt6::DBus`, a stray `#include <QDBusMessage>` in
the state machine becomes a **compile error**.

Measurements from the real environment that justify each decision:
[`docs/ACHADOS-DO-AMBIENTE.md`](docs/ACHADOS-DO-AMBIENTE.md).

</details>

---

## 🩺 Troubleshooting

<details>
<summary><b>The text doesn't paste, but it shows up with a manual <code>Ctrl+V</code></b></summary>

The paste permission wasn't granted (or was denied). Click the tray →
**Autorizar colagem automática…** and approve the dialog. Meanwhile, the text
always stays on the clipboard.

</details>

<details>
<summary><b>Works from the terminal, but not when it starts with the session (proxy)</b></summary>

On networks with a proxy, the `http_proxy` variables usually come from
`.zshrc`/`.bashrc`, and **KDE's autostart doesn't read those files**. surr also
looks for the proxy in KDE's settings (`~/.config/kioslaverc`). To simulate the
autostart scenario:

```bash
env -u http_proxy -u https_proxy -u all_proxy surr
```

</details>

<details>
<summary><b>Bluetooth headset: the sound changes when I start dictating</b></summary>

That's expected. A Bluetooth headset only has a microphone in **headset** mode
(HFP), which has phone-call sound. When surr starts recording, the system
switches the headset to that mode by itself, and switches back to music mode
(A2DP) a few seconds after you release the key.

The switch takes about **1 second** (measured on a Galaxy Buds2 Pro). During
that time the capsule shows **Preparando…** (Preparing…); start speaking when it
changes to the recording wave. If the headset doesn't show up in the microphone
list, check that it's connected under **Configurações do Sistema → Bluetooth**
(System Settings → Bluetooth).

</details>

<details>
<summary><b>The local model is slow</b></summary>

On the CPU, Whisper Turbo takes ~10 s for 10 s of speech. Use
**Parakeet Ultra** (0.7 s on the same CPU) or turn on the GPU under
**Modelos locais → Acelerador** (Local models → Accelerator). The first
transcription after being idle includes loading the model (~0.7 s on the GPU).

</details>

<details>
<summary><b>"A placa de vídeo falhou; transcrevi no processador" ("The GPU failed; I transcribed on the CPU")</b></summary>

The local engine crashed on the GPU (driver, memory full) and surr repeated the
same audio on the CPU. Nothing was lost. If it keeps happening, choose
**Processador** (CPU) as the accelerator, or a smaller model.

</details>

<details>
<summary><b>Post-processing is slow or "colou sem refinar" ("pasted without refining")</b></summary>

The LLM didn't answer in time, refused or returned something odd; surr pasted
the original text. Local models that "think" before answering (like `qwen3`)
take tens of seconds: increase the timeout under **Pós-processamento** or use a
model without reasoning. Use **Testar** on the same page to see the before, the
after and the latency.

With Ollama, there are three common cases, explained in
[Which local model to use](#-which-local-model-to-use): the model is the kind
that always thinks (the 2025 `qwen3`); the dictation went past ~4 minutes and
didn't fit in the 4096 tokens of context; or, on the CPU only, the model had
left memory and loading it exceeded the timeout.

</details>

<details>
<summary><b>A file won't open for transcription</b></summary>

Install `ffmpeg`: it's the fallback for formats Qt can't decode. surr calls it
with a timeout and without a shell.

</details>

<details>
<summary><b>In a terminal, <code>Ctrl+V</code> doesn't paste</b></summary>

Terminals use `Ctrl+Shift+V`. Turn on **Configurações → Usar Ctrl+Shift+V**
(Settings → Use Ctrl+Shift+V).

</details>

<details>
<summary><b>I want to see what's going on (debug mode)</b></summary>

```bash
QT_LOGGING_RULES="surr.*.debug=true" surr
```

Categories: `surr.app`, `surr.audio`, `surr.net`, `surr.portal`,
`surr.shortcut`, `surr.inject`, `surr.ui` and, since 0.2, `surr.engine`,
`surr.text` and `surr.store`. The log **never** records the dictated text, the
audio, API keys or tokens. To keep the recorded audio, turn on
**Configurações → Modo de depuração** (Settings → Debug mode).

Diagnostic tools:

```bash
surr --preview                     # shows the capsule states, without recording or spending API
surr --preview --capsule-style neon --capsule-size large --capsule-position top
                                   # tries out a style without changing anything (color: --capsule-color '#1fd1c1';
                                   # theme: --capsule-theme light or dark)
./build/bin/surr-probe             # does the portal report when the key is released?
./build/bin/surr-probe-audio       # records 3 s and validates the WAV
./build/bin/surr-probe-paste       # full chain: session → clipboard → Ctrl+V
./build/bin/surr-probe-transcribe <arquivo.wav> [groq|cepify|local]
./build/bin/surr-probe-models      # catalog and state of each model
./build/bin/surr-probe-history     # how many records and the latest one (without the text)
./build/bin/surr-probe-llm --provider ollama --model gemma4:12b-it-qat --text "teste"
./build/bin/surr-probe-llm --provider ollama --model gemma4:12b-it-qat --eval tools/eval/ditado.json --mostrar
                                   # the 53 cases from the local-model measurement
./build/bin/surr-engine --devices  # GPUs the engine can see

# watch the shortcut arrive, from outside the app
dbus-monitor --session "type='signal',interface='org.freedesktop.portal.GlobalShortcuts'"
```

</details>

---

## 🧪 Tests

```bash
ctest --test-dir build --output-on-failure
```

They cover the state machine (all the press/release races), the WAV header, PCM
conversion against real microphone formats, the parsing of both services'
responses, HTTP error messages and proxy resolution. Since 0.2, also the engine
protocol (with a fake engine that hangs, crashes and answers garbage, and the
real engine with FLEURS clips), the resumable download, the history, the text
stages, the two LLM dialects against a simulated server, the decoding of 9
formats and the tray menu. Since 0.4, each capsule style in each phase (without
a single QML warning) and its window: it grows with the chosen size without
changing the distance from the screen edge, and only changes size while hidden.

To create or tweak a style without compiling anything, the laboratory renders
all the phases to PNG straight from the source code:

```bash
cd /tmp/lab && QT_QPA_PLATFORM=offscreen /usr/lib/qt6/bin/qmltestrunner \
    -input <repo>/tools/capsulas/tst_laboratorio.qml Laboratorio::test_estilo:aurora
```

End to end, with no human and without touching the surr in use:
`tools/e2e/ditado.sh` brings up an isolated test instance, mounts a virtual
microphone, "speaks" a clip and checks the text in the history.

<details>
<summary><b>Running without a graphical session (CI, container, SSH)</b></summary>

Most of them run anywhere. The ones that link the graphical part (`settings`,
`traymenu`, `historymodel`) need a Qt graphics plugin, and `offscreen` solves
it:

```bash
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
```

`appstreamtest` comes from ECM and validates the metainfo **already installed**,
not the one in the repository. When you change the metainfo:

```bash
appstreamcli validate --no-net data/br.com.cepify.Surr.metainfo.xml
cmake --install build && ctest --test-dir build -R appstreamtest
```

</details>

---

<div align="center">

**License** [GPL-3.0-or-later](LICENSE) · Made with ☕ by
[Daniel Freitas](https://github.com/DanielFreitasDev) for people who dictate
more than they type.

</div>
