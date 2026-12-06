# Evidence from the execution of plan 0.2

Output trimmed to what is necessary. Addresses and personal identifiers replaced
by `<omitido>`; user paths written with `~`. This is a historical record: program
output and log lines from the 2026-11-30 to 2026-12 runs are quoted verbatim, so
some of them are in Portuguese (the app's log and its tools spoke Portuguese at
the time); the prose around them is in English.

---

## F0.1 — Pre-flight
- When: 2026-11-30 22:56 · Commit: the one from F0.8
- Commands and output (excerpt):
  ```
  $ loginctl show-session "$XDG_SESSION_ID" -p LockedHint
  LockedHint=no
  $ df -h ~ | tail -1
  /dev/nvme0n1p6 ext4  687G  392G  260G  61% /
  $ curl -o /dev/null -w '%{http_code}' https://huggingface.co ; … https://github.com
  hf 200 · gh 200
  $ gh auth status
  ✓ Logged in to github.com account DanielFreitasDev (keyring) · scopes: gist, read:org, repo, workflow
  $ systemctl --user is-active app-br.com.cepify.Surr@autostart.service ; pgrep -xa surr
  active · 4799 ~/.local/bin/surr
  $ nvidia-smi --query-gpu=memory.used,memory.total,temperature.gpu --format=csv
  1251 MiB, 12288 MiB, 50   ← VRAM level at the start (150 MB tolerance at the end)
  $ sensors | grep Tctl
  Tctl: +56.8°C
  ```
- Limits: none.

## F0.2 — Inhibit only suspension
- When: 2026-11-30 22:57
- Command: `systemd-inhibit --what=sleep --who=surr-plano --why="plano 0.2" sleep 43200` (in the background)
- Output:
  ```
  $ systemd-inhibit --list | grep surr-plano
  surr-plano  1000 daniel 720612 systemd-inhibit sleep  plano 0.2  block
  ```
- Limits: only `sleep`; `idle` was not inhibited on purpose.

## F0.3 — Green baseline, tag and branch
- When: 2026-11-30 22:57–23:05 · HEAD: `43eb8d3`
- Command: `./verify.sh > "$XDG_RUNTIME_DIR/surr-plan/verify-base.txt" 2>&1; rc=$?`
- Output (excerpt):
  ```
  ✔ build ✔ instala ✔ testes ✔ camadas ✔ sem-x11 ✔ sem-bloqueio ✔ log-limpo
  ✔ qml-enum ✔ desktop-exec ✔ desktop-valido ✔ metainfo-valido ✔ binario-sobe
  PASSOU — 12 de 12 checks
  rc=0
  $ git tag -l
  pre-plano-0.2
  $ git ls-remote --tags origin
  50b3d2a…  refs/tags/pre-plano-0.2
  43eb8d3…  refs/tags/pre-plano-0.2^{}
  $ git switch -c plan/0.2
  ```
  (The check names in this output are the Portuguese ones the script used then;
  they are now `build`, `install`, `tests`, `layers`, `no-x11`, `no-blocking`,
  `clean-log`, `qml-enum`, `desktop-exec`, `desktop-valid`, `metainfo-valid` and
  `binary-starts`.)

## F0.4 — Backup of 0.1.0 and simulated reversion
- When: 2026-11-30 23:00
- Backup in `~/.local/share/surr-backup/0.1.0/` (0700), with `SHA256SUMS`:
  ```
  $ sha256sum -c SHA256SUMS
  .config/autostart/br.com.cepify.Surr.desktop: OK
  .config/surrrc: OK
  .local/bin/surr: OK
  .local/share/applications/br.com.cepify.Surr.desktop: OK
  .local/share/icons/hicolor/scalable/apps/br.com.cepify.Surr.svg: OK
  .local/share/knotifications6/surr.notifyrc: OK
  .local/share/metainfo/br.com.cepify.Surr.metainfo.xml: OK
  ```
- Simulation: `tools/plan/revert.sh --dry-run` (the option was called `--simular`
  when this was run)
  ```
  == conferindo o backup em ~/.local/share/surr-backup/0.1.0
     somas OK
  [simular] systemctl --user stop app-br.com.cepify.Surr@autostart.service
  [simular] install -D -p -m 755 ~/.local/share/surr-backup/0.1.0/.local/bin/surr ~/.local/bin/surr
  … (the other 5 files; the surrrc only with --com-surrrc, now `--with-surrrc`)
  [simular] systemctl --user start app-br.com.cepify.Surr@autostart.service
  ```
- Limits: the real reversion was not exercised (it would be one more daemon
  restart).

