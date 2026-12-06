# surr — push-to-talk voice dictation for KDE Plasma 6 on Wayland

Hold the key (Pause), speak, release: the audio goes to a transcription (in the
Cloud, a provider of your choice from the catalog since 0.8: Groq, OpenAI,
OpenRouter, Deepgram, a self-hosted server…; or, since 0.2, a local model in
`surr-engine`), the text comes back, is copied and pasted where the cursor was.
On Wayland the compositor owns the keyboard and the clipboard: the X11 tooling
(`xdotool`, XTest, `ydotool`, `/dev/uinput`) **fails silently**, so all input
and output goes through XDG portals (`GlobalShortcuts`, `RemoteDesktop`,
`Clipboard`) and libei.

Supporting reading: `README.md` (usage, installation), `docs/ARCHITECTURE.md`
(what is not obvious, explained in full), `docs/ENVIRONMENT-FINDINGS.md` (raw
measurements behind the decisions) and `docs/design/VISUAL-SYSTEM.md` (color,
shadow, type, rhythm and motion of the window and the capsule, with values and
reasons).

## Rules that apply to every change

These three come first because breaking them is easy and expensive. Every
coding agent (Claude Code, Codex…) that works here follows them.

1. **Everything in the repository is US English** — code, identifiers,
   comments, log messages, scripts, tests, build files, docs, learning notes,
   commit messages and PR descriptions. The project is public, and English
   reaches the most people. This overrides any personal or global guide that
   asks for another language. Only two things stay Portuguese: the interface
   translation (`po/pt_BR/`) and data that is Portuguese by nature (see rule 3).
2. **The interface is translatable.** User-visible text is a US English source
   string in `i18n()` (C++) or `KI18n.i18n()` (QML/JS), never concatenated:
   use placeholders (`i18n("Done in %1 s", seconds)`) and `i18np()` for plurals,
   because word order differs between languages. **Every new or changed
   user-visible string gets its `pt_BR` and `es` translation in the same
   change:** run `tools/i18n/extract.sh`, then fill `po/pt_BR/surr.po` and
   `po/es/surr.po`. The `i18n` check of `verify.sh` runs
   `tools/i18n/extract.sh --check` and fails on a missing, fuzzy or outdated
   entry. Every QML engine must be set up with `KLocalization::setupLocalizedContext`
   (without it `KI18n.i18n` has no context and the QML does not load;
   `docs/learning/gotcha-klocalizedcontext-in-qml.md`). Qt's stock
   `qmltestrunner` cannot load the app's QML for the same reason: use
   `build-dev/bin/surr-qmltest`.
3. **Legacy names stay as they are, on purpose.** Renaming them would break
   installed copies, stored data or trained models.
   - Update infrastructure: the release asset `surr-atualizacao.json` (and its
     `.sig`), the folder `/var/lib/surr/atualizacao`, the journal
     `transacao.json`, the `novo.*`/`anterior.*` files, the JSON key
     `anteriorSha256`, `~/.cache/surr/atualizacao`, the polkit action
     `br.com.cepify.surr.atualizar` (and its file), the recovery unit
     `surr-atualizacao-recuperar.service` (and its file), the GitHub
     environment `assinatura` and its secret `SURR_CHAVE_ASSINATURA`.
   - Model names: `surr-ditado:e2b` (Ollama) and `surr-ditado-e2b` (Hugging
     Face).
   - Prompt contract: the `<transcricao>` marker and the Portuguese bodies of
     the LLM prompts.
   - Portuguese data: the dictation datasets and measurements
     (`tools/eval/*.json`, `tools/llm-bench/out/`, `tools/finetune/out/`), test
     fixtures, sample phrases and filler-word lists. Translate the code and the
     comments around data, never the data. A script that reads Portuguese JSON
     keys from a data file keeps those keys.
   - **Legacy id aliases** for values already stored in users' `surrrc`
     (migrated once by `migrateTo010` in `src/platform/Settings.cpp`, marked by
     `App/configVersion=10`, which also pins `Transcription/language=pt` for
     existing installs): capsule style ids `classica`→`classic`,
     `ilha`→`island`, `onda`→`wave`, `orbe`→`orb`, `minima`→`minimal`,
     `vidro`→`glass`, `espectro`→`spectrum` (`aurora`, `neon` and `terminal`
     did not change; the style aliases also live in `src/qml/capsules/Styles.js`);
     the built-in prompt id `ditado`→`dictation` (and the `[Prompt.ditado]`
     group); the settings page ids `transcricao`→`transcription`,
     `modelos`→`models`, `ditado`→`dictation`, `capsula`→`capsule`,
     `vocabulario`→`vocabulary`, `pos`→`postprocess`, `historico`→`history`,
     `arquivo`→`file`, `colagem`→`paste`, `aplicativo`→`app` (`audio` did not
     change; the alias table is in `src/qml/Settings.qml`). Keep the aliases
     working; a new stored id gets an English name from the start.

