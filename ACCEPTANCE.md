# ACCEPTANCE.md — surr's contract

This file defines what **done** means in this project. What decides it is not an
opinion from reading code: it is the exit code of `./verify.sh`.

```bash
./verify.sh     # exits 0 = PASSED · exits 1 = FAILED
```

---

## What it is for

Dictating by voice into any KDE Plasma 6 application on Wayland: hold the Pause
key, speak, release, and the text appears where the cursor already was.

---

## Done is this

Twenty-six checks (twelve since 0.1.0, eight new in 0.2, three in 0.7, two in
0.9 and one in 0.10). Each is decided by the machine alone, with no network and
no graphical session. `./verify.sh` runs them all, prints ✔/✘ per check and
exits 0 only if all pass. Nothing here changes the project, the installation in
`~/.local` or `~/.config/surrrc`: the build and the test installation go to a
temporary directory, deleted at the end.

| # | Check | What it promises | How it is proved | What I would have to break to turn it red |
|---|---|---|---|---|
| 1 | `build` | The repository builds from scratch. | `cmake -S . -B <tmp> -G Ninja -DCMAKE_BUILD_TYPE=Release` + `cmake --build` → rc 0 | Any compile error, a missing dependency, or a DBus/GUI `#include` inside `src/core/`. |
| 2 | `install` | `cmake --install` produces the five artifacts the portal and Plasma need to find. | `cmake --install` into a temporary prefix; `bin/surr`, the `.desktop`, the `.metainfo.xml`, the icon and `surr.notifyrc` exist | Deleting an `install(...)` from `data/CMakeLists.txt`. |
| 3 | `tests` | The whole suite passes. | `QT_QPA_PLATFORM=offscreen ctest` → rc 0 and `100% tests passed` | Breaking the state machine, the WAV header, the PCM conversion, the providers' parsing, the HTTP error mapping, the proxy resolution or the `Settings` defaults. |
| 4 | `layers` | `surr_core` stays free of GUI, DBus, Quick, Multimedia, KConfig and KWallet — that is what keeps the tests running without a graphical session. Since 0.2, `surr_store` (history) too: only Core and Sql. | `nm --undefined-only` on `libsurr_core.a` and `libsurr_store.a` cites none of those symbols | Linking `Qt6::DBus` into `surr_core` and using it in the state machine; or using `QGuiApplication` in `surr_store`. |
| 5 | `no-x11` | No `xdotool`, XTest, `/dev/uinput` or `ydotool` — on Wayland they fail **silently**, with no error and no exception. | `grep` over `src/` and `tools/` finds none | A future session "fixing the paste" by calling `ydotool`. |
| 6 | `no-blocking` | No nested event loop on the main thread, which would reorder the portal's `Activated`/`Deactivated` signals and break push-to-talk. | `grep` finds no `QEventLoop` or `waitForFinished`; there is exactly **one** blocking D-Bus call (`QDBus::Block`), in `src/main.cpp` — the `Registry.Register` | Replacing a portal `asyncCall` with a synchronous call, or opening a `QEventLoop` to "wait for the reply". |
| 7 | `clean-log` | No log records an API key, a restore token, audio or the dictated text. Since 0.2, no prompt, no LLM response and no history text either. Only sizes, durations and codes. | A parser sweeps every `qCDebug`/`qCInfo`/`qCWarning`/`qCCritical` in `src/`, ignores the text between quotes and the `.size()`/`.length()` | Adding `<< apiKey`, `<< result.text` or `<< entry.finalText` to a log. |
| 8 | `qml-enum` | The capsule shows the right state. This is the project's **only** boundary without the compiler's safety net: the state crosses as a raw integer. | `OverlayController::State` and the table in `Overlay.qml` match in name, order and index, and the QML handles every state | Inserting a state in the middle of the enum without touching the QML. Today that raises no error at all — the capsule just starts showing the wrong thing. |
| 9 | `desktop-exec` | The paste permission is stored under the right app-id. The portal's `PATH` does not include `~/.local/bin`; with a relative `Exec`, `g_desktop_app_info_new()` returns `NULL`. | The installed `.desktop`'s `Exec=` is the absolute path of an executable file that exists | Changing `Exec=@SURR_BIN@` to `Exec=surr`. |
| 10 | `desktop-valid` | The `.desktop` follows the XDG standard. | `desktop-file-validate` → rc 0 | An invalid key or a nonexistent category in the `.desktop.in`. |
| 11 | `metainfo-valid` | The metainfo **in the repository** is valid. | `appstreamcli validate --no-net data/br.com.cepify.Surr.metainfo.xml` → rc 0 | Breaking the XML. It exists separately from ECM's `appstreamtest` on purpose: that one validates the *installed* copy and, without `install_manifest.txt`, prints *"Not installed yet, skipping"* and passes without looking at anything. This one cannot be skipped. |
| 12 | `binary-starts` | The executable really starts and offers the options the README documents. | `surr --help` exits 0 and lists `--settings` and `--preview` | A crash at startup (linking, `KAboutData`, i18n) or removing a documented option. |
| 13 | `catalog` | Every model in the catalog has an HTTPS address on an allowed host, a pinned revision, a size and a SHA-256. | Reads `src/core/catalog/models.json` | An `http://` address or a SHA with 63 characters. |
| 14 | `engine` | The installed `surr-engine` starts and the built-in VAD separates speech from silence. | VAD model installed, with the repository's SHA; `surr-engine --selftest` with the installed path: 0 segments on silence and noise, ≥ 1 on speech | Taking the VAD model out of the installation, or inverting the threshold. |
| 15 | `engine-isolated` | The engine lives outside `src/` and links neither GUI nor D-Bus: a driver crash kills only it. | `engine/` exists, `src/` does not include `transcribe.cpp`, `ldd surr-engine` shows no Qt Gui/Quick/DBus/Network nor KF6 | Linking and using `Qt6::Gui` in `surr-engine`. |
| 16 | `contract-preserved` | Nothing from 0.1.0 vanished: `surrrc` keys with the same default, command-line options, D-Bus methods, test cases. | `tools/contract/contract.py check tests/contract/0.1.0.json <bin>` | Renaming a key or removing `--preview`. |
| 17 | `default-shortcuts` | With the optional ones off (the default), the list sent to the portal is the 0.1.0 one: the update opens no dialog. | Cases `defaultListIsTheOneFrom010` and `freshSettingsGiveThe010List` of the `shortcutlist` test | Turning the cancel shortcut on by default. |
| 18 | `no-secrets` | The public repository carries no key, private key, path with a user name, the user's server address, model, recording or database. | Sweeps what is versioned and what would enter the next commit; the server host is read from the user's `surrrc`, if it exists, and is never printed (loopback does not count) | Pasting an example key into a test. |
| 19 | `qml` | All QML passes `qmllint` and every page and every capsule state renders without a warning. | `qmllint --unqualified disable -W 0` (the pages use context properties on purpose) and `surr-snapshot` in both themes | A nonexistent `import` in a page. |
| 20 | `history` | The database is born `0600` (folder `0700`), migrates from version 0, opens a future-version one read-only and the search never becomes SQL. | Cases of the `historystore` test, by name | Creating the file with the default permission. |
| 21 | `colors` | Every color of the settings window comes from a `Brand.js` token, which has the measured light and dark pair; a fixed color only with the reason written beside it. | Sweeps `src/qml/*.qml`, `components/` and `pages/` for a hexadecimal, `Qt.rgba` or color name without a `fixed color:` comment | Writing `"#ff0000"` in a component. |
| 22 | `app-name` | The open window follows Plasma's theme change: the app's name and domain are final before the `QApplication` is born. | Reads the order in `src/main.cpp` | Putting `setApplicationName` after the `QApplication`. |
| 23 | `icon` | The app icon is the one drawn on each size's grid (16, 22, 24, 32 and the 48 one), not a hand-edited SVG. | `tools/design/icon.py` generates it again into a temporary folder and compares with `data/icons/` | Hand-editing the 22 px SVG. |
| 24 | `helper-isolated` | The update's root helper (0.9) lives in `helper/` and links only `Qt6::Core`: no network, D-Bus, UI or KDE running as root. Of surr's code it compiles only the release format (`ReleaseManifest.cpp`). | `ldd surr-update-helper` shows none of those libraries; `helper/CMakeLists.txt` takes no other file from `src/` | Linking `Qt6::Network` into the helper. |
| 25 | `update` | The update's trust anchors (0.9) agree: the keyring and the fingerprint list name the same key; the releases address is the project's, over https; the polkit policy and the boot unit point to the installed helper and the policy asks for the administrator password; the public key is installed where the binary looks for it. | `gpg` over `data/keys/`, and a read of the installed policy, unit and key | Putting another key in `data/keys/updates.fpr`, or `allow_active` as `yes`. |
| 26 | `i18n` | The interface stays translatable: the catalogs are complete and in sync with the sources, and no QML file assigns a hard-coded accented (Portuguese) literal straight to a text property. | `tools/i18n/extract.sh --check` fails on a stale `po/surr.pot` or an untranslated, fuzzy or obsolete entry; a scan of `src/qml` for `text:`/`title:`/`description:`/`label:` with an accented literal | Adding an `i18n()` string without filling `po/pt_BR/surr.po` and `po/es/surr.po`, or writing `text: "Configuração"` in QML. |