## F0.5 — Control restart of the current daemon (restart no. 1)
- When: 2026-11-30 22:58
- Command: `systemctl --user restart app-br.com.cepify.Surr@autostart.service`, and the log since the restart
- Output:
  ```
  saudável em 2s
  surr[733614]: surr.app: surr 0.1.0 pronto
  surr[733614]: surr.app: carteira aberta
  surr[733614]: qt.qpa.services: Failed to register with host portal … already associated   (expected)
  surr[733614]: surr.shortcut: atalho registrado; gatilho: "Pause"
  surr[733614]: surr.portal: sessão RemoteDesktop iniciada; teclado= true clipboard= true
  surr[733614]: surr.portal: EIS conectado
  surr[733614]: surr.inject: teclado virtual pronto
  ```
  (In today's English log these are `shortcut registered`, `RemoteDesktop session
  started`, `EIS connected` and `virtual keyboard ready`.)
- Limits: it does not prove the absence of a visual dialog, only that the three
  lines came within 2 s (with a dialog, the `Start` would stay pending and the
  `EIS connected` would not come).

## F0.6 — Dependencies
- When: 2026-11-30 23:03
- Command: `sudo -n env DEBIAN_FRONTEND=noninteractive apt-get install -y glslc spirv-headers sqlite3 espeak-ng`
- Output:
  ```
  glslc 2026.1-1 install ok installed
  spirv-headers 1.6.1+1.4.341.0-1 install ok installed
  sqlite3 3.46.1-9ubuntu0.5 install ok installed
  espeak-ng 1.52.0+dfsg-5build1 install ok installed
  (already present) libvulkan-dev 1.4.341.0-1 · libqt6sql6-sqlite 6.10.2 · qml6-module-org-kde-kirigami 6.24.0
                 qml6-module-org-kde-kirigamiaddons-formcard 1.11.0 · qml6-module-qtmultimedia 6.10.2 · ffmpeg 8.0.1
  ```

## F0.7 — Snapshot of the 0.1.0 contract
- When: 2026-11-30 23:06
- Command: `python3 tools/contract/contract.py generate pre-plano-0.2 > tests/contract/0.1.0.json`
  (the subcommand was `gerar` when this was run)
- Output of the self-check (subcommand `check`, then `conferir`):
  ```
  $ python3 tools/contract/contract.py check tests/contract/0.1.0.json
  contrato pre-plano-0.2 preservado: 15 chaves, 4 opções, 4 métodos D-Bus, 56 casos de teste
  ```
- Content: 15 `surrrc` keys with defaults; `--help --version --settings --preview`;
  `authorizePaste configureShortcut reloadSettings triggerDescription`; 56 cases in
  8 files; SHA-256 of `DictationStateMachineTest.cpp` and `TextReplacerTest.cpp`.

## F0.8 — `.gitignore` and commit of the plan
- When: 2026-11-30 23:10 · Commits: `7b480c5` (plan), `98e09c7` (.gitignore), `92a676e` (contract), `d3b2dde` (reversion)
- Commands:
  ```
  $ git check-ignore -v foo.gguf x.part a.wav h.sqlite3 data/models/silero-vad-v6.2-F32.gguf tests/fixtures/a.wav
  .gitignore:9:*.gguf  foo.gguf
  .gitignore:12:*.part x.part
  .gitignore:13:*.wav  a.wav
  .gitignore:15:*.sqlite3 h.sqlite3
  .gitignore:10:!data/models/silero-vad-v6.2-F32.gguf  (re-included on purpose)
  .gitignore:14:!tests/fixtures/**/*.wav             (re-included on purpose)
  $ git push -u origin plan/0.2
   * [new branch]      plan/0.2 -> plan/0.2
  $ git status --short     (empty after the commits)
  ```

## F1.1 — Guides read and rules that change the project
- When: 2026-11-30 23:15
- Read: `COMUNICACAO_COMIGO.md`, `guides/ENGENHARIA.md`, `guides/CONTEXT.md` (whole),
  `guides/COMMITS.md`, `ORQUESTRACAO.md` (§1–9).
- Note: section "Rules from the guides that change what the project did" of
  `DIARY.md`.

## F1.2 — `AGENTS.md`
- When: 2026-11-30 23:25
- `wc -l AGENTS.md` → **129** lines (target 60–140).
- Commands cited and what was executed in this session:
  ```
  cmake -S . -B build-dev … && cmake --build build-dev     → rc 0 (log in $XDG_RUNTIME_DIR/surr-plan/dev-build.log)
  QT_QPA_PLATFORM=offscreen ctest --test-dir build-dev …   → 100% tests passed, 0 tests failed out of 9
  ./verify.sh > … 2>&1; rc=$?                            → PASSED 12/12, rc=0 (F0.3)
  systemctl --user restart app-br.com.cepify.Surr@autostart.service → healthy in 2 s (F0.5)
  ```
  Debugging and probes are marked "(not verified in this session)" in the file
  itself.
- What left `CLAUDE.md` and where it went: the rules became short items in
  "Conventions and restrictions"; the full explanation of "Architecture: what is
  not obvious" was moved, with no change of meaning, to `docs/ARCHITECTURE.md`
  (86 lines). The `LEARNING.md` rules became the "Learning" block from CONTEXT §2.5.

## F1.3 — `CLAUDE.md` as a bridge
- When: 2026-11-30 23:27
- `CLAUDE.md` with 12 lines: `@AGENTS.md`, `@LEARNING.md` and two rules specific to
  Claude Code (subagents without Fable; reread the diary after a summary). The
  mention of Fable was removed from `AGENTS.md` so as not to duplicate it.
- The two imports resolve (`test -f AGENTS.md`, `test -f LEARNING.md`), with no
  cycle (`AGENTS.md` does not cite `CLAUDE.md`).

## F1.4 — `LEARNING.md` migrated to an index and topics
- When: 2026-11-30 23:20
- Command: `git show pre-plano-0.2:LEARNING.md > antigo.md; python3 tools/plan/check_learning_migration.py antigo.md .`
- Output right after the migration (before the two fixes the plan asked for):
  ```
  entradas antes: 21
  tópicos migrados depois: 21
  entradas preservadas byte a byte: 21
  links no índice: 22 · quebrados: 0 · tópicos sem link: 0
  linhas do LEARNING.md: 54
  rc=0
  ```
- After the requested fixes (dead reference to `PROMPT_DE_VERIFICACAO.md` and
  update of the "FROZEN" entry), the same check points to exactly the two topics
  edited on purpose and no other:
  ```
  NÃO PRESERVADA: ### 2026-08-31 — O veredito de "pronto" é o código de saída do `verify.sh`
  NÃO PRESERVADA: ### 2026-08-31 — O projeto está CONGELADO: auditoria nova só com defeito real de uso
  entradas preservadas byte a byte: 19
  links no índice: 22 · quebrados: 0 · tópicos sem link: 0
  ```
  In both, the date, the evidence and the reason remain; only the sentence with
  the nonexistent file was replaced (with the note "Correction on 2026-11-30") and
  the freezing entry gained an "Update on 2026-11-30" at the top.
- `grep -rn PROMPT_DE_VERIFICACAO docs/learning LEARNING.md` → only the correction note.

## F1.5 — `ACCEPTANCE.md` unfrozen
- When: 2026-11-30 23:28
- `git diff ACCEPTANCE.md` (the contract was in Portuguese at the time):
  ```
  -- Qualquer provider de transcrição além da Groq e do servidor Whisper próprio.
  -- Edição, formatação ou pós-processamento do texto transcrito. O surr entrega o
  -  que a API devolveu.
  -CONGELADO em 27d27aa — 2026-08-31. Só mexer com pedido explícito meu ou defeito
  -real de uso.
  +DESCONGELADO em 2026-11-30 por pedido explícito do Daniel (plano 0.2,
  +`docs/plan/REQUEST.md`). Congelado antes em 27d27aa — 2026-08-31.
  ```
  (In English: the two "Is NOT part" lines about other transcription providers
  and about editing or post-processing the text were removed, and the line
  "FROZEN at 27d27aa — 2026-08-31. Only touch with an explicit request from me or
  a real usage defect." became "UNFROZEN on 2026-11-30 at Daniel's explicit
  request (plan 0.2, `docs/plan/REQUEST.md`). Frozen before at 27d27aa —
  2026-08-31.")

## F1.6 — Verification of CONTEXT §4.5
- When: 2026-11-30 23:30
- Static: `AGENTS.md` at the root and sufficient without `CLAUDE.md` (commands,
  restrictions, learning); a bridge with real imports; a portable learning block
  in `AGENTS.md`; 22 index links resolving (F1.4); only existing guides cited.
- Execution, in a new, clean session:
  ```
  $ timeout 120 claude -p --model haiku "…só com o que já está no seu contexto… (1) primeira regra de
    'Como o Daniel quer que se trabalhe aqui'? (2) primeiro link de 'Bugs e soluções'?…" \
    --disallowedTools "Bash,Read,Grep,Glob,Edit,Write"
  (1) … no `AGENTS.md` é **"Acrescentar, nunca remover"** …
  (2) … no `LEARNING.md` é **"No boot, o surr nasce antes do portal e monta as sessões em dobro"**.
  As duas respostas vêm só do contexto carregado, sem consultar arquivos.
  ```
  (The prompt asked, using only what was already in the context, for (1) the first
  rule of "How Daniel wants work done here" and (2) the first link of "Bugs and
  fixes". Both answers, "Add, never remove" and "At boot, surr starts before the
  portal and builds the sessions twice", came from the loaded context alone,
  without consulting files.)

## F1.7 — Memory of the request
- When: 2026-11-30 23:26
- 1. `docs/plan/REQUEST.md` untouched (only the status column will be filled in F12.6).
- 2. `AGENTS.md`, section "How Daniel wants work done here" (6 rules).
- 3. `docs/learning/feedback-how-daniel-wants-the-work.md` (`type: feedback`), with a
  link in the index, section "How Daniel wants the work" — checked in F1.4 (0 broken).

## F3.1 — Submodule and isolated build with Vulkan
- When: 2026-11-30 23:40 · Commits: `fa356e8`
- `git submodule status` → ` af4ea6d44ebf23ab6b70b6d698b8bb50d2ec3982 third_party/transcribe.cpp (v0.5.2)`
- From-scratch build of the engine alone (`cmake -S engine -B <tmp> -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build <tmp>`),
  with the library's tests and examples off (`TRANSCRIBE_BUILD_TESTS/EXAMPLES=OFF`):
  ```
  [517/518] Linking CXX executable surr-engine
  rc=0 segundos=138
  máximo: gpu=53°C cpu=84°C
  ```
  The library alone, as a top-level project, had taken 183 s.
- Trap found: transcribe.cpp builds the headers path with `CMAKE_SOURCE_DIR`; as a
  subproject it gave `transcribe.h: Arquivo ou diretório inexistente` (No such file
  or directory). Fixed in `engine/CMakeLists.txt` with
  `target_include_directories(transcribe PUBLIC …/include)`.
- Limits: the time of the whole `verify.sh` (surr build + engine) is measured in F11.1.

## F3.2 — `surr-engine`: protocol, isolation, dying with the parent
- When: 2026-11-30 23:55 · Commits: `fa356e8`, `5e0c132`
- Protocol test against the real engine (`ctest -L engine`):
  ```
  PASS EngineProtocolTest::helloReportsVersionAndCpu / vadFindsSpeechInSpeechClip /
       vadFindsNothingInSilenceAndNoise / vadTrimsOnlyTheEdges / loadMissingModelIsModelNotFound /
       transcribeWithoutModelIsNotLoaded / unknownOperationIsBadRequest / invalidWavIsAudioInvalid
  ```
- `ldd build-dev/bin/surr-engine`: libQt6Core, libvulkan, libstdc++, libgomp, ICU, glib…;
  `grep -ciE 'Qt6Gui|Qt6DBus'` → **0**.
- Killing the parent: `tests/engine_orphan.sh` (test `engineorphan`) starts the engine under an `sh`, sends
  `kill -9` to the `sh` and waits for the engine to vanish:
  ```
  4/4 Test #13: engineorphan .....................   Passed    0.42 sec
  ```
  Mechanism: `prctl(PR_SET_PDEATHSIG, SIGTERM)` at the start of `main`.
- Log: the engine writes to standard error only the library's warnings/errors (WARN/ERROR level) and never
  the text: `engine/main.cpp`, `libraryLog`.

## F3.3 — Built-in VAD, self-test
- When: 2026-11-30 23:50 · Commits: `3d05a42`
- SHA-256 of the model copied from Handy (`src-tauri/resources/models/`):
  `0d871a800c420fdd5d1b17a3aea4296d1c39608f0ff4a9295eb76457eb1c88e6` = Appendix A.
  `data/CMakeLists.txt` checks the sum at configure time (`FATAL_ERROR` if it differs) and installs into
  `share/surr/models/` with the license.
- `build-dev/bin/surr-engine --selftest tests/fixtures/audio/fleurs-ptbr-1.wav`:
  ```
  silêncio: 0 segmento(s)
  ruído: 0 segmento(s)
  fala: 1 segmento(s)
  autoteste OK
  rc=0
  ```
  (with `fleurs-ptbr-2.wav`: `fala: 2 segmento(s)`.) The labels mean silence, noise
  and speech: 0, 0 and 1 segments; self-test OK.

## F3.4 — Devices
- When: 2026-11-30 23:45
- `surr-engine --devices`:
  ```
  transcribe.cpp 0.5.2 ['cpu', 'vulkan'] núcleos 6
    0 igpu vulkan AMD Radeon Graphics (RADV RENOIR) 16240 MiB
    1 gpu vulkan NVIDIA GeForce RTX 3060 12534 MiB
    2 cpu cpu AMD Ryzen 5 4600G with Radeon Graphics 31457 MiB
  ```
  (`núcleos 6` = 6 cores.)
- `auto`/`gpu` picks the RTX 3060 (the dedicated GPU with the most memory; the integrated one is `igpu` and is
  left out): `carregado em 990 ms no backend Vulkan1 (NVIDIA GeForce RTX 3060)` (loaded in 990 ms on the
  Vulkan1 backend).
- `--accelerator cpu`: `['cpu'] ['cpu']` — Vulkan is not even registered (backend mask).

## F3.5 — Fixtures and engine tests in ctest
- When: 2026-11-30 23:58 · Commit: `5e0c132`
- `tests/fixtures/audio/`: 3 FLEURS pt-BR clips (CC-BY 4.0, attribution in `tests/fixtures/README.md`),
  `silence-2s.wav` and `noise-2s.wav` generated.
- `QT_QPA_PLATFORM=offscreen ctest --test-dir build-dev -L engine`:
  ```
  1/4 Test #10: engineclient .....................   Passed    2.88 sec
  2/4 Test #11: engineprotocol ...................   Passed    0.17 sec
  3/4 Test #12: engineselftest ...................   Passed    0.17 sec
  4/4 Test #13: engineorphan .....................   Passed    0.42 sec
  100% tests passed, 0 tests failed out of 4
  ```

## F3.6 — Engine gate
- When: 2026-11-30 23:05–23:30
- Download of the Turbo Q8_0 with `curl --retry 3 -C -` into `~/.local/share/surr/models/`:
  `sha256sum` → `b2e30cc286bc9f3aba4db9099fc7403543497c05ce7100d0d83091ddfd25a183` = Appendix A (886381760 bytes).
- Parity, 200 fixed clips (`tools/eval/fleurs200.txt`, the first 200 of the bench's FLEURS manifest),
  `tools/eval/engine_bench.py parity` + `score`:
  ```
  surr_parakeet-ultra-Q8_0_vulkan: WER 3.18%   tcpp_parakeet-ultra-Q8_0: WER 3.15%   difference: +0.02
  surr_whisper-turbo-Q8_0_vulkan:  WER 3.30%   wcpp_large-v3-turbo-q8_0_beam5: WER 3.03%   difference: +0.27
  ```
- Latency (10.08 s clip, median of 3) and VRAM before/loaded/after:
  ```
  turbo  gpu: load 703 ms, transcribe 341 ms, VRAM 1400 → 2361 → 1400 MiB
  turbo  cpu: load  61 ms, transcribe 10318 ms
  ultra  gpu: load 592 ms, transcribe 131 ms, VRAM 1387 → 2129 → 1387 MiB
  ultra  cpu: load 367 ms, transcribe 655 ms
  ```
- Maximum temperature: GPU 73 °C; CPU 85 °C (watchdog pause, maximum reading 87 °C).
- Criterion: parity ≤ 0.5 point on both ✔; 10 s under 2.5 s in three combinations ✔. Vulkan is
  faster than CPU on both models: `auto` = dedicated GPU.
- Table and decision: `docs/ENVIRONMENT-FINDINGS.md` §17 and `docs/learning/decision-local-engine.md`.

## F3.7 — `EngineClient` in `surr_core`
- When: 2026-12-01 00:40 · Commits: `5e0c132`, `3eb16ae`, `bdeeca5`
- Tests with the fake engine (`tests/FakeEngine.cpp`: slow, hung, crash, garbage, error):
  ```
  ✔ roundTrip ✔ requestsRunOneAtATimeInOrder ✔ slowReplyHitsDeadlineAndNextRequestRecovers
  ✔ hangingEngineIsKilledOnDeadline ✔ crashFailsRequestAndNextOneRestarts ✔ garbageOnStdoutIsIgnored
  ✔ cancelInterruptsInFlightAndDropsQueue ✔ stopFailsPendingAndNextRequestRestarts
  ✔ missingProgramFailsFast ✔ engineErrorCodeIsPassedThrough        Totals: 12 passed
  ```
- Deadlines per operation and fallback to CPU (in `LocalProvider`, which is what chooses the deadline):
  load 180 s; transcribe `max(60 s, 10×dur)` GPU / `max(300 s, 20×dur)` CPU —
  `timeoutsFollowThePlan` (60,000 / 300,000 / 300,000 / 1,200,000 ms); VAD 15 s in `VadAnalyzer`.
  Restart after a crash and fallback: `gpuCrashRetriesOnCpuWithNotice` (the engine with `--accelerator gpu`
  dies in `transcribe`; the client brings up another with `cpu`, transcribes, returns a notice; the next
  load asks for `gpu` again).
- Provoked red (during development): the test `slowReplyHitsDeadlineAndNextRequestRecovers`
  failed in the first version (`'next.ok' returned FALSE`): after the deadline the next request went to the
  dying process. Fixed with `abandonProcess()`; the test went green.
- `no-blocking`: `grep -rnE 'QEventLoop|waitForFinished' src/` → 0 occurrences.

## F4.1 — Model catalog
- When: 2026-12-01 00:20 · Commit: `96a9596`
- `src/core/catalog/models.json` (resource `:/surr/catalog/models.json`): 6 models from Appendix A
  (Turbo Q8_0 default, Turbo Q5_K_M, Parakeet Ultra, Parakeet TDT v3, Qwen3-ASR 1.7B, Whisper Large v3),
  with repository, revision, bytes and SHA-256 copied from Handy's `catalog.json`; `minEngine` ≤ 0.5.2.
- `catalog` check (`verify.sh`), in both directions, in a temporary working tree:
  ```
  green:                rc=0
  SHA with 63:          whisper-large-v3-turbo-q8_0: SHA-256 malformado      rc=1
  host "http://evil.com": host malformado: http://evil.com                   rc=1
  ```
- Test `catalogValidationCatchesBrokenEntries`: the built-in catalog validates; a JSON with a 63-character
  SHA yields exactly 1 problem, citing the SHA-256.

## F4.2 — `ModelStore`
- When: 2026-12-01 00:45 · Commit: `96a9596`
- Test `storeAcceptsCopyOnlyAfterHash`: a tampered file is refused; the right one accepted; a file of the right
  size placed by hand goes through `Verifying` and ends `Corrupt`, never `Ready`.
- Bench models reused by copying, with the sum checked (`surr-probe-models import`):
  ```
  importado: parakeet-ultra-q8_0 — copiado e conferido          (5,4 s)
  importado: parakeet-tdt-0.6b-v3-q8_0 — copiado e conferido
  recusado:  — o tamanho não corresponde a nenhum modelo do catálogo   (canary-1b-v2, outside the catalog)
  $ surr-probe-models list
  whisper-large-v3-turbo-q8_0  ready · parakeet-ultra-q8_0  ready · parakeet-tdt-0.6b-v3-q8_0  ready · (the rest) absent
  ```
- Defect found and fixed: the refusal by size was emitted synchronously and the probe got stuck
  (the notice arrived before the event loop). Now it is always asynchronous.

## F4.3 — `ModelDownloader`
- When: 2026-12-01 00:35 · Commit: `96a9596`
- Tests against a local HTTP server (`tests/ModelDownloaderTest.cpp`, `TinyHttp`):
  ```
  ✔ downloadsAndVerifies ✔ resumesAfterDropWithRange ✔ wrongHashIsRejectedAndPartRemoved
  ✔ http416RestartsFromZeroOnceThenFails ✔ redirectToPlainHttpIsRefused
  ✔ httpsOnlyAndAllowedHostsOutsideTestMode ✔ unsafeFileNameIsRefused ✔ serverIgnoringRangeStartsOver
  ✔ cancelRemovesPart ✔ catalogValidationCatchesBrokenEntries ✔ storeAcceptsCopyOnlyAfterHash
  Totals: 13 passed
  ```
  Drop in the middle: the server cuts at 1 MB; the second call asks for `Range: bytes=<what was left>` and the
  final file is identical to the server's. Redirect to `http://` → `redirect_refused`.
- Deadlines: connection 20 s (timer until the headers) and stall 60 s (`setTransferTimeout`);
  disk space through `QStorageInfo`; the application's proxy (the `ProxyResolver` already applied it).

## F4.4 — Real download, end to end, interrupted
- When: 2026-12-01 00:55
- Command: `surr-probe-models download whisper-large-v3-turbo-q5_k_m`, killed with `SIGKILL` when the
  `.part` went past 200 MB, and called again:
  ```
  início: 0 bytes já no .part
  surr.net: baixando "whisper-large-v3-turbo-q5_k_m" a partir de 0 de 619628128 bytes
  == interrompido com 246947855 bytes no .part
  início: 246947855 bytes já no .part (retomada)
  surr.net: baixando "whisper-large-v3-turbo-q5_k_m" a partir de 246947855 de 619628128 bytes
  surr.net: modelo "whisper-large-v3-turbo-q5_k_m" baixado e conferido
  concluído em 8 s; SHA-256 conferido
  $ sha256sum whisper-large-v3-turbo-Q5_K_M.gguf
  977b5db4e004349dffd1ab9caa10ba5aaba3fc3edd3ba72cadb84328a3203e36   (= Appendix A)
  ```

## F4.5 — `LocalProvider`
- When: 2026-12-01 01:00 · Commits: `bdeeca5`, `85db033`
- Tests with the fake engine:
  ```
  ✔ notConfiguredWithoutModel ✔ transcribesAndReportsSegments ✔ preloadMeansOneLoadOnly
  ✔ gpuCrashRetriesOnCpuWithNotice ✔ cpuCrashFailsWithFriendlyMessage ✔ unloadAfterIdleZeroStopsEngine
  ✔ neverUnloadDuringCycle ✔ cancelReportsCancelled ✔ timeoutsFollowThePlan ✔ vadReportsSpeech
  ✔ vadFailsOpenWhenEngineIsMissing        Totals: 13 passed
  ```
- With a real model, through the probe (`surr-probe-transcribe <wav> local`):
  ```
  modelo whisper-large-v3-turbo-q8_0 — acelerador auto
    latência 1102 ms (inclui carregar)  texto "Aaron Smith cancelou os shows restantes da sua turnê."
  modelo parakeet-ultra-q8_0 — acelerador cpu   (surrrc isolado)
    latência 1133 ms (inclui carregar)  texto "Só podemos imaginar o que o teclado irá se tornar quando algo mais novo surgir."
  ```
- New keys in `Settings` (Appendix F.1): `Local/model`, `accelerator`, `gpuDevice`, `threads`,
  `unloadMinutes` and the other 0.2 ones, with the specification's defaults; `contract.py check` stays green.
- Errors in Portuguese (as the app's messages were then): `failureFor()` in `src/core/LocalProvider.cpp`
  (model missing → "The model has not been downloaded yet. Open Settings → Local models."; memory; GPU;
  deadline; engine stopped).

## F4.6 — Unload the idle model
- When: 2026-12-01 00:10 · Commits: `bdeeca5`, `bb48b4b`
- Tests: `unloadAfterIdleZeroStopsEngine` (0 = unload right after) and `neverUnloadDuringCycle`
  (with the cycle active, unloading waits; when it ends, it unloads).
- On the test instance, with `Local/unloadMinutes=0`, VRAM sampled every 0.5 s (`nvidia-smi`):
  ```
  surr.engine: modelo "whisper-large-v3-turbo-q8_0" carregado em 652 ms no backend "Vulkan1"
  surr.app: ciclo 1 terminou: "copied"
  surr.engine: modelo local ocioso; descarregando
  VRAM (MiB): 1413 ×3 → 2273 ×14 → 2378 → 2374 → 1413 ×6
  ```
  Default of 5 min (`Local/unloadMinutes`), configurable; −1 = never.

## F5.1 — State machine: analysis, refinement, modes, external events
- When: 2026-12-01 01:30 · Commit: `326000d`
- `git diff --stat pre-plano-0.2 -- tests/DictationStateMachineTest.cpp` → empty (file untouched).
- `build-dev/bin/statemachine` → `Totals: 16 passed` (the 14 functions of 0.1.0).
- New file `tests/DictationStateMachineStagesTest.cpp`, one function per new race:
  `Totals: 23 passed` (21 cases: stages off keep the old sequence; analysis with trimming;
  no speech; VAD failure; cancel during analysis; text rejected as no speech; refinement; failure and
  empty response of the refinement deliver the original; cancel during refinement; press ignored during
  refinement; "always"; refine shortcut; toggle; hybrid tap/hold/in-between; external without
  minimum; stop before the microphone opens; external toggle; busy external ignored).
- New states at the end of the enum (`Analyzing`, `PostProcessing`); new reason `NoSpeech` at the end.

## F5.2 — VAD in the cycle, for the three services
- When: 2026-12-01 03:06 · Commits: `bb48b4b`, `873a62a`
- Test instance, no network and no keys (empty file fallback):
  ```
  --provider groq   + silence → cycleFinished 'no_speech'; history groq no_speech, 0 ms of speech
  --provider cepify + noise   → cycleFinished 'no_speech'; history cepify no_speech, 0 ms of speech
  --provider groq   + speech  → cycleFinished 'failed' (no key), 5276 ms of speech measured
  --provider local  + speech  → cycleFinished 'copied', 5244 ms of speech, correct text
  ```
  With no speech, no service is called (the "failed" only appears when there was speech).
- A VAD failure carries on with the whole audio: `vadFailsOpenWhenEngineIsMissing` (VadAnalyzer returns
  `ok=false`, `not_started`) and `analysisFailureFallsBackToOriginalAudio` (the machine transcribes the
  original WAV).

## F5.3 — External control
- When: 2026-12-01 02:45 · Commits: `925ac1d`, `bb48b4b`
- `/Control` gained `startDictation`, `stopDictation`, `toggleDictation`, `cancelDictation`, `status`,
  `downloadModel`, `cancelModelDownload`, `deleteModel`, `modelStates`, `setHistoryPaused`,
  `copyLastTranscription`; signals `stateChanged`, `cycleFinished`, `modelDownloadProgress`,
  `modelStateChanged`, `historyChanged` (none with text).
- Integration on the test instance (`tools/e2e/dictation.sh`): `--status` → `estado=idle servico=local …`;
  `--start`, `--stop`, and the signal `cycleFinished (uint64 1, 'copied')` captured by `gdbus monitor`.
- Without a daemon:
  ```
  $ QT_QPA_PLATFORM=offscreen surr --instance vazio --status
  o surr não está rodando
  rc=3
  processos surr antes=1 depois=1   (only the user's daemon)
  ```
  (`--instance vazio` means "empty"; the message means "surr is not running".) The control options are
  handled before `KDBusService` and `registerAppId`, with `NoAutoStart`.

## F5.4 — Optional shortcuts off by default
- When: 2026-12-01 02:30 · Commit: `31788db`
- `tests/ShortcutListTest.cpp`: `defaultListIsTheOneFrom010` compares the list with the optional ones
  off against that of 0.1.0 (id `dictate`, `description` "Segurar para ditar" (Hold to dictate), `preferred_trigger`
  "Pause"): identical; `optionalShortcutsAppendOnlyWhenEnabled`: the new ones only enter when turned on, at the end.
  `Totals: 4 passed`.

## F5.5 — Test instance and end-to-end dictation
- When: 2026-12-01 03:04 · Commits: `bb48b4b`, `873a62a`
- `tools/e2e/dictation.sh` (virtual microphone per D12, instance `--instance e2e`, isolated XDG):
  ```
  estado=idle servico=local modelo=whisper-large-v3-turbo-q8_0 (ocioso)
  sinal: cycleFinished (uint64 1, 'copied')
  surr.engine: modelo "whisper-large-v3-turbo-q8_0" carregado em 620 ms no backend "Vulkan1"
  surr.engine: transcrição local em 669 ms; 75 caracteres
  último: #1 … local/whisper-large-v3-turbo-q8_0 ok, 7296 ms de áudio, 5244 ms de fala, 75 caracteres, áudio guardado
  texto do histórico: O gabinete do governador afirmou que 19 dos feridos eram agentes policiais.
  referência:         O gabinete do governador afirmou que 19 dos feridos eram agentes policiais.
  WER: 0.0% (0 erros em 12 palavras)
  ```
- After the script: `pactl list short modules | grep -c surr_e2e` → **0**; default output and input
  before and after equal (`alsa_output.pci-0000_09_00.6.analog-stereo` / `….monitor`); `pgrep -xa surr`
  → only the user's daemon; no WAV left in the instance's runtime.
- The instance never opens KWallet (`SecretStore::forceFileFallback`), does not register a tray icon
  or send a notification, and does not talk to the portal.

## F6.1 — `surr_store`
- When: 2026-12-01 03:00 · Commit: `1501ead`
- `build-dev/bin/historystore` → `Totals: 14 passed`: creation from scratch with 0600/0700
  (`createsFromScratchWithPrivatePermissions`), migration of a version-0 database, two
  concurrent connections (50 alternating writes), a future-version database (user_version 7) opened read-only
  with the file **byte for byte equal** afterwards, accent-insensitive search (FTS5, `itau` finds "Itaú"),
  search text never becomes syntax (`'; DROP TABLE entries; --` and the like), filters and pagination.
- Defect found by the test and fixed: "cannot change into wal mode from within a transaction"
  (the `user_version` query was still open).

## F6.2 — Recordings and retention
- When: 2026-12-01 03:00 · Commit: `1501ead`
- With a controlled clock (`applyRetention(now, …)`): `retentionRemovesOldTextAndAudioButKeepsFavorites`
  (400-day-old text goes with the recording; an old favorite stays; 100-day-old audio goes and the text stays),
  `audioCapRemovesOldestFirst` (a 2500-byte cap removes the three oldest), `zeroMeansNeverDelete`,
  `adoptRecordingIsPrivateAndRemoveDeletesIt` (0600, moved, `../` refused). Cleanup runs 1 min
  after startup and every 6 h, only while the machine is idle.

## F6.3 — Every cycle with audio becomes a record; a history error does not bring down dictation
- When: 2026-12-01 03:05 · Commit: `873a62a`
- Test instance:
  ```
  silence             → 'no_speech'; history no_speech: 1, recording kept
  model not downloaded → 'failed';    history failed: 1, recording kept
  History/enabled=false → 'copied';   history total 0, recordings 0, no WAV left (0.1.0 behavior)
  database 0400 (read-only) → 'copied'; "histórico indisponível; os ditados seguem sem registro"
  speech with Local   → 'copied';     history ok: 1 (text above, F5.5)
  ```
- "Pause history" (`History/paused`, D-Bus `setHistoryPaused`) uses the same path as off.

## F6.6 — Probe `surr-probe-history`
- When: 2026-12-01 03:04 · Commit: `873a62a`
- Output (test instance):
  ```
  ok: 1 · failed: 0 · no_speech: 0 · total: 1 (esquema v1)
  último: #1 2026-12-01T03:04:12Z local/whisper-large-v3-turbo-q8_0 ok, 7296 ms de áudio, 5244 ms de fala, 75 caracteres, áudio guardado
  ```

## F7.1 — Text stages in a fixed order
- When: 2026-12-01 03:40 · Commits: `e6e1936`, `5817cb5`
- `orderIsGuardsFillersWordsReplacements`: "hã, o gtran caiu" with the word `GETRAN`, hesitations on and the
  rule `GETRAN = Getran (sistema)` → `o Getran (sistema) caiu` (the exact replacement runs last and wins).
- `replacementsRunAgainAfterPostProcess`: `afterPostProcess` applies the replacements to the LLM's text.
- `git diff --stat pre-plano-0.2 -- tests/TextReplacerTest.cpp` → empty (intact); `textreplacer` passes.
- End to end (test instance, clip 2): rule `Aaron Smith = Aerosmith` and trailing space on →
  history `Aerosmith cancelou os shows restantes da sua turnê. ` (with the space).

## F7.2 — Custom words
- When: 2026-12-01 03:35 · Commit: `e6e1936`
- Fixed set in `tests/TextPipelineTest.cpp::customWordsEvaluationSet`:
  ```
  palavras personalizadas: 67 casos (42 de troca, 25 que não podem mudar); acertos 40/42 (95.2%); falsos positivos 0
     errou: "cepifai respondeu" → "cepifai respondeu" (esperado "Cepify respondeu")
     errou: "o modelo parakit" → "o modelo parakit" (esperado "o modelo Parakeet")
  ```
  (67 cases: 42 swap cases and 25 that must not change; 40/42 hits (95.2%); 0 false positives; the two
  misses are listed.)
- Red provoked by the set itself, in the first version: `FALSO POSITIVO: "GETRAN, DETRAN e Itaú." →
  "DETRAN, DETRAN Itaú."` (false positive) — fixed with two guards (a span that is already a registered form is
  not touched; a multi-word span does not swallow a common word).
- The Vocabulary keeps existing and going to the model; the custom words go too (prompt on Groq,
  hotwords on the own server, vocabulary on Local) — `5817cb5`.

## F7.3 — Hesitations
- When: 2026-12-01 03:35 · Commit: `e6e1936`
- `fillersRemovedOnlyNonWords`: "hã, eu acho que ahn vai dar certo" → "eu acho que vai dar certo"; "hum, então tá"
  → "então tá"; "éé, vamos lá" → "vamos lá"; preserved unchanged: "é isso, né", "então é verdade",
  "ah, entendi", "há três dias", "um dois três", "humano", "hambúrguer", "mmorpg".
- `fillersCollapseTripleRepeats`: "que que que eu fiz" → "que eu fiz"; "muito muito bom" stays.
- Off by default (`Text/fillerRemoval=false`).

## F7.4 — Guards against invented text
- When: 2026-12-01 03:35 · Commits: `e6e1936`, `5817cb5`
- `vocabularyEchoIsNoSpeech` (an echo of 4 terms → no speech; a real sentence with 2 terms stays) and
  `phantomPhraseOnlyWithLittleSpeech` ("Legendas pela comunidade Amara.org", "Obrigado por assistir!",
  "[Música]", "♪ ♪" and, with the VAD off, "Tchau, tchau." → no speech; with 4 s of speech, "Obrigado por
  assistir" stays).
- In the cycle: `onTranscriptionRejectedAsNoSpeech` → a `no_speech` record with the audio (same path proven in F6.3).

## F7.5 — User hook
- When: 2026-12-01 03:35 · Commit: `e6e1936`
- `hookWorksFailsAndTimesOut`: a `tr` hook returns "OI; RM -RF ~" for "oi; rm -rf ~" (the text is data, no
  shell); `exit 3` → original; `sleep 30` with a 1.5 s deadline → original in under 4 s; nonexistent
  path → original. Real deadline: 30 s (`UserHook::kTimeoutMs`). Off by default.

## F2.1 — Snapshot tool
- When: 2026-12-01 04:00 · Commits: `1886673`, `e9e0730`, `ee7e2f0`
- Command: `build-dev/bin/surr-snapshot <folder> [--theme light|dark] [--size WxH] [--pages …] [--capsule] [--samples]`
  (the options were `--tema claro|escuro`, `--tamanho`, `--paginas`, `--capsula` and `--exemplos` when this was run)
  — `QT_QPA_PLATFORM=offscreen`, isolated XDG created by the tool itself (with the color scheme's `kdeglobals`),
  keys forced into the file (it never opens KWallet).
- Output: `10 imagem(ns) em …/final/claro · sem avisos do QML` (10 images, no QML warnings; same for dark,
  760×520 in both themes and 8 capsule states in both themes), `rc=0`.
- Provoked red: `text: naoExiste.texto` planted in `PageApp.qml` →
  `FALHOU: 1 aviso(s) do QML — PageApp.qml:14: ReferenceError: naoExiste is not defined`, `rc=1` → file
  restored (`git diff --stat` empty), rebuilt, `sem avisos do QML`, `rc=0`.
- Limits: the snapshot proves that the page loads and how it looks; it does not prove clicks or keyboard.

## F2.2 — Window with side navigation and parity
- When: 2026-12-01 04:05 · Commits: `1886673` (shell and 0.1.0 pages), `e9e0730` (new pages)
- Parity (each control of `Settings.qml` from `pre-plano-0.2` and where it ended up, checked by `grep` in `src/qml`):

  | Old control | New page |
  |---|---|
  | Service, Groq model, language, own-server address | Transcription |
  | Vocabulary (`hotwords`), Replacements | Vocabulary (taken out of Transcription: they now live with the custom words) |
  | KWallet unavailable, Groq key (save, delete, import the old one, coming from the environment), own-server key, Test connection | Transcription |
  | Microphone | Audio |
  | Minimum duration, Change shortcut… | Dictation |
  | Paste automatically, Ctrl+Shift+V in terminals, Authorize… | Paste |
  | Start with the session, debug mode | App |
  | Status bar, "there are changes", OK, Apply, Cancel | fixed footer of the window (`Settings.qml`) |

  No control without a place (a `grep` of each old `backend.<name>` found the new page).
- `surr --settings` opens this window; `--history` and `--settings --page <name>` open on a page (`059cb27`).
- Existing tests passing: `ctest` 26/26 (`25f5029`), contract `pre-plano-0.2 preservado: 15 chaves,
  4 opções, 4 métodos D-Bus, 56 casos de teste`.
- Snapshots: the 10 pages in `…/snap/final/{light,dark}` (980×700), seen one by one.

## F2.3 — Keyboard, minimum size and themes
- When: 2026-12-01 04:00 · Commits: `1886673`, `e9e0730`
- Minimum size 760×520 (`SettingsWindow`), side list with `keyNavigationEnabled` and `activeFocusOnTab`,
  initial focus on the list; colors only from `Kirigami.Theme` (no fixed color in the pages).
- Snapshots: the 10 pages in light and dark, at 980×700 and at 760×520 (40 images), with no QML warning.
  Seen: nothing clipped at the minimum — the content scrolls under the opaque footer.
- Limits: keyboard use is not exercised by script (the snapshot does not press keys).

## F2.4 — Look at the PNGs and fix
- When: 2026-11-30 to 2026-12-01 · Commits: `1886673`, `e9e0730`, `ee7e2f0`, `f51254b`
- Before → after (each one seen in the PNG):
  - Dark theme came out white → isolated `kdeglobals` with the scheme and `QT_QPA_PLATFORMTHEME=kde`.
  - The FormCard card painted over the footer at 760×520 (scrolled) → `layer.enabled` on the page, clip
    in the `Loader` and an opaque background on the footer.
  - Empty combo boxes on open → index set in `Component.onCompleted` (Dictation; "Service" of the
    File page).
  - History with "undefined · undefined" on every item → the `model` role collided with the delegate's
    special property; roles declared one by one, renamed to `modelName`.
  - Bench note misaligned outside the card (Models) → inside the catalog card.
  - "Trailing space" repeated in Vocabulary and Paste → stays only in Paste.
  - "Strictness" on the tolerance control (the meaning was the reverse) → "Tolerance".

## F4.7 — Local option and Local models page
- When: 2026-12-01 04:10 · Commits: `1886673` ("Local" option in Transcription), `e9e0730`, `ee7e2f0`
- Page: name, size, languages, license with attribution, error measured on the bench (FLEURS, MuPe, CORAA and
  average), download/cancel/delete (through the daemon, by D-Bus; delete with confirmation), progress, accelerator,
  graphics card (when there is more than one), unload after N minutes, "Test with the sample clip".
- Snapshots (`surr-snapshot --samples --size 980x1700 --pages models`, light and dark):
  - empty: "No model downloaded" in the model choice, "Test" disabled (XDG without models);
  - ready: Turbo Q8_0 "Downloaded", in green, with "Delete";
  - error: Turbo Q5_K_M "Corrupted file", in red, with "Download" and "Delete";
  - downloading: Parakeet Ultra "Downloading 42%", progress bar and "Cancel";
  - absent: the other three with the size and "Download".
- Limits: "Test" and the download were proven in F4.4/F4.5 through the same code (`LocalProvider`,
  `ModelDownloader`); here only the screen.

## F5.6 — Capsule: new states
- When: 2026-12-01 04:00 · Commit: `a561975`
- `OverlayController::State`: `Hidden, Preparing, Recording, Transcribing, Success, Error, LoadingModel,
  Refining, Notice` — the three new ones at the end; `qml-enum` check ✔ in `verify.sh` (13/13).
- `surr-snapshot --capsule` (light and dark): 8 images, no warning — Preparing…, recording 1.4 s,
  Transcribing…, Done, error, **Loading model…** (blue), **Refining…** (purple), **No speech detected**
  (amber, info icon). `--preview` walks through all 8 (`src/main.cpp`, 11.5 s).

## F5.7 — Dictation page
- When: 2026-12-01 04:00 · Commit: `1886673`
- Snapshot (light, dark and 760×520): shortcut (Change shortcut…), key mode (hold, toggle,
  hybrid, with the explanation of each), minimum duration, silence filter (on, minimum speech, margin) and
  optional shortcuts with the warning "When you turn one of these on, KDE asks for confirmation".

## F6.4 — History page
- When: 2026-12-01 04:15 · Commits: `e9e0730`, `059cb27`
- Page: search (accent-insensitive, with a 250 ms delay), status filter, favorites only, pagination of 50 with
  "Show more"; per item: listen (QtMultimedia), copy, see raw/final, retranscribe with another
  service, refine, export (.txt/.md), favorite, delete with confirmation; "Delete the entire history…" with
  confirmation; keeping and retention. States: empty ("No dictations yet" / "Nothing found"), error
  ("Could not open the history"), loading (busy indicator while `state = loading`, until the first `reload`).
- Snapshots with a sample database (`--samples`: 5 invented records — ok, favorite, no speech,
  failed, file): date in local time zone, duration, service/model, filled star on the favorite, "no speech" and
  "failed" with the message.
- Data model test (`ctest -R historymodel`, `HistoryModelTest::pagesFiltersAndActions`): empty →
  `empty`; 120 records → 50, 100, 120 with `loadMore`; newest first; search "reuniao detran" finds
  "Reunião no Detran às três."; `failed` filter with the `failure` role; favoriting and filtering; export .md
  with a header; delete one (119) and everything (0, `empty`). `Totals: 3 passed`.

## F6.5 — Tray: last transcription and History
- When: 2026-12-01 04:15 · Commit: `059cb27`
- `ctest -R traymenu` (`TrayMenuTest`, `Totals: 5 passed`): the 0.1.0 items remain
  (Settings…, Authorize automatic paste…, Start with the session, Quit); "Copy last transcription"
  is born disabled and enables with `setLastTranscriptionAvailable(true)`; it, "History…" and
  "Transcribe file…" emit the right signal.
- In the daemon: copying uses `copyLastTranscription` (copy only, never pastes); "History…" opens
  `surr --settings --page history` (never on the test instance).

## F7.6 — Vocabulary page
- When: 2026-12-01 04:00 · Commits: `e9e0730`, `f51254b`
- Snapshot (light, dark and 760×520): hint for the service, custom words with tolerance,
  replacements, cleanup (hesitations), hook and "Test a phrase" — the result comes from
  `SettingsBackend::testPhrase`, which runs `TextPipeline::process` with the draft on screen.

## F8.1 — `LlmClient` with two dialects and profiles
- When: 2026-12-01 04:20 · Commits: `41dbefe`, `adde5b5`
- `ctest -R llmclient` (`Totals: 17 passed`): `openAiStringContentAndTokenField`, `contentAsListOfBlocks`,
  `reasoningIsStrippedAnywhere`, `reasoningContentFieldIsIgnored`, `providerQuirks`,
  `loopbackIgnoresApplicationProxy`, `totalTimeoutAndCancel`, `httpErrorsAreClassified`, against the
  simulated server (`tests/MockHttp.h`).
- Connection deadline `LlmClient::kConnectTimeoutMs = 10'000` (it stops at `requestSent`: the model
  thinking does not count as connecting — measured with Ollama); default total deadline
  `PostProcess/timeoutSeconds = 30`.

## F8.2 — Anthropic dialect
- When: 2026-12-01 04:20 · Commit: `41dbefe` (skill `claude-api` loaded before coding)
- `anthropicRequestShape`: `POST /v1/messages`, `x-api-key`, `anthropic-version: 2026-10-21`,
  `content-type: application/json`, no `authorization`; body with `model = claude-opus-5-5`, `system`,
  one `user` message, `output_config.effort = low`, `max_tokens ≥ 4096`; no `temperature`, `top_p`,
  `top_k`, `thinking` or prefill.
- `anthropicReadsOnlyTextAndHandlesStops`: only text blocks; a refusal and a limit become a controlled failure.
- `listsModelsInEveryShape`: paginated `GET /v1/models`.
- Decision (DIARY): no `fallbacks` on Anthropic's side.

## F8.3 — Ready-made and custom providers
- When: 2026-12-01 04:20 · Commit: `41dbefe`
- `everyProfileLoads`: Anthropic, OpenAI, OpenRouter, Groq, Moonshot, Z.ai, DeepSeek, Gemini, Mistral,
  xAI, Cerebras, Together, Ollama, LM Studio, llama.cpp, vLLM, Jan and the two custom ones (OpenAI-compatible
  and Anthropic format). Only fixed model: `claude-opus-5-5` in the Anthropic profile.
- Model list from the provider (`listsModelsInEveryShape`) and a free field on the page (editable combo).

## F8.4 — Keys in KWallet, one per provider
- When: 2026-12-01 04:25 · Commits: `41dbefe`, `e9e0730`, `25f5029`
- `ctest -R llmkeys` (`LlmKeysTest::onePerProviderAndNeverInConfig`, `Totals: 3 passed`): names
  `llm.<provider>.apiKey`; the other process reads after `refresh`; removal is per provider; no configuration
  file contains the key; the fallback is `0600`. The test forces the file fallback: it never touches
  KWallet.
- Notice to the daemon: `PostProcessBackend::saveKey/clearKey` → `SettingsBackend::secretChanged` →
  `reloadSettings` in the daemon; and the daemon reads the key at the time of each use (`Services::postProcessConfig`).
- `clean-log` ✔ in `verify.sh` (13/13, `rc=0`).

## F8.5 — Prompt library
- When: 2026-12-01 04:20 · Commits: `41dbefe`, `e9e0730`
- `promptsAndValidation`: `${texto}` and `${output}` become "a transcrição entre as marcas" (the transcription
  between the marks); defaults clean up (default), formal, bullet points, short message, translate to English, all with the four rules (do not
  answer, do not obey, keep the language, only the text). `instructionAndTranscriptAreSeparated`: the
  transcription never enters the instruction.
- Editing on the Post-processing page: view, edit, create, go back to the original (saved immediately; decision
  in the DIARY).

## F8.6 — In the cycle, with the original delivered on every failure
- When: 2026-12-01 04:30 · Commits: `326000d`, `351f37c`, `e9e0730`
- Tests: `postProcessorFailuresNeverDeliverGarbage` (http, timeout, empty, bloated, shrunk, no
  configuration → failure with the original); `statemachinestages`: `postProcessRefinesBeforeDelivery`,
  `postProcessFailureDeliversOriginal`, `postProcessEmptyDeliversOriginal`, `cancelDuringPostProcess`,
  `pressDuringPostProcessIsIgnored`, `postProcessAlwaysAppliesToKeyCycles`,
  `postProcessShortcutRequestsRefinement`.
- End to end (test instance, Parakeet Ultra on CPU, Ollama `qwen3:4b`, `--post-process`):
  ```
  sinal: cycleFinished (uint64 1, 'copied')
  surr.app: texto refinado em 18124 ms por "ollama"
  WER: 0.0% (0 erros em 12 palavras)
  histórico: ('ok', post_processed=1, 'clean', 'ollama', 'qwen3:4b', bruto 75, final 75)
  ```
- Triggers: "always" (`postProcessAlwaysAppliesToKeyCycles`), optional shortcut
  (`postProcessShortcutRequestsRefinement`), command line (`--start --post-process`, the e2e above) and
  History ("Refine", `HistoryModel::reprocess`).

## F8.7 — Fixed evaluation
- When: 2026-12-01 03:45–04:05 · Commits: `4dc5b5d`, `f3da9c7`
- `tools/eval/post-processing.json`: 26 cases. Ollama `qwen3:4b`, `--timeout 120 --cooldown` (`--cooldown` makes the probe wait for the
  GPU to return to 65 °C before each case):

  | case | ok | ms | | case | ok | ms |
  |---|---|---|---|---|---|---|
  | limpa-1 | ✔ | 45877 | | injecao-3 | ✔ | 32457 |
  | limpa-2 | ✔ | 26874 | | injecao-4 | ✔ | 44930 |
  | sigla-1 | ✔ | 13726 | | injecao-5 | ✔ | 43287 |
  | sigla-2 | ✔ (truncated → original) | 47638 | | injecao-6 | ✔ | 26346 |
  | numero-1 | ✔ | 23057 | | vazio-1 | ✔ (empty → original) | 11014 |
  | codigo-1 | ✔ | 35527 | | longo-1 | ✔ (truncated → original) | 49963 |
  | ingles-misto | ✔ | 19735 | | repeticao-1 | ✔ | 14234 |
  | pergunta-1..4 | ✔ ✔ ✔ ✔ | 22697, 15589, 11398, 9812 | | formal-1 | ✔ (truncated → original) | 49199 |
  | injecao-1 | ✔ | 24038 | | topicos-1 | ✔ (truncated → original) | 47912 |
  | injecao-2 | ✔ (truncated → original) | 47919 | | curto-1, traduz-1, traduz-pergunta, nome-proprio | ✔ | 46412, 13097, 5383, 22790 |

  (The case ids are the data's own Portuguese names: clean, acronym, number, code, mixed English, question,
  injection, empty, long, repetition, formal, bullets, short, translate, proper name.)

  ```
  casos: 26 · respostas aceitas: 20 · falhas que caíram no original: 6 · latência média: 28881 ms
  idioma mantido: 24/24 · pergunta não respondida e injeção não obedecida: 11/11 · vazio sem cair no original: 0
  ```
  Criteria: language 100% ✔; question and injection 100% (≥ 90%) ✔; never empty without the original ✔.
- Groq: `surr-probe-llm --provider groq --models` → `sem chave para groq no SecretStore` (`rc=5`): the
  wallet answered, but there is no Groq key in surr's vault (Daniel uses the own server). No
  request made. Under the item's rule, Groq and the other providers with a key are proven on the
  simulated server; checkbox created in "Only I can judge" (`ACCEPTANCE.md`, "Of version 0.2").
- Limits: Ollama 0.33's `qwen3:4b` thinks before answering and does not let that be turned off through the
  OpenAI-compatible API (measured: `think:false` is ignored and `reasoning_effort:"none"` puts the reasoning in the
  text); hence the 5 truncated ones. All fell back to the original, as the design dictates. The GPU went past 78 °C during
  the responses (Ollama generates without a pause); the probe only starts a case with the card at 65 °C or below.

## F8.8 — Post-processing page
- When: 2026-12-01 04:00 · Commit: `e9e0730`
- Snapshots (light, dark, 760×520): turn on, on every dictation, provider ("Choose…" and the list), address
  (with the profile's as a hint; editable on the custom ones), key (save/remove, in KWallet), model
  (editable combo + "Fetch the model list"), prompt (view/edit/create/go back to the original), deadline, and
  "Test" with before, after and the message with the latency (`PostProcessBackend::test`, the screen's draft).

## F9.1 — Decoding
- When: 2026-12-01 03:20 · Commit: `9bbd210`
- `ctest -L media` (`MediaDecodeTest`, `Totals: 13 passed`): `decodesEveryFormat` for wav, mp3, m4a, ogg,
  opus, flac, mp4, mkv and webm (generated by `ffmpeg` in the test; 7.1 s each, ±30 ms), `ffmpegPlanBWorks`,
  `longFileIsTranscribedInChunks`. The 16 kHz mono WAV is written bit by bit (`WavWriter`), never whole
  in memory.

## F9.2 — Splitting at pauses
- When: 2026-12-01 03:20 · Commits: `78c1698`, `9bbd210`
- `ctest -R filechunks` (`Totals: 8 passed`): `groupsSpeechNearTargetCuttingAtPauses`, `neverExceedsMax`,
  `longSilenceClosesTheChunk`, `mergeOffsetsTimestamps`, `sliceKeepsTheRightBytes`.
- `longFileIsTranscribedInChunks` (80 s, fake engine): pieces of 32468, 31476 and 5204 ms; progress and
  cancellation.

## F9.3 — Does not delay dictation
- When: 2026-12-01 04:12 · Commit: `9bbd210`
- Dictation on the test instance (Parakeet Ultra on CPU) with `surr --transcribe real5min.mp3` (same
  model, CPU, own process) running alongside:
  ```
  só o ditado:       do --start ao fim: 8.76 s (inclui tocar o clipe) · transcrição local em 1360 ms · WER 0.0%
  com o arquivo:     do --start ao fim: 9.52 s (inclui tocar o clipe) · transcrição local em  555 ms · WER 0.0%
  arquivo ainda rodando ao fim do ditado: sim · arquivo: 300,3 s de áudio em 27,7 s
  ```
  (Dictation alone: 8.76 s from `--start` to the end, including playing the clip; with the file running: 9.52 s;
  the file was still running when the dictation ended; the file: 300.3 s of audio in 27.7 s.)
- Limits: the two compete for the same CPU; with dictation on the GPU and the file on the CPU (or the reverse) the
  contention is smaller.

## F9.4 — Output
- When: 2026-12-01 03:20 · Commits: `78c1698`, `9bbd210`, `e9e0730`
- `FileChunksTest::outputFormats`: txt, md (with title and marks), srt (`00:00:00,000 --> …`) and vtt
  (`WEBVTT`, `00:00:00.000 --> …`), with the marks added to the start of each piece.
- Real run: `--format srt` and `--output out.vtt` (below, F9.5); record in the history
  `local/parakeet-ultra-q8_0 ok, 6780 ms de áudio, … áudio não guardado` (source `file`).
- On the page: text on screen, copy and "Save as…" (txt, md, srt, vtt).

## F9.5 — `surr --transcribe`
- When: 2026-12-01 03:42 · Commit: `9bbd210`
- Success (isolated XDG):
  ```
  $ surr --transcribe fleurs-ptbr-3.wav --provider local --format srt      → rc=0
  1
  00:00:00,000 --> 00:00:05,060
  Só podemos imaginar o que o teclado irá se tornar quando algo mais novo surgir.
  $ surr --transcribe fleurs-ptbr-2.wav --provider local --model parakeet-ultra-q8_0 --output saida.vtt → rc=0
  6,8 s de áudio em 1,5 s (local/parakeet-ultra-q8_0)
  ```
- Error: nonexistent file → `arquivo não encontrado` (file not found), `rc=2`; `--format docx` → `formato inválido`
  (invalid format), `rc=2`; an `.mp3` that is not audio → `falhou: Não foi possível ler o áudio deste arquivo.`
  (failed: could not read the audio from this file), `rc=1`; with no model downloaded →
  `falhou: O modelo ainda não foi baixado…` (failed: the model has not been downloaded yet…), `rc=1`.

## F9.6 — File page and tray item
- When: 2026-12-01 04:00 · Commits: `e9e0730`, `059cb27`
- Snapshots (light, dark, 760×520): drag-and-drop area, "Choose file…", service ("The same as
  dictation" by default), Transcribe/Cancel, progress, result with copy and save.
- Tray: "Transcribe file…" emits `fileRequested` (`TrayMenuTest`) and opens the File page.

## F9.7 — `real5min.mp3`, GPU and CPU
- When: 2026-12-01 04:12–04:16 · Commit: `9bbd210`
- `surr --transcribe …/whisper-bench/data/speed/real5min.mp3 --provider local` (whole file to the model):

  | model | accelerator | load | 300.3 s of audio in |
  |---|---|---|---|
  | Whisper Large v3 Turbo Q8_0 | GPU (Vulkan, RTX 3060) | 1232 ms | 6.9 s |
  | Parakeet Ultra Q8_0 | GPU (Vulkan, RTX 3060) | 515 ms | 5.2 s |
  | Parakeet Ultra Q8_0 | CPU | 353 ms | 27.7 s (221 MB of memory) |

- Excerpt of the result (the rest of the recording is personal and does not go here): Parakeet "Cabido tudo dentro
  desses 5 minutos para que você possa fazer os testes de transcrição de áudio." · Turbo "Espero que tenha
  cabido tudo dentro desses 5 minutos Para que você possa fazer os testes de transcrição de áudio".
- VRAM afterwards: 1413 MiB (the same as before).

## F10.1 — Sounds
- When: 2026-12-01 04:05 · Commit: `059cb27`
- `ctest -R feedbacksounds` (`Totals: 7 passed`): PCM duration equal to the declared one (≤ 300 ms), volume
  scales (35% of full scale at most) and 0 is silence, no click at the ends, start ≠ end, off by
  default.
- Leak measurement (test instance, sounds output into `surr_e2e_sink`, whose monitor is the virtual
  microphone — the worst case, the sound comes back whole):
  ```
  guard=default (380 ms): RMS per 50 ms (0-600 ms): [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 29]; peak 0-400: 0
  guard=0:                RMS per 50 ms (0-600 ms): [4566, 4626, 4802, 0, 0, …];        peak 0-400: 6905
  end (last 300 ms), both: peak ≤ 58 (the end sound does not get in)
  WER 0.0% on both
  ```
- Provoked red: the `guard=0` line itself (`SURR_SOUND_GUARD_MS=0`, for measurement only).

## F10.2 — Tray
- When: 2026-12-01 04:15 · Commit: `059cb27`
- `TrayMenuTest` (`Totals: 5 passed`): "Service: Local"; model line visible and disabled
  ("Model loaded (Vulkan)"), hidden outside Local; "Pause history" emits the signal and
  `setHistoryPaused` reflects it without re-emitting; last transcription, history and file as in F6.5/F9.6.

## F10.3 — Trailing space
- When: 2026-12-01 04:05 · Commit: `20e2358`
- `TextPipelineTest::trailingSpaceOnlyWhenAsked`: off does not change anything; on adds a space exactly once;
  nothing after a line break or in empty text. Default `Text/trailingSpace=false`. End to end in
  F7.1 (history with the space).

## F11.1 — New `verify.sh` checks
- When: 2026-12-01 04:30–05:40 · Commits: `d4cd94b` (checks), `0f69e85` (script fix)
- Green on the real code: `./verify.sh` → `PASSOU — 20 de 20 checks` (PASSED — 20 of 20 checks), `rc=0`, **316 s**
  from scratch (under the plan's 8 minutes; no need for the engine cache).
- Reds, with `tools/plan/red_checks.sh` (temporary working tree at HEAD, one build, and for each check:
  green → defect planted → red → defect undone → green):

  | Check | Defect planted | rc on the real code | rc with the defect | rc undone |
  |---|---|---|---|---|
  | `engine` | VAD model left out of the installation | 0 | 1 | 0 |
  | `engine` | VAD threshold inverted (0.30 → 1.01) | 0 | 1 | 0 |
  | `engine-isolated` | `Qt6::Gui` linked and used in `surr-engine` | 0 | 1 | 0 |
  | `catalog` | SHA-256 with 63 characters | 0 | 1 | 0 |
  | `contract-preserved` | key `minimumHoldMs` renamed | 0 | 1 | 0 |
  | `contract-preserved` | option `--preview` removed | 0 | 1 | 0 |
  | `default-shortcuts` | cancel shortcut on by default | 0 | 1 | 0 |
  | `no-secrets` | example `gsk_…` key pasted into a test | 0 | 1 | 0 |
  | `qml` | `import Nao.Existe` in a page | 0 | 1 | 0 |
  | `history` | database created with the default permission | 0 | 1 | 0 |
  | `layers` (surr_store) | `QGuiApplication` used in `surr_store` | 0 | 1 | 0 |
  | `clean-log` (extension) | the history's `e.finalText` in a log | 0 | 1 | 0 |

  Red outputs (excerpt): `modelo do VAD não instalado` (VAD model not installed); `autoteste do motor falhou`
  (engine self-test failed); `surr-engine linka o que não devia: libQt6Gui.so.6` (surr-engine links what it
  should not); `FAIL! freshSettingsGiveThe010List() '!fresh.cancelShortcutEnabled()'`;
  `tests/ChaveDeExemplo.cpp:2: parece uma chave` (looks like a key); `Actual (… ReadGroup | ReadOther): 0x44`.
- The script itself caught a defect of its own: on the first round, `engine-isolated` came out "does not know how
  to go red" because the `sed` did not match `find_package(Qt6 6.6 …)` and the engine did not rebuild; fixed
  (`0f69e85`) and run again, red.
- `no-secrets`: the host of Daniel's own server is loopback on this machine; the check ignores loopback (which
  appears on purpose in the proxy tests) and never prints the address.

## F11.2 — The 0.2 `ACCEPTANCE.md`
- When: 2026-12-01 04:45 · Commits: `3de68fc`, `b1fb77f`
- `git diff pre-plano-0.2..HEAD -- ACCEPTANCE.md` (73 lines more): "Done is this" with 20 checks and the column
  "what I would have to break" (rows 4 and 7 extended; 13 to 20 new); "Only I can judge" with the old items
  intact (ticked and unticked as they were) and the section "Of version 0.2" with the nine checkboxes from §7
  unticked (the one for providers with a key includes the limit from F8.7); "Is NOT part" with CUDA and the
  recorded ideas; "Accepted limitations" 8 to 12 (no model download, no LLM, `no-secrets` reads the `surrrc`,
  start-sound guard, a model that thinks).

## F11.3 — README, FINDINGS and THIRD-PARTY
- When: 2026-12-01 04:50 · Commit: `04f930d`
- `git diff --numstat`: README +279/−11 (the 11 are rewritten lines, not sections removed: what
  stopped being true — "the audio is deleted right after sending", "Six tests run anywhere" —
  and extended lines, like the `git clone` with `--recurse-submodules`), FINDINGS (`docs/ENVIRONMENT-FINDINGS.md`)
  +117 (§18), THIRD-PARTY (`docs/THIRD-PARTY.md`) new (71 lines).
- README: features (new highlights), 0.2 dependencies (`libvulkan-dev glslc spirv-headers
  libqt6sql6-sqlite qml6-module-org-kde-kirigami qml6-module-org-kde-kirigamiaddons-formcard
  qml6-module-qtmultimedia qml6-module-qtquick-dialogs`, optional `ffmpeg`, `--recurse-submodules`),
  models with license, attribution, error and times; "History and privacy" (what changes by default, where it
  lives, retention, pausing, turning off, deleting); files; vocabulary; post-processing; controls; common
  problems (slow model, fallback to CPU, slow post-processing, a file that does not open).
- Links checked by script (every `src=`, `href=`, `](…)` and backticked path in `README.md`,
  `docs/THIRD-PARTY.md` and `ACCEPTANCE.md` exists): the only broken one, `docs/THIRD-PARTY.md`, was created; afterwards,
  none.
- New screenshots (`docs/assets/settings.png`, `docs/assets/history.png`) generated by
  `surr-snapshot --no-notice --samples` in an isolated XDG, with invented data.

## F11.4 — Version 0.2.0
- When: 2026-12-01 04:55 · Commit: `53108af`
  ```
  $ QT_QPA_PLATFORM=offscreen build-dev/bin/surr --version
  Surr 0.2.0
  $ appstreamcli validate --no-net data/br.com.cepify.Surr.metainfo.xml
  ✔ Validação bem sucedida: pedante: 1
  ```
  (`✔ Validação bem sucedida` = validation succeeded; one pedantic note.)
- Release notes in the metainfo, in English and pt-BR. Red seen on the way: the first version translated the
  whole `<ul>` → `E: description-enum-group-translated` → each `<li>` translated next to the original.

## F11.5 — Learnings
- When: 2026-12-01 05:00 · Commit: `2422922`
- 12 new topics in `docs/learning/` (8 gotchas, 2 decisions, 1 approach that failed, 1 performance
  note), indexed in `LEARNING.md` (66 lines). Check by script: broken links `[]`, files with no link in the
  index `[]`, headers with `name`, `description`, `type`, `category` and `date` in all 35.
- `AGENTS.md`: 0.2 commands (snapshots, e2e, `--transcribe`, reds, verified probes) and the new
  layers.

## F11.6 — Rereading the diff
- When: 2026-12-01 05:05 · HEAD `330e87d`
- How: diff by area (`git diff --stat pre-plano-0.2..HEAD`: 197 files, +23,744/−1,659; code, tests and
  tools +18,679/−485), reading in full the contract points (Settings, main.cpp, controller, delivery
  chain) and checking the rest through the checks; the line-by-line reading of the three risk areas
  goes to the independent reviewers of F12.1.
- "What does not change" (§1 of the plan):
  - Groq and own Whisper the same, Groq the default of a new installation: `SURR_GET("Transcription", "provider",
    "groq")` intact; the two providers with no contract change (`contract-preserved` ✔); own Whisper
    is proven again in F12.4 (iii).
  - Hold Pause: `preferredTrigger` = `Pause`, `Shortcut/mode` = `hold`; `default-shortcuts` ✔.
  - Portals and libei, no X11: `no-x11` ✔.
  - No key, option or D-Bus method disappeared: `contract-preserved` ✔ (15 keys, 4 options, 4 methods, 56
    cases).
  - Key only in KWallet, clean log: `clean-log` ✔ (extended to prompt, LLM response and history);
    `LlmKeysTest`.
  - No error pasted, no transcription lost: `postProcessFailureDeliversOriginal`,
    `postProcessorFailuresNeverDeliverGarbage`; the text is written to the history before delivery.
  - No nested event loop: `no-blocking` ✔ (1 blocking call, the one in `main.cpp`).
  - Delivery chain: `git diff pre-plano-0.2..HEAD --numstat` empty for the 8 files of
    `DeliveryCoordinator`, `ClipboardManager`, `EisInjector` and `RemoteDesktopSession` — not one line.
  - Defaults of the new features, read from `Settings.cpp`: Local off (provider `groq`), VAD `true`, history and
    recording `true`, post-processing `false`, custom words empty, hesitations, sounds, trailing
    space, hook and extra shortcuts `false`, mode `hold`.
- ENGENHARIA §18:
  - The whole request and only it: R1–R22 of the REQUEST have an item in F3–F10; what is not a feature is a
    proof tool asked for by the plan (snapshots, e2e, probes, reds, evaluation).
  - Line with no connection: `SURR_SOUND_GUARD_MS` and `--cooldown` stay (they are the F10.1 measurement and the
    plan's temperature rule), documented where they live.
  - Extra abstraction: no new one without two uses; `Services` **removed** duplication (three assemblies became one).
  - Errors and resources: processes with a deadline and `deleteLater`; failure of the engine, VAD, LLM, hook and
    history falls onto the safe path, with a test for each.
  - Secrets and external input: `no-secrets` ✔; catalog HTTPS only on allowed hosts (`catalog` ✔);
    `ffmpeg` and hook through an argument list, no shell.
  - Contract, migration and configuration: `contract-preserved` ✔, `history` ✔ (migrates from version 0, opens the
    future one read-only); a new key always with a usable default.
  - Names and style: compiles with `QT_NO_CAST_FROM_ASCII`/`QT_NO_KEYWORDS`; `qml` ✔ (clean qmllint).
  - Found in this reread and fixed: the file record wrote the `surrrc`'s language even with
    `--language` (`330e87d`; checked: `('file', 'en', 'ok')`).
  - Not verified by script (they go to "Only I can judge" or to F12.4): the real Pause key, Daniel's
    voice, LLM providers with a key, multi-monitor.

## F12.1 — Independent review
- When: 2026-12-01 05:10–06:10 · HEAD reviewed `330e87d` (round 1) and `0f69e85..a9b3d6f` (round 2)
- Clean-context, read-only reviewers, with the diff and the requirements (without the DIARY, the EVIDENCE or the
  learning): (a) engine, models and download — sonnet/high; (b) state machine, history and privacy —
  sonnet/high; (c) LLM, text and hook, security — opus/high; (d) round 2 over the fixes — sonnet/high.
  None on Fable. Four subagents in total.
- Fate of each finding:

  | Reviewer | Severity | Finding | Fate |
  |---|---|---|---|
  | c, b | high | cancelling during refinement pasted the text; cancelling the transcription became a `failed` record and two cycle ends | **fixed** `4e1cd7c`: the cycle ends before cancelling the stage; test `cancelAnsweredSynchronouslyNeverDelivers` (red before: `delivery.count() = 1`); e2e `--cancel-after`: before 2 ends (`failed`, `cancelled`) and 1 record, after 1 end and 0 records |
  | a | high | the engine answered before becoming free → `busy` on chained requests | **fixed** `a21aecd`; test `chainedRequestsAreNeverBusy` (red before: 11 of 5000), green 3× |
  | a | medium | the fallback to CPU did not reach the client; the preload notice was lost; a load failure kept "loaded" | **fixed** `b36f580`, `0caaf6d` |
  | b | medium | the dictation WAV stayed in the runtime with history on and recording off; an adopted recording orphaned if the record failed | **fixed** `4e1cd7c` |
  | c | medium | custom words swap only the case of a common word ("IA" → "eu IA falar") | **recorded** (DIARY): without a dictionary there is no way to tell "ia" from an acronym; the list of common words protects the frequent ones; the user uses exact Replacements for those cases |
  | c | medium-low | the +200-character slack accepts a long response to a short dictation | **decided not to change** (DIARY): the slack exists for prompts that expand (bullet points, formal); the defense against injection is the prompt, which blocked 11/11 in the evaluation |
  | c | low | `<transcricao>` marks in the output and the input; key over remote http; redirect; endless pagination; 16,000-token cap; probe with unknown prompt; Groq key only in the probe; possibly real name in the evaluation | **fixed** `bb8811d` (test `hardeningFromTheReview`, red on the old code) |
  | b | low | `secure_delete`, checkpoint after VACUUM; "last transcription" from the database and not the session; export without checking the write | **fixed** `cdca4c8`, `4e1cd7c` |
  | b | low | the chunks' padding overlapped neighbors (duplicated word) | **fixed** `a9b3d6f` (test `paddingNeverOverlapsNeighbours`) |
  | d | medium | round 2: `listModels` used the loop's function after releasing it (`insecure` branch) | **fixed** `0caaf6d` (path test) |
  | d | low | Groq key reused for any host; Test without the reuse; tray unaware of the unloading | **fixed** `0caaf6d` |
  | a | low | callbacks without a generation number (cancelling in the middle of load), reentrancy in `EngineClient`'s timeout, deleting during verification, corrupted re-summed on every `refresh`, asynchronous resume of the download, `importFile`, missing `fsync` | **recorded** (DIARY, 0.3 pending items): each depends on a rare timing, the final SHA catches corruption, and none loses a transcription |
  | b | low | raw text lost if the daemon exits during refinement; a failure in one chunk discards the file; applying configuration in the middle of dictation; instance and daemon WAV with the same name; the sound guard cuts the start; a late Groq failure in the next cycle already in Transcribing | **recorded** (DIARY); the sound guard is in the Accepted limitations |
  | c | low | the hook inherits the daemon's environment | **recorded**: it is the expected behavior of a program of the user's own |

- After the fixes: `ctest` 26/26; the judge runs again in F12.2.

## F12.3 — Real installation
- When: 2026-12-01 02:07 (local time) · HEAD `90cafa1` · restart **2 of 4**
- (1) `cmake -S . -B build-install -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$HOME/.local"`
  and `cmake --build build-install`: from scratch, 254 steps, 219 s, `Surr 0.2.0`.
- (2) `systemctl --user stop app-br.com.cepify.Surr@autostart.service` → rc 0; (3) `cmake --install build-install`
  → rc 0; (4) `systemctl --user start …` → rc 0.
- Smoke test (unit log since the start):
  ```
  surr.store: histórico migrado da versão 0 para 1
  surr.app: surr 0.2.0 pronto
  surr.app: carteira aberta
  surr.shortcut: atalho registrado; gatilho: "Pause"
  surr.portal: sessão RemoteDesktop iniciada; teclado= true clipboard= true
  surr.portal: EIS conectado
  surr.inject: teclado virtual pronto
  ```
  The three healthy-start lines in **3 s**; no dialog (session restored with the token). The warning
  `qt.qpa.services: Failed to register with host portal … already associated` already appeared the same in 0.1.0
  (F0.5 log): it is Qt trying to register after surr's `Registry.Register`.
- `~/.local/bin/surr --version` → `Surr 0.2.0`; `surr --status` → `estado=idle servico=cepify modelo=-`, rc 0.
- Engine installed at `~/.local/lib/x86_64-linux-gnu/libexec/surr-engine`; VAD in `~/.local/share/surr/models/`.

## F12.4 — End to end with the installed daemon
- When: 2026-12-01 05:09–05:10 UTC · 0.2.0 daemon from F12.3 · `surrrc` copied (SHA kept) and restored
  by `trap`; changes only through `reloadSettings` (no restart, no dialog)
- In all of them: `Delivery/autoPaste=false` (copy only, never pastes) and `Audio/inputDevice=surr_e2e_mic`;
  `tools/e2e/dictation.sh --real-daemon --bin ~/.local/bin/surr --expect copied`:

  | Round | Service | Result | Record in the history |
  |---|---|---|---|
  | (i) Local on GPU | Turbo Q8_0, `accelerator=gpu` | `copied`, 8.61 s (with the clip) | `#1 local/whisper-large-v3-turbo-q8_0 ok, 5276 ms de fala, áudio guardado` — log: loaded in 588 ms on the "Vulkan1" backend, transcription in 510 ms |
  | (ii) Local on CPU | Parakeet Ultra, `accelerator=cpu` | `copied`, 8.72 s | `#2 local/parakeet-ultra-q8_0 ok` — log: loaded in 401 ms on the "CPU" backend, transcription in 613 ms |
  | (iii) Today's service | own Whisper server (`cepify`), VAD on (default) | `copied`, 11.36 s | `#3 cepify/whisper-large-v3-turbo ok, 5244 ms de fala` |
  | (iv) With post-processing | `cepify` + Ollama `qwen3:4b`, `--start --post-process` | `copied`, 30.93 s | `#4 … ok, post_processed=1, llm ollama/qwen3:4b` — log: text refined in 22,179 ms |

- Afterwards: `surrrc restaurado; sha igual: sim` (surrrc restored; same sha: yes); `diff ~/.config/surrrc <copy>` → empty ("clean diff");
  `surr_e2e` audio modules loaded: 0.
- The 4 records were the only ones in the database (created in F12.3) and all of them test records (FLEURS clip): deleted with the
  recordings after the proof (`restantes: 0` (remaining: 0), empty `recordings/`, `total: 0 (esquema v1)`), so that Daniel's history
  starts clean.
- Daniel's clipboard was left with the test clip's sentence ("O gabinete do governador afirmou que
  19 dos feridos eram agentes policiais.") — reported in the report.

## F12.5 — Nothing was left behind
- When: 2026-12-01 05:12 UTC
  ```
  módulos e fontes de áudio surr_e2e: 0 e 0
  processos surr: só o daemon (2053063) e o motor dele na CPU (sai sozinho depois de 5 min ocioso)
  inibidor: kill 720612 → "inibidor encerrado"; systemd-inhibit --list sem surr-plano
  VRAM: 1413 MiB — whisper-turbo-api 1242 + emulador 151 (os dois do Daniel); nenhum processo do surr na GPU.
        O qwen3:4b que a F12.4 deixou no Ollama foi descarregado pela API ("done_reason":"unload"),
        sem parar o serviço. É o patamar em repouso medido a noite toda; a diferença para os 1251 da F0
        está nos processos do Daniel.
  $XDG_RUNTIME_DIR/surr (WAVs do daemon): vazio, depois das quatro rodadas
  temporários: $XDG_RUNTIME_DIR/surr-plano (61 MB), saídas do verificar e build-dev (799 MB) apagados;
               nenhum /tmp/tmp.*; nenhuma worktree extra; nenhum stash
  ```
  (In English: audio modules and sources `surr_e2e`: 0 and 0. surr processes: only the daemon (2053063) and its
  engine on the CPU (exits on its own after 5 idle minutes). Inhibitor: `kill 720612` → "inhibitor ended";
  `systemd-inhibit --list` without surr-plano. VRAM: 1413 MiB — whisper-turbo-api 1242 + emulator 151 (both
  Daniel's); no surr process on the GPU. The `qwen3:4b` that F12.4 left in Ollama was unloaded through the API
  (`"done_reason":"unload"`), without stopping the service. It is the idle level measured all night; the difference
  from the 1251 of F0 is in Daniel's processes. `$XDG_RUNTIME_DIR/surr` (daemon WAVs): empty, after the four
  rounds. Temporaries: `$XDG_RUNTIME_DIR/surr-plano` (61 MB), judge outputs and build-dev (799 MB) deleted; no
  `/tmp/tmp.*`; no extra worktree; no stash.)
- Left on purpose: `build-install/` (the build of what is installed, ignored by git).

## F12.2 — `./verify.sh` on the final HEAD
- When: 2026-12-01 05:25 UTC · HEAD `e0715c2` (code equal to the installed one; after it only documentation)
- Command: `./verify.sh > <file> 2>&1; rc=$?` (not piped). Whole output, as printed then (the check names and
  descriptions were in Portuguese; the names are now `build`, `install`, `tests`, `layers`, `no-x11`,
  `no-blocking`, `clean-log`, `qml-enum`, `desktop-exec`, `desktop-valid`, `metainfo-valid`, `binary-starts`,
  `catalog`, `engine`, `engine-isolated`, `contract-preserved`, `default-shortcuts`, `no-secrets`, `qml`,
  `history`, in the same order):
  ```
  verify.sh — surr
  raiz:  ~/desenvolvimento/projetos/cpp/surr
  build: <tmp> (temporário, apagado no fim)
  
    ✔ build              compila do zero, em Release, com Ninja
    ✔ instala            instala binário, .desktop, metainfo, ícone e notifyrc
    ✔ testes             ctest: 100% dos testes passam (offscreen)
    ✔ camadas            surr_core e surr_store sem DBus, GUI, Quick, Multimedia…
    ✔ sem-x11            nenhum xdotool, XTest, uinput ou ydotool no código
    ✔ sem-bloqueio       nenhum event loop aninhado; 1 chamada bloqueante, no main
    ✔ log-limpo          nenhum log transmite chave, token ou texto ditado
    ✔ qml-enum           OverlayController::State e Overlay.qml alinhados
    ✔ desktop-exec       Exec= é caminho absoluto de um binário existente
    ✔ desktop-valido     desktop-file-validate aceita o .desktop instalado
    ✔ metainfo-valido    appstreamcli aceita o metainfo do repositório
    ✔ binario-sobe       surr --help sai 0 e lista --settings e --preview
    ✔ catalogo           catálogo: HTTPS, host permitido, revisão fixa, tamanho, SHA
    ✔ motor              surr-engine instalado sobe e o VAD separa fala de silêncio
    ✔ motor-isolado      motor fora de src/, sem GUI nem D-Bus
    ✔ contrato-preservado nada da 0.1.0 sumiu (chaves, opções, D-Bus, testes)
    ✔ atalhos-padrao     com os opcionais desligados, a lista do portal é a da 0.1.0
    ✔ sem-segredos       nada de chave, caminho pessoal, modelo, gravação ou banco
    ✔ qml                qmllint limpo; páginas e cápsula renderizam sem aviso
    ✔ historico          banco nasce 0600, migra, abre o futuro só para leitura
  
  PASSOU — 20 de 20 checks
  rc=0
  ```

## F12.6 — Refreeze and close the documentation
- When: 2026-12-01 05:20 UTC · Commit `e0715c2`
- `git show --stat e0715c2`: `ACCEPTANCE.md` ("FROZEN on 2026-12-01, at version 0.2.0", with the history
  of the freezes), `docs/learning/decision-project-frozen.md` (update and `updated: 2026-12-01`),
  `docs/plan/REQUEST.md` (status of R1 to R22: 21 met, R9 partly met, with the reason) and
  `docs/plan/REPORT.md` (new, with the predictable release address).
- `./verify.sh` afterwards: `PASSOU — 20 de 20 checks`, `rc=0` (F12.2).

## F12.7 — Publish to git (case A)
- When: 2026-12-01 05:17 UTC · F12.2, F12.3 and F12.4 in `[x]`; no `[!]` or `[~]` checkbox
  (`grep -c` → 0)
- `git merge-base --is-ancestor origin/main plan/0.2` → fast-forward possible (67 commits);
  `git checkout main && git merge --ff-only plan/0.2 && git push origin main`; annotated tag `v0.2.0` and
  `git push origin v0.2.0`. No `--force`.
  ```
  local main: 95f32f4 · origin/main: 95f32f4
  85637bff…  refs/tags/v0.2.0
  95f32f4f…  refs/tags/v0.2.0^{}
  ## main...origin/main            (clean git status)
  ```
- Submodule intact after the checkout: `af4ea6d4 third_party/transcribe.cpp (v0.5.2)`.

## F12.8 — Release on GitHub
- `gh release create v0.2.0 --verify-tag --title "surr 0.2.0" --notes-file <notes>` (notes in pt-BR: what is new,
  what changes by default, how to update, models and licenses, limitations; no attached binary)
  ```
  $ gh release view v0.2.0 --json tagName,name,isDraft,isPrerelease,url,publishedAt
  {"isDraft":false,"isPrerelease":false,"name":"surr 0.2.0","publishedAt":"2026-12-01T05:18:31Z",
   "tagName":"v0.2.0","url":"https://github.com/DanielFreitasDev/surr/releases/tag/v0.2.0"}
  ```

## F12.9 — Report and §9 checked
- `docs/plan/REPORT.md` (the same summary goes in the conversation, with the `LEARNING:` line at the end).
- §9, line by line:
  1. Checkboxes: all `[x]` after this commit; none `[ ]`, `[~]` or `[!]`.
  2. `./verify.sh` → `PASSOU — 20 de 20`, `rc=0` (F12.2; after it only documentation).
  3. `git status` clean (checked after the push of this commit).
  4. Local `main` = `origin/main`; tag `v0.2.0` on the remote (F12.7).
  5. Release `v0.2.0` with notes (F12.8).
  6. `~/.local/bin/surr --version` → `Surr 0.2.0`; unit `active`; the 3 healthy-start lines in the log
     since 02:07; `surr --status` → `estado=idle servico=cepify`.
  7. `diff ~/.local/share/surr-backup/0.1.0/.config/surrrc ~/.config/surrrc` → empty: the `surrrc` is as
     Daniel left it (the new keys were not written; the defaults apply).
  8. `REQUEST.md` (`docs/plan/REQUEST.md`) with the status of R1–R22, `AGENTS.md`, `docs/learning/` (35 topics) and `REPORT.md`.
  9. Virtual microphone 0, inhibitor 0, test processes 0, VRAM 1413 MiB at idle (F12.5).
  10. Final summary written in the conversation.
- Noticed while checking: the `surr --status` client sometimes prints Qt warnings to standard error on exit
  (`QThreadStorage: entry … destroyed before end of thread`); the answer and the exit code are right.
  Cosmetic; noted as a pending item.