## Commands

From the repository root. Verified on 2026-11-30 unless noted.

- Configure and build (development, temporary prefix — never replaces the
  binary in use):
  `cmake -S . -B build-dev -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$XDG_RUNTIME_DIR/surr-plan/prefix"`
  and `cmake --build build-dev`.
- Test: `QT_QPA_PLATFORM=offscreen ctest --test-dir build-dev --output-on-failure --timeout 120`
  (the `settings` test links `Qt6::Gui` and needs `offscreen` without a
  session).
- Build the `.deb` on Kubuntu 26.04: `dpkg-buildpackage -b -us -uc` with the
  dependencies from `debian/control`. Clean-install validation, where the
  binaries come from and publishing are in [docs/PACKAGING.md](docs/PACKAGING.md).
  A new release goes out as a pre-release (`gh release create v<version> --prerelease …`):
  the workflow promotes it to latest only after attaching the package and the
  signatures (since 0.9.2; `update` check).
- The "done" judge: `out=$(mktemp "$XDG_RUNTIME_DIR/verify.XXXXXX"); ./verify.sh > "$out" 2>&1; rc=$?`
  (a file of your own: another session may run the judge on another checkout
  at the same time). **Never pipe** the script: in zsh `PIPESTATUS` does not
  exist and the verdict is lost. It has 26 checks, ~6 min from scratch
  (verified on 2026-12-03; the `i18n` check is the newest). On this machine
  `/tmp` is memory: run with `TMPDIR=~/.cache/surr-verify-tmp
  CMAKE_BUILD_PARALLEL_LEVEL=12` (`docs/learning/gotcha-tmp-in-memory-and-parallel-build.md`).
  A new check proves itself red with `tools/plan/red_checks.sh` (temporary
  working tree).
- Snapshots of the window and the capsule, no screen, in an isolated XDG and
  without D-Bus:
  `build-dev/bin/surr-snapshot <folder> [--theme dark] [--size 760x520] [--pages a,b] [--samples] [--capsule] [--capsule-theme light] [--styles a,b] [--no-notice] [--shortcut Pause] [--hold MS] [--surrrc FILE] [--language pt]`
  (verified on 2026-12-01; `--surrrc`, which seeds the isolated configuration
  with a copy, on 2026-12-03). Page ids are the English ones (`transcription`,
  `models`, `dictation`, `capsule`, `vocabulary`, `postprocess`, `history`,
  `file`, `audio`, `paste`, `app`) and so are the style ids; theme values are
  `light|dark` (`--capsule-theme` also takes `auto`); `--capsule-size` sets the
  capsule size. Exits 1 if the QML warns about anything. It renders in software;
  to see GPU effects (glass, glow), run the same command inside
  `xvfb-run -a -s "-screen 0 1920x1200x24" env QT_QPA_PLATFORM=xcb …`
  (verified on 2026-12-01). `--capsule` goes through every style in the
  catalog. Output file names use the English page ids and `light`/`dark`.
- Capsule style lab, no build needed (reads the QML from the source, saves a PNG
  of each phase in the current folder, fails on any warning):
  `QT_QPA_PLATFORM=offscreen build-dev/bin/surr-qmltest -input tools/capsules/tst_lab.qml [Lab::test_style:<id>]`
  (verified on 2026-12-01 with Qt's `qmltestrunner`, which `surr-qmltest`
  replaced on 2026-12-06; GPU with the same `xvfb-run … QT_QPA_PLATFORM=xcb`).
  `surr-qmltest` is Qt's test runner plus KI18n and takes the same arguments.
- Try a style on screen without changing the surrrc:
  `surr --preview --capsule-style neon [--capsule-color '#1fd1c1'] [--capsule-size large] [--capsule-position top] [--capsule-theme light]`
  (verified on Xvfb on 2026-12-01; the query to KWin needs the session bus,
  without it the capsule never appears).
- See the window with KWin's shadow and blur without touching the session: in
  a nested KWin, `tools/design/nested-kwin.sh [--escala 2] -- <script>`. The
  README images come from `tools/design/readme.sh <folder>` (both themes,
  scale 2, 1 min 18 s; verified on 2026-12-02): look at them and only then copy
  to `docs/assets/`. Portrait, measurement and light table:
  `tools/design/README.md`.