The eight checks new in 0.2 were seen red with the defect of the last column
planted in a temporary working tree (`tools/plan/red_checks.sh`; table in
`docs/plan/EVIDENCE.md`, F11.1). The three of 0.7 too, by the same script, and
`install` came to require the per-size icons (diary in `docs/design/PLAN.md`).

---

## Only I judge

None of this is reassessed every round. It is a box I tick **once**. Wayland
does not let anything simulate the Pause key, so no script will test this.

- [x] **Dictation works end to end in real use.** Cursor in Kate → hold Pause →
      speak → release → the text appears at the cursor → `Ctrl+V` somewhere else
      pastes the same text. *Confirmed by me, and recorded with the full trace
      in `docs/ENVIRONMENT-FINDINGS.md` §9 and §10.*
- [x] **The settings screen is a real window and saves what is changed in it.**
      Border and close/minimize/maximize buttons, nothing touching the
      scrollbar, *Apply* lighting up on a change and going dark on an undo, and
      the daemon adopting the new value without restarting. *Confirmed by me on
      2026-08-31, on commit `894d6c7`.*
- [ ] The capsule does not steal focus (the cursor keeps blinking in Kate during
      the recording) and appears on the right monitor in a multi-monitor setup.
- [ ] Paste works in the applications I use — including an XWayland app — with
      accents, emoji and multiple lines.
- [x] **Restarting the app does not bring the permission dialog back**
      (`restore_token` persisted). *Confirmed by me on 2026-08-31, on commit
      `40fbd6b`: full boot of the machine, no dialog box, and the wallet
      rewritten 3 s after `EIS connected` — the new token taking the used
      one's place.*
- [x] **Autostart: after logout/login dictation works without opening a
      terminal** — including the proxy, which is **not** inherited from
      `.zshrc` in that scenario. *Confirmed by me on 2026-08-31, on commit
      `40fbd6b`: full boot, Pause → speak → release → text pasted, with the log
      showing `surr.net: proxy: from kioslaverc`.*
- [ ] **End-to-end dictation through my own Whisper.** Pause → speak → release →
      the text from my server appears at the cursor. *On 2026-09-01 the machine
      proved everything except the key: synthesized speech → `CepifyProvider` →
      the self-hosted Whisper server returned the right text in 1179 ms, with
      the key read from KWallet (`docs/ENVIRONMENT-FINDINGS.md` §14). What
      remains unproved is only the composition with the trigger — Wayland does
      not let a script press Pause or speak into the microphone.*
- [ ] The error messages (invalid key, internet down, timeout, missing
      microphone, permission refused) are understandable to me.
- [ ] surr does not get in the way of the session: it does not hold the Pause
      key when closed, leaves no zombie process, is not heavy.

### From version 0.2

- [ ] Dictating with the **Local** service through the `Pause` key, with my
      voice, and the text pasting where the cursor was.
- [ ] Dictation through today's service (my own Whisper) stays the same after
      0.2, with the silence filter on.
- [ ] Restarting the machine with 0.2 does not bring the permission dialog back.
- [ ] Turning an optional shortcut on (dictate with post-processing, cancel),
      approving the KDE dialog and using it.