- The update's root helper (0.9) end to end, as root, in a disposable Ubuntu
  26.04 with real apt and dpkg (fake packages, disposable key, 16 scenarios;
  needs the `surr-update-helper-e2e` target):
  `tools/update/e2e-helper.sh [build-dev]` (verified on 2026-12-03).
  On a proxy-only network, the container goes out through `https_proxy`
  (`docs/learning/gotcha-docker-only-reaches-internet-via-proxy.md`).
- Dictation end to end with no human and without touching the surr in use:
  `tools/e2e/dictation.sh --bin build-dev/bin/surr --provider local --model parakeet-ultra-q8_0 --accelerator cpu`
  (isolated instance, virtual microphone; verified on 2026-12-01). In the
  cloud, with no key at all: `--provider custom --set Transcription.custom/baseUrl=http://127.0.0.1:<port>
  --set Transcription.custom/model=<id>` against a local fake server
  (verified on 2026-12-03). The instance keeps keys only in its own file: a
  provider that needs a key is proved from the command line (the File item,
  below).
- The "Download and install in Ollama" button end to end, no screen and without
  touching the Ollama in use (isolated Ollama and surr, requested over D-Bus;
  downloads 3.35 GB from Hugging Face): `tools/e2e/post-model.sh --pasta ~/.cache [--eval]`
  (verified on 2026-12-02). The Hub recipe against the `Modelfile`, 129 cases:
  `tools/finetune/publication/check-ollama.sh [--hf Daniel178452/surr-ditado-e2b]`
  (verified on 2026-12-02). Always test a recipe on an isolated Ollama: an
  `ollama rm` of a name unloads the model in use from the same file.
- Copies and pages on Hugging Face: `tools/hf-mirror/README.md`; the surr model
  page: `tools/finetune/README.md` §8. Before publishing, validate on the Hub
  and capture the page (`docs/learning/gotcha-hugging-face-pages.md`).
- File: `build-dev/bin/surr --transcribe <file> [--output x.srt] [--provider local|<catalog id>] [--model <id>]`
  — run it with a temporary `XDG_DATA_HOME`, or the record goes to the real
  history. It uses the KWallet keys, including the one borrowed from
  Post-processing; it is the way to prove a cloud provider with a real call,
  on the clips in `tests/fixtures/audio/` (verified on 2026-12-03 on Groq and
  on the self-hosted server).
- Really install (replaces the daemon in use): your own build with
  `-DCMAKE_INSTALL_PREFIX="$HOME/.local"`, daemon stopped during
  `cmake --install`. **Installing is a requirement**: the portal's
  `Registry.Register` only resolves the app-id with the `.desktop` installed
  and an absolute `Exec`. Since 2026-12-02, this machine's daemon comes from
  the `.deb` (`/usr/bin/surr`): update with `sudo apt install ./surr_<version>-1_amd64.deb`
  and restart the unit. A `cmake --install` into `~/.local` would take effect
  in the terminal and the menu, but autostart would keep following the package
  (`docs/learning/gotcha-migrating-from-local-to-package.md`). On 2026-12-03,
  the daemon in use was again in `~/.local/bin/surr` (0.7.0, `cmake --install`;
  the `.deb` was not installed): before updating, check with
  `readlink /proc/$(pgrep -x surr | head -1)/exe`.
- Restart the daemon: `systemctl --user restart app-br.com.cepify.Surr@autostart.service`;
  log: `journalctl --user -u 'app-br.com.cepify.Surr@autostart.service' -n 50 -o cat`.
  Healthy start: `shortcut registered`, `RemoteDesktop session started`,
  `EIS connected`.
- Debug (not verified in this session): `QT_LOGGING_RULES="surr.*.debug=true" surr`;
  categories `surr.app`, `.audio`, `.net`, `.portal`, `.shortcut`, `.inject`, `.ui`.
- Probes (not verified in this session): `surr --preview`, `build-dev/bin/surr-probe`,
  `surr-probe-audio`, `surr-probe-transcribe <wav> [groq|cepify|local]`.
  Verified on 2026-12-01: `surr-probe-models`, `surr-probe-history` (does not
  create the database), `surr-probe-llm --provider ollama --model gemma4:12b-it-qat --text "…"`,
  `surr-engine --devices`.
  `surr-probe-paste` **injects keys**: only with a human present.
- Measure a post-processing LLM through surr's own path (53 Natural dictation
  cases, the method behind the README table; verified on 2026-12-01):
  `build-dev/bin/surr-probe-llm --provider ollama --model <model> --eval tools/eval/dictation.json --mostrar --esfriar --timeout 30`.
  The whole campaign (proxy, rounds, long dictation, cloud), with scripts and
  raw data: `tools/llm-bench/README.md`; the machine, in ENVIRONMENT-FINDINGS §20.
  Changed the suggestion? The profile's `modelHint`, the README and
  `docs/learning/performance-local-llm-postprocessing.md` change together.