- [ ] Listening to a recording in the History and recognizing my voice.
- [ ] Transcribing a file through the window (drag and drop).
- [x] **The new window is beautiful and clear to me, in the light and dark
      themes.** *Confirmed by me on 2026-12-01 ("I liked it", when testing PR
      #3), with one request: remove the system title bar — done in 0.3.0.*
- [ ] **The glow that follows the mouse on the cards no longer shows the
      square** (my request of 2026-12-01, with a capture). The new shape is
      proved by test and by image; what is left is for me to pass the mouse
      over the edges on my screen.
- [ ] **The capsule my way:** choosing a style, a color, the size and the
      position in Settings → Capsule, applying, dictating and seeing the new
      capsule. "View on screen" shows the capsule with the draft before
      applying. The ten styles, the page and the capsule window are proved by
      test and by image; what is left is my eye, on my screen, with the real
      KWin (position at the bottom and at the top, in the three sizes).
- [ ] The custom words get right the names I dictate.
- [ ] **Post-processing with the providers that need a key** (Anthropic,
      OpenAI, OpenRouter, Groq, Moonshot, Z.ai, DeepSeek, Gemini, Mistral, xAI,
      Cerebras, Together and the two custom ones). In this machine's surr vault
      there is no key for any of them: the format of each was proved against a
      simulated server (`ctest -R llmclient`) and the quality only against the
      local Ollama (`docs/plan/EVIDENCE.md`, F8.7). What is left is to use it
      with a real key and judge the text.

### From version 0.7 (visual refinement)

- [ ] **The capsule in both themes, on my screen.** Changing Plasma's theme and
      dictating: the capsule follows on the next dictation, without restarting;
      in Settings → Capsule → Theme, pinning Light or Dark. Proved by test
      (`themeFollowsTheSystemOnEachRecording`), in the lab on the ten styles and
      by the contrast measurement of each style × theme × background × phase
      (`tools/capsules/tst_contrast.qml`); what is left is my eye, with the
      real KWin, in the three sizes and the two positions. In particular, "Light
      glass" in the dark theme became smoked glass, the material reinterpreted
      as I asked; whoever wants the previous one pins Light. And the state
      colors are the window's, with two exceptions from the review: "Done" is
      green (not teal) on a cyan or teal capsule, like Neon, so it does not
      share the recording color; and the warning in light is a golden amber with
      a dark sign, because the window's amber turned bronze on the large shapes.
- [ ] **The app's new icon** (the brand: the white microphone on the violet
      square) in the menu, the taskbar and Alt+Tab, in both themes. The
      independent review flagged the change as a possible conflict with "do not
      change the icons"; it stayed because it is the same microphone, in the
      banner's identity, and because the old one came out black in both themes.
      If I prefer the previous microphone in the theme's color, it is
      alternative A of F6.1 in `docs/design/PLAN.md`. Plasma may show the old
      icon until a new login.
- [ ] **The refined window on my screen,** with my font and my monitor's scale,
      in both themes: shadow, contrast, rhythm and states. The eleven pages are
      proved by image, in the nested KWin and in software, and the measures are
      in `docs/design/VISUAL-SYSTEM.md`.
- [ ] **The README images** on GitHub, in the light and the dark theme.

---

## Distribution

The release offers a `.deb` for Kubuntu 26.04 LTS, amd64 architecture.
The package validation installs the file with APT on a clean Ubuntu 26.04,
checks the launcher and the version, renders the settings and the capsule and
runs the engine with the speech detector and the clip installed. Then it
removes the package. That test complements the 26 checks of the application.
[Procedure](docs/PACKAGING.md)

## NOT part of this

- Another desktop environment, another Wayland compositor, or X11. Only KDE
  Plasma 6 on Wayland.
- Distribution through Flatpak, AUR or PPA.
- Translation into languages beyond English (the source language), Brazilian
  Portuguese and Spanish.
- Typing character by character. The text always goes through the clipboard —
  which solves Unicode, the ABNT2 layout and dead keys for free.
- Support for `sussurro` (the Python predecessor). It was retired.
- A CUDA build. The local engine uses Vulkan (and CPU); the 0.2 measurement
  showed Vulkan on par with Handy on this card.

Ideas recorded for later, outside 0.2: restoring the clipboard after pasting and
Enter after pasting (they touch the delivery chain, which is only tested with a
human), silencing the system while recording, and live dictation.

---

## Accepted limitations

Nothing in this section is a defect. No verification round should report them.

1. **`verify.sh` does not use the network.** It does not send audio to Groq or
   read an API key. A check that depends on the internet, the proxy or Groq
   would say "FAILED" with the project having no defect at all — and this
   machine requires a proxy. Live transcription is proved by using the app, not
   by the script.