- Fine-tuning the post-processing LLM (Gemma 4 E2B: data, training on the RTX
  3060, GGUF for Ollama, measurement): `tools/finetune/README.md` (verified on
  2026-12-02). Environment, data and models stay outside git, in
  `~/.local/share/surr-finetune/`; training takes the gemma4:12b off the card.
  No Claude text enters the data
  (`docs/learning/decision-finetune-without-claude-data.md`), and
  `tools/eval/dictation-test.json` is measured only on the final candidate,
  once.
- Never use `pgrep -f`/`pkill -f`: they match your own shell and kill it. Use
  `pgrep -x surr` and kill by PID. Two `surr` processes is normal (daemon +
  window).

## Conventions and constraints

- **Language: US English everywhere** — see rule 1 above. Data that is
  Portuguese by nature stays as is: the pt-BR dictation datasets and
  measurements in `tools/eval/`, `tools/llm-bench/` and `tests/fixtures/`.
- The comment explains the **why**, citing the measurement that motivated it.
  Found out why something is the way it is: a comment next to the code and a
  topic in `docs/learning/`.
- Namespace `surr::`; PIMPL (`struct Private`) on the heavier classes;
  `Q_SIGNALS`/`Q_SLOTS` (`QT_NO_KEYWORDS`); `QStringLiteral`/`QLatin1String`,
  never a raw literal (`QT_NO_CAST_FROM_ASCII`).
- **User-visible strings** follow rule 2: English source in `i18n()`, both
  catalogs updated in the same change. A string that is not text for the person
  (a log line, a D-Bus state name, a settings key) is not translated.
- `Settings` reads and writes through the `SURR_GET`/`SURR_SET` macros; a new
  key needs a default that is usable without opening the settings. No existing
  key is renamed or removed (check `contract-preserved`); a stored value that
  changes name gets a legacy alias (rule 3).
- **Layers enforced by the linker:** `surr_core` links only `Qt6::Core` and
  `Qt6::Network`; `surr_store` (history), only `Qt6::Core` and `Qt6::Sql`; the
  engine (`engine/`, process `surr-engine`) lives outside `src/` and links
  neither GUI nor D-Bus (checks `layers` and `engine-isolated`). Do not pull
  DBus, Gui or Multimedia into it "to fix an include": that is what keeps the
  suite running without a graphical session.
- **No nested event loop on the daemon's main thread.** The portal and KWallet
  are asynchronous; a block reorders `Activated`/`Deactivated` and breaks
  push-to-talk. The only exception: `Registry.Register` in `main.cpp`.
- **`restore_token` is single-use** and lives in KWallet; each `Start` returns
  a new one, which must be saved.
- **Two processes on purpose:** daemon (capsule on layer-shell, tray) and
  `surr --settings`, talking over D-Bus at `/Control`. `useLayerShell()` is an
  environment variable: `--settings` does `qunsetenv`.
- **The settings window has no system frame:** the title strip, the window
  buttons and the resize edges are QML (`Settings.qml`); the sidebar's shadow
  and blur come from KWin (`SettingsWindow`). The look is its own
  (`src/qml/components`, palette in `Brand.js`), in light and dark themes.
- **Configuration does not cross the processes by itself:** the window writes on
  Apply/OK and calls `reloadSettings`; a value that some part keeps a copy of
  goes into `applyLiveSettings()` (or `applySecrets()`, if it is a credential).
- **The state machine knows nothing about audio, network or UI:** policy goes
  there; the `ApplicationController` wires the parts together and reports.
- **An enum that crosses into QML** (`OverlayController::State`): a new value
  goes only at the end, and both sides change together (check `qml-enum`). The
  integer becomes a phase only in `capsules/CapsuleView.qml`; a style reads
  the phase, never the integer.
- **New capsule style:** a file `src/qml/capsules/Capsule<Name>.qml` that
  inherits the contract of `CapsuleStyle.qml` (read the rules there: fits in
  512 × 96, glow fades out within 24 px, animates only with `animating`, text
  outside `layer`), an entry in `Styles.js` and a line in `src/CMakeLists.txt`.
  Prove it in the lab, on GPU and in software, on both backgrounds and both
  themes (light and dark versions drawn, measured by `px()`), and measure the
  contrast with `tools/capsules/tst_contrast.qml`. Its stored id is English.
- **New cloud provider:** an entry in `src/core/catalog/transcription.json`,
  checked against the provider's official documentation (documented fields
  only: an extra field can make the whole request come back refused), and a
  line in `requestShapePerProvider` in `tests/CloudProviderTest.cpp`. New code
  only for a format that is neither OpenAI's multipart nor Deepgram's. The
  catalog never comes from the network, and the key only travels over https or
  to the computer itself. The catalog's display texts are translated at
  runtime (`tools/i18n/catalog_strings.py` extracts them).
- **Privacy:** the log never records transcribed text, audio, prompt, LLM
  response, key or token — only sizes, durations and codes. Keys only in
  KWallet.
- **No failure becomes pasted text**, and no transcription is lost: if the
  paste fails, the text stays on the clipboard and in the history.
- **Update (0.9):** the root helper (`helper/`) links only `Qt6::Core` and, from
  surr, compiles only `ReleaseManifest.cpp` (check `helper-isolated`). The key,
  the fingerprint and the releases address only change as `docs/PACKAGING.md`
  says (check `update`); a test package swaps them in a copy of the source,
  never in a commit. Nothing runs as root outside a container without a human
  present, and replacing the daemon through the supervisor only changes with a
  human-present test.
- **The delivery chain** (`DeliveryCoordinator`, `ClipboardManager`,
  `EisInjector`, `RemoteDesktopSession`) only changes with a human-present
  test.
- Test with the real daemon: `autoPaste=false`, no `authorizePaste` or
  `configureShortcut` (they open a system dialog).
- The repository is **public**: no key, self-hosted server address, model,
  recording, database or path with a user name under version control.

## Commits

- Conventional Commits **in English** (`feat(engine): load the Silero VAD`),
  imperative mood, a body that explains why. This overrides any global or
  personal guide that asks for another language: the repository is public,
  and English gives it the widest reach. The whole history was rewritten into
  English on 2026-12-06 at the owner's request (backup outside the repo);
  never rewrite it again without an explicit request.
- No AI attribution trailer. Never `git add -A` blindly, never `--force`,
  `--no-verify` or `--amend` on a pushed commit.

## How Daniel wants the work done here

- **Add, never remove:** surr is used every day and works well.
- **State the obvious, do not guess:** what is not written down is verified in
  the code or on the machine; an unavoidable assumption is recorded.
- **Stop only with everything delivered:** tested, committed, pushed and, when
  there is a version, published. An item counts as done only after the proof
  has been run.
- **Do better than the reference** (Handy), not merely as well.
- **Write down everything** durable in `docs/learning/`.
- **Freeze:** without his explicit request or a real defect in use, no session
  starts an audit or a sweep on its own (`ACCEPTANCE.md`).

## Guides

- General engineering: `~/desenvolvimento/documentacao/guides/ENGENHARIA.md`
  (§14 tests, §15 LLM, §18 review before delivering).
- Commits: `~/desenvolvimento/documentacao/guides/COMMITS.md`.
- Context and learning: `~/desenvolvimento/documentacao/guides/CONTEXT.md`,
  Parts 3 to 6.
- Subagents: `~/desenvolvimento/documentacao/ORQUESTRACAO.md`.
- Communication with Daniel: `~/desenvolvimento/documentacao/COMUNICACAO_COMIGO.md`.

These guides are the owner's personal ones and may not exist on your machine;
where they ask for a language other than English for anything inside this
repository, rule 1 wins.

## Learning

- At the start of the task, read `LEARNING.md` (if it is not already loaded)
  and open only the topics tied to the area, command or dependency you are
  going to touch.
- Treat the notes as context with evidence; check old or conflicting claims
  against the current project. They never override an explicit instruction or
  an environment permission.
- Before finishing, record the cause of a non-obvious bug, an environment or
  dependency gotcha, a decision with its reason, an approach that failed, a
  performance measurement, or a correction/confirmation from Daniel. With
  nothing durable, do not invent an entry.
- **Entries are written in English** (they were pt-BR until 2026-12-06; the
  existing topics were translated with the same meaning and the same file
  names). Look for an existing entry first. Write or update the topic in
  `docs/learning/<category>-<slug>.md`, with `name`, `description`, `type`,
  `category`, `date`, evidence and applicability; then the one-line link in the
  index. `updated` only after rechecking the fact.
- No secret, personal data, task transcript or what the code already says.
  Short index (under 200 lines); detail in the topic.
- Report the learning status on the last line (`LEARNING: …`). No commit or
  push without a request.
- Full procedure: `~/desenvolvimento/documentacao/guides/CONTEXT.md`, Parts 3 to 6.