2. **`verify.sh` does not talk to the self-hosted Whisper server, and that does
   not change.** The `CepifyProvider` is exercised offline by the parsing tests,
   with recorded responses; the live test is done by hand, through
   `surr-probe-transcribe` or the window's *Test connection*. *(The server was
   down — Cloudflare 1033, tunnel down — while the project was being built. It
   came back: on 2026-09-01 `surr-probe-transcribe <wav> cepify` transcribed
   real speech in 1179 ms, with the key read from KWallet —
   `docs/ENVIRONMENT-FINDINGS.md` §14. The limitation that remains is the one in
   item 1, and it is by design.)*
3. **No script can press the Pause key.** On Wayland the compositor owns the
   keyboard; there is no way to simulate the key. The whole path
   shortcut → recording → paste is only proved with a human speaking. That is
   why it is under "Only I judge" and not under "Done is this".
4. **No check requires a graphical session, portal, microphone or KWallet.**
   Everything that depends on those lives in the diagnostic probes (`surr-probe`,
   `surr-probe-audio`, `surr-probe-paste`, `surr-probe-transcribe`), which are
   run by hand.
5. **Checks 5, 6 and 7 read the source code, not the behavior.** They keep a
   forbidden pattern from being *reintroduced*; they do not prove the code does
   the right thing. What proves that is checks 1–3 and real use.
6. **The `settings` test writes real configuration**, redirected by
   `QStandardPaths::setTestModeEnabled(true)` to Qt's sandbox (`~/.qttest`). It
   never touches `~/.config/surrrc`.
7. **No microphone on this machine offers native 16 kHz mono.** Capture happens
   in the native format (48 kHz or 32 kHz, stereo) and the `PcmConverter` does
   the downmix and resampling. It is by design, not for lack of polish.
8. **`verify.sh` does not download a transcription model.** The `engine` check
   uses only the built-in VAD (1.2 MB). Transcribing with the local model is
   proved by `tools/e2e/dictation.sh`, which uses the models already downloaded,
   by hand.
9. **`verify.sh` does not talk to any LLM.** The format of each provider is
   proved against a simulated server (`ctest -R llmclient`); the quality, by the
   fixed evaluation `tools/eval/post-processing.json` run by hand
   (`surr-probe-llm --eval`).
10. **The `no-secrets` check reads `~/.config/surrrc`**, only to learn the
    self-hosted server's host and look for it in the versioned files. It never
    writes or prints the address.
11. **The start sound mutes the beginning of the recording.** With the sounds
    on, what the microphone picks up until 380 ms after the sound becomes
    silence — measured: without that, the sound came back through the speaker
    and entered the recording. Whoever speaks before that loses the first
    syllable; with the sounds off (the default), nothing changes.
12. **Post-processing with a model that "thinks" is slow.** A local reasoning
    model (Ollama's `qwen3:4b`, measured) spends tens of seconds and sometimes
    blows the token limit; surr then pastes the original text and warns. There
    is no way to turn off `qwen3`'s reasoning through Ollama 0.33's
    OpenAI-compatible API.

---

FROZEN on 2026-12-01, at version 0.2.0. Touch only on my explicit request or a
real defect in use.

Updated for 0.2.1 on 2026-12-01, at Daniel's explicit request: text boxes that
grow (a defect in use) and the "Natural dictation" prompt as the default. The
freeze still applies.

On 2026-12-01 the scope came to include distribution as a `.deb`, published as
a package revision of 0.2.1 at Daniel's explicit request.

Updated for 0.3.0 on 2026-12-01, at Daniel's explicit request ("I find the
settings screen visually very ugly"): the settings window got its own look —
the banner's identity, its own controls, no system title bar, with KWin's blur
on the sidebar —, without removing any option. The fix for the standalone-model
warning in the log came with it. 0.3.0 never had a package: the CI install test
caught a window freeze with other fonts, fixed in 0.3.1, published the same
day. The freeze still applies.

Updated for 0.4.0 on 2026-12-01, at Daniel's explicit request ("I want to be
able to style it, customize it, pick the color, have several capsule themes";
and the glow on the cards that showed up in a square): the capsule got ten
styles, color, size and position, with the usual Classic as the default, and no
option left. The freeze still applies.

Updated for 0.5.0 on 2026-12-01, at Daniel's explicit request ("we do not have
a reference for the best small LLM that runs locally for post-processing… which
is best on GPU and which is best on CPU"): 21 local models measured with surr,
on the GPU and the CPU. The Ollama and llama.cpp profiles began to ask for an
answer without reasoning and with temperature 0, and the Post-processing page
suggests the measured models, without removing any option. The freeze still
applies.

Updated for 0.6.0 on 2026-12-02, at Daniel's explicit request ("a repository of
mine, one download link for each, being mine, instead of depending on third
parties"; and the fine-tuned model available for others to use): the speech
models come from copies in the project's Hugging Face account, and the model
trained for surr is installed into Ollama by a button on the Post-processing
page. No option left. The freeze still applies.

Updated for 0.7.0 on 2026-12-02, at Daniel's explicit request ("but I want to
refine it, I want a more beautiful design"; "the capsule's color, the design
should follow the theme, light or dark"; `docs/design/REQUEST.md`): the capsule
follows Plasma's theme, with the choice pinned on the Capsule page, and the ten
styles got the version that was missing; capsule and window were refined in
sharpness, shadow, color, rhythm and states, with the rules in
`docs/design/VISUAL-SYSTEM.md`; the app icon became the brand. No option left.
The freeze still applies.

Updated for 0.8.0 on 2026-12-03, at Daniel's explicit request ("since the
project is now published on GitHub and publicly available, I believe it would
be interesting to adopt a more generic, flexible and extensible approach";
`docs/plan/0.8-CLOUD.md`): Transcription has the Local and Cloud modalities,
and the Cloud offers the providers of a catalog (Groq, OpenAI, OpenRouter,
Mistral, xAI, Together, DeepInfra, Deepgram, ElevenLabs, the self-hosted
Whisper server and Custom), with the key borrowed from the same provider's
Post-processing. Groq, the self-hosted server and Local stay as they were. No
option left; the key stopped traveling unencrypted to another computer. The
freeze still applies.

Updated for 0.8.1 on 2026-12-03, at Daniel's explicit request ("go ahead", about
the defect pointed out at the 0.8.0 delivery): the Post-processing Model field
no longer swaps the chosen model for the first of the fetched list. No option
left. The freeze still applies.

Updated for 0.9.0 on 2026-12-03, at Daniel's explicit request (the automatic
update request, `docs/plan/0.9-UPDATE.md`): surr looks for new versions,
warns and, only when the person asks, installs with the administrator password,
confirming with the new version up and rolling back by itself on any failure;
the check can be turned off. The notifications, which never appeared, now
appear. No option left. The freeze still applies.

Updated for 0.9.1 on 2026-12-03, at Daniel's explicit choice ("Release 0.9.1
now"): the package reloads systemd after replacing the boot recovery unit, and
the next update no longer warns "changed on disk". No option left. The freeze
still applies.

Updated for 0.9.2 on 2026-12-04, at Daniel's explicit request ("do the
pre-release improvement in the next version"): the release goes out as a
pre-release and only becomes the newest after the package, the manifest and the
signatures are attached, and the query no longer says, right after each
publication, that the newest version has not finished being published. No
option left. The freeze still applies.

Updated on 2026-12-06, at Daniel's explicit request: everything in the
repository moved to US English (code, identifiers, logs, scripts, tests, docs,
learning notes, commit messages) and the interface became translatable (English
source with Brazilian Portuguese and Spanish catalogs, language chosen at
runtime); the `i18n` check was added. Installed copies keep working: the legacy
names and ids were kept (`AGENTS.md`, rule 3). Two deliberate changes to the
0.1.0 contract (`tests/contract/0.1.0.json`): the default of
`Transcription/language` is now the desktop's language for a new install
(`defaultSpeechLanguage()`), while an existing install keeps `pt`, written into
its surrc by the one-time migration; and the untouched test files
`DictationStateMachineTest.cpp` and `TextReplacerTest.cpp` were re-snapshotted
after their comments were translated (no test case changed). No option left.
The freeze still applies.

History: frozen at 27d27aa — 2026-08-31 (0.1.0); unfrozen on 2026-11-30 at
Daniel's explicit request (plan 0.2, `docs/plan/REQUEST.md`).
