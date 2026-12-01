# Evidências da execução do plano 0.2

Saídas recortadas ao necessário. Endereços e identificadores pessoais trocados
por `<omitido>`; caminhos do usuário escritos com `~`.

---

## F0.1 — Pré-voo
- Quando: 2026-11-30 22:56 · Commit: o da F0.8
- Comandos e saída (recorte):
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
  1251 MiB, 12288 MiB, 50   ← patamar de VRAM do início (tolerância de 150 MB no fim)
  $ sensors | grep Tctl
  Tctl: +56.8°C
  ```
- Limites: nenhum.

## F0.2 — Inibir só a suspensão
- Quando: 2026-11-30 22:57
- Comando: `systemd-inhibit --what=sleep --who=surr-plano --why="plano 0.2" sleep 43200` (em segundo plano)
- Saída:
  ```
  $ systemd-inhibit --list | grep surr-plano
  surr-plano  1000 daniel 720612 systemd-inhibit sleep  plano 0.2  block
  ```
- Limites: só `sleep`; `idle` não foi inibido de propósito.

## F0.3 — Linha de base verde, tag e branch
- Quando: 2026-11-30 22:57–23:05 · HEAD: `4541d56`
- Comando: `./verificar.sh > "$XDG_RUNTIME_DIR/surr-plano/verificar-base.txt" 2>&1; rc=$?`
- Saída (recorte):
  ```
  ✔ build ✔ instala ✔ testes ✔ camadas ✔ sem-x11 ✔ sem-bloqueio ✔ log-limpo
  ✔ qml-enum ✔ desktop-exec ✔ desktop-valido ✔ metainfo-valido ✔ binario-sobe
  PASSOU — 12 de 12 checks
  rc=0
  $ git tag -l
  pre-plano-0.2
  $ git ls-remote --tags origin
  50b3d2a…  refs/tags/pre-plano-0.2
  4541d56…  refs/tags/pre-plano-0.2^{}
  $ git switch -c plano/0.2
  ```

## F0.4 — Backup da 0.1.0 e reversão simulada
- Quando: 2026-11-30 23:00
- Backup em `~/.local/share/surr-backup/0.1.0/` (0700), com `SHA256SUMS`:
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
- Simulação: `tools/plano/reverter.sh --simular`
  ```
  == conferindo o backup em ~/.local/share/surr-backup/0.1.0
     somas OK
  [simular] systemctl --user stop app-br.com.cepify.Surr@autostart.service
  [simular] install -D -p -m 755 ~/.local/share/surr-backup/0.1.0/.local/bin/surr ~/.local/bin/surr
  … (os outros 5 arquivos; o surrrc só com --com-surrrc)
  [simular] systemctl --user start app-br.com.cepify.Surr@autostart.service
  ```
- Limites: a reversão real não foi exercitada (seria um reinício a mais do daemon).

## F0.5 — Reinício de controle do daemon atual (reinício nº 1)
- Quando: 2026-11-30 22:58
- Comando: `systemctl --user restart app-br.com.cepify.Surr@autostart.service`, e o log desde o reinício
- Saída:
  ```
  saudável em 2s
  surr[733614]: surr.app: surr 0.1.0 pronto
  surr[733614]: surr.app: carteira aberta
  surr[733614]: qt.qpa.services: Failed to register with host portal … already associated   (esperado)
  surr[733614]: surr.shortcut: atalho registrado; gatilho: "Pause"
  surr[733614]: surr.portal: sessão RemoteDesktop iniciada; teclado= true clipboard= true
  surr[733614]: surr.portal: EIS conectado
  surr[733614]: surr.inject: teclado virtual pronto
  ```
- Limites: não prova ausência de diálogo visual, só que as três linhas vieram em 2 s
  (com diálogo, o `Start` ficaria pendente e o `EIS conectado` não viria).

## F0.6 — Dependências
- Quando: 2026-11-30 23:03
- Comando: `sudo -n env DEBIAN_FRONTEND=noninteractive apt-get install -y glslc spirv-headers sqlite3 espeak-ng`
- Saída:
  ```
  glslc 2026.1-1 install ok installed
  spirv-headers 1.6.1+1.4.341.0-1 install ok installed
  sqlite3 3.46.1-9ubuntu0.5 install ok installed
  espeak-ng 1.52.0+dfsg-5build1 install ok installed
  (já presentes) libvulkan-dev 1.4.341.0-1 · libqt6sql6-sqlite 6.10.2 · qml6-module-org-kde-kirigami 6.24.0
                 qml6-module-org-kde-kirigamiaddons-formcard 1.11.0 · qml6-module-qtmultimedia 6.10.2 · ffmpeg 8.0.1
  ```

## F0.7 — Retrato do contrato 0.1.0
- Quando: 2026-11-30 23:06
- Comando: `python3 tools/contract/contrato.py gerar pre-plano-0.2 > tests/contract/0.1.0.json`
- Saída da autoconferência:
  ```
  $ python3 tools/contract/contrato.py conferir tests/contract/0.1.0.json
  contrato pre-plano-0.2 preservado: 15 chaves, 4 opções, 4 métodos D-Bus, 56 casos de teste
  ```
- Conteúdo: 15 chaves do `surrrc` com padrão; `--help --version --settings --preview`;
  `authorizePaste configureShortcut reloadSettings triggerDescription`; 56 casos em 8
  arquivos; SHA-256 de `DictationStateMachineTest.cpp` e `TextReplacerTest.cpp`.

## F0.8 — `.gitignore` e commit do plano
- Quando: 2026-11-30 23:10 · Commits: `56080c1` (plano), `217d585` (.gitignore), `d87bdbe` (contrato), `ccc0494` (reversão)
- Comandos:
  ```
  $ git check-ignore -v foo.gguf x.part a.wav h.sqlite3 data/models/silero-vad-v6.2-F32.gguf tests/fixtures/a.wav
  .gitignore:9:*.gguf  foo.gguf
  .gitignore:12:*.part x.part
  .gitignore:13:*.wav  a.wav
  .gitignore:15:*.sqlite3 h.sqlite3
  .gitignore:10:!data/models/silero-vad-v6.2-F32.gguf  (reincluído de propósito)
  .gitignore:14:!tests/fixtures/**/*.wav             (reincluído de propósito)
  $ git push -u origin plano/0.2
   * [new branch]      plano/0.2 -> plano/0.2
  $ git status --short     (vazio depois dos commits)
  ```

## F1.1 — Guias lidos e regras que mudam o projeto
- Quando: 2026-11-30 23:15
- Lidos: `COMUNICACAO_COMIGO.md`, `guides/ENGENHARIA.md`, `guides/CONTEXT.md` (inteiro),
  `guides/COMMITS.md`, `ORQUESTRACAO.md` (§1–9).
- Anotação: seção "Regras dos guias que mudam o que o projeto fazia" do `DIARIO.md`.

## F1.2 — `AGENTS.md`
- Quando: 2026-11-30 23:25
- `wc -l AGENTS.md` → **129** linhas (alvo 60–140).
- Comandos citados e o que foi executado nesta sessão:
  ```
  cmake -S . -B build-dev … && cmake --build build-dev     → rc 0 (log em $XDG_RUNTIME_DIR/surr-plano/dev-build.log)
  QT_QPA_PLATFORM=offscreen ctest --test-dir build-dev …   → 100% tests passed, 0 tests failed out of 9
  ./verificar.sh > … 2>&1; rc=$?                            → PASSOU 12/12, rc=0 (F0.3)
  systemctl --user restart app-br.com.cepify.Surr@autostart.service → saudável em 2 s (F0.5)
  ```
  Depuração e sondas estão marcadas "(não verificado nesta sessão)" no próprio arquivo.
- O que saiu do `CLAUDE.md` e para onde: as regras viraram itens curtos em
  "Convenções e restrições"; a explicação completa de "Arquitetura: o que não é óbvio"
  foi movida sem mudança de sentido para `docs/ARQUITETURA.md` (86 linhas). As regras
  do `LEARNING.md` viraram o bloco "Aprendizado" do CONTEXT §2.5.

## F1.3 — `CLAUDE.md` como ponte
- Quando: 2026-11-30 23:27
- `CLAUDE.md` com 12 linhas: `@AGENTS.md`, `@LEARNING.md` e duas regras só do Claude
  Code (subagentes sem Fable; reler o diário após resumo). A menção ao Fable foi
  retirada do `AGENTS.md` para não duplicar.
- Os dois importes resolvem (`test -f AGENTS.md`, `test -f LEARNING.md`), sem ciclo
  (o `AGENTS.md` não cita o `CLAUDE.md`).

## F1.4 — `LEARNING.md` migrado para índice e tópicos
- Quando: 2026-11-30 23:20
- Comando: `git show pre-plano-0.2:LEARNING.md > antigo.md; python3 tools/plano/conferir_migracao_learning.py antigo.md .`
- Saída logo após a migração (antes das duas correções pedidas pelo plano):
  ```
  entradas antes: 21
  tópicos migrados depois: 21
  entradas preservadas byte a byte: 21
  links no índice: 22 · quebrados: 0 · tópicos sem link: 0
  linhas do LEARNING.md: 54
  rc=0
  ```
- Depois das correções pedidas (referência morta ao `PROMPT_DE_VERIFICACAO.md` e
  atualização da entrada "CONGELADO"), a mesma conferência aponta exatamente os dois
  tópicos editados de propósito e nenhum outro:
  ```
  NÃO PRESERVADA: ### 2026-08-31 — O veredito de "pronto" é o código de saída do `verificar.sh`
  NÃO PRESERVADA: ### 2026-08-31 — O projeto está CONGELADO: auditoria nova só com defeito real de uso
  entradas preservadas byte a byte: 19
  links no índice: 22 · quebrados: 0 · tópicos sem link: 0
  ```
  Nos dois, a data, a evidência e o motivo continuam; só a frase com o arquivo
  inexistente foi trocada (com nota "Correção em 2026-11-30") e a entrada do
  congelamento ganhou uma "Atualização em 2026-11-30" no topo.
- `grep -rn PROMPT_DE_VERIFICACAO docs/learning LEARNING.md` → só a nota de correção.

## F1.5 — `ACEITACAO.md` descongelado
- Quando: 2026-11-30 23:28
- `git diff ACEITACAO.md`:
  ```
  -- Qualquer provider de transcrição além da Groq e do servidor Whisper próprio.
  -- Edição, formatação ou pós-processamento do texto transcrito. O surr entrega o
  -  que a API devolveu.
  -CONGELADO em d645df9 — 2026-08-31. Só mexer com pedido explícito meu ou defeito
  -real de uso.
  +DESCONGELADO em 2026-11-30 por pedido explícito do Daniel (plano 0.2,
  +`docs/plano/PEDIDO.md`). Congelado antes em d645df9 — 2026-08-31.
  ```

## F1.6 — Verificação do CONTEXT §4.5
- Quando: 2026-11-30 23:30
- Estática: `AGENTS.md` na raiz e suficiente sem o `CLAUDE.md` (comandos, restrições,
  aprendizado); ponte com importes reais; bloco de aprendizado portátil no
  `AGENTS.md`; 22 links do índice resolvendo (F1.4); só guias existentes citados.
- De execução, numa sessão nova e limpa:
  ```
  $ timeout 120 claude -p --model haiku "…só com o que já está no seu contexto… (1) primeira regra de
    'Como o Daniel quer que se trabalhe aqui'? (2) primeiro link de 'Bugs e soluções'?…" \
    --disallowedTools "Bash,Read,Grep,Glob,Edit,Write"
  (1) … no `AGENTS.md` é **"Acrescentar, nunca remover"** …
  (2) … no `LEARNING.md` é **"No boot, o surr nasce antes do portal e monta as sessões em dobro"**.
  As duas respostas vêm só do contexto carregado, sem consultar arquivos.
  ```

## F1.7 — Memória do pedido
- Quando: 2026-11-30 23:26
- 1. `docs/plano/PEDIDO.md` intocado (só a coluna de situação será preenchida na F12.6).
- 2. `AGENTS.md`, seção "Como o Daniel quer que se trabalhe aqui" (6 regras).
- 3. `docs/learning/feedback-como-o-daniel-quer-o-trabalho.md` (`type: feedback`), com
  link no índice, seção "Como o Daniel quer o trabalho" — conferido na F1.4 (0 quebrados).

## F3.1 — Submódulo e build isolado com Vulkan
- Quando: 2026-11-30 23:40 · Commits: `0766cc1`
- `git submodule status` → ` af4ea6d44ebf23ab6b70b6d698b8bb50d2ec3982 third_party/transcribe.cpp (v0.5.2)`
- Build do zero só do motor (`cmake -S engine -B <tmp> -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build <tmp>`),
  com testes e exemplos da biblioteca desligados (`TRANSCRIBE_BUILD_TESTS/EXAMPLES=OFF`):
  ```
  [517/518] Linking CXX executable surr-engine
  rc=0 segundos=138
  máximo: gpu=53°C cpu=84°C
  ```
  A biblioteca sozinha, como projeto de topo, tinha levado 183 s.
- Armadilha encontrada: a transcribe.cpp monta o caminho dos cabeçalhos com
  `CMAKE_SOURCE_DIR`; como subprojeto deu `transcribe.h: Arquivo ou diretório inexistente`.
  Corrigido no `engine/CMakeLists.txt` com `target_include_directories(transcribe PUBLIC …/include)`.
- Limites: o tempo do `verificar.sh` inteiro (build do surr + motor) é medido na F11.1.

## F3.2 — `surr-engine`: protocolo, isolamento, morte com o pai
- Quando: 2026-11-30 23:55 · Commits: `0766cc1`, `75c7114`
- Teste do protocolo contra o motor de verdade (`ctest -L engine`):
  ```
  PASS EngineProtocolTest::helloReportsVersionAndCpu / vadFindsSpeechInSpeechClip /
       vadFindsNothingInSilenceAndNoise / vadTrimsOnlyTheEdges / loadMissingModelIsModelNotFound /
       transcribeWithoutModelIsNotLoaded / unknownOperationIsBadRequest / invalidWavIsAudioInvalid
  ```
- `ldd build-dev/bin/surr-engine`: libQt6Core, libvulkan, libstdc++, libgomp, ICU, glib…;
  `grep -ciE 'Qt6Gui|Qt6DBus'` → **0**.
- Matar o pai: `tests/engine_orphan.sh` (teste `engineorphan`) sobe o motor sob um `sh`, dá
  `kill -9` no `sh` e espera o motor sumir:
  ```
  4/4 Test #13: engineorphan .....................   Passed    0.42 sec
  ```
  Mecanismo: `prctl(PR_SET_PDEATHSIG, SIGTERM)` no começo do `main`.
- Log: o motor só escreve na saída de erro avisos/erros da biblioteca (nível WARN/ERROR) e nunca
  o texto: `engine/main.cpp`, `libraryLog`.

## F3.3 — VAD embutido, autoteste
- Quando: 2026-11-30 23:50 · Commits: `b576526`
- SHA-256 do modelo copiado do Handy (`src-tauri/resources/models/`):
  `0d871a800c420fdd5d1b17a3aea4296d1c39608f0ff4a9295eb76457eb1c88e6` = Apêndice A.
  O `data/CMakeLists.txt` confere a soma no configure (`FATAL_ERROR` se diferir) e instala em
  `share/surr/models/` com a licença.
- `build-dev/bin/surr-engine --selftest tests/fixtures/audio/fleurs-ptbr-1.wav`:
  ```
  silêncio: 0 segmento(s)
  ruído: 0 segmento(s)
  fala: 1 segmento(s)
  autoteste OK
  rc=0
  ```
  (com `fleurs-ptbr-2.wav`: `fala: 2 segmento(s)`.)

## F3.4 — Dispositivos
- Quando: 2026-11-30 23:45
- `surr-engine --devices`:
  ```
  transcribe.cpp 0.5.2 ['cpu', 'vulkan'] núcleos 6
    0 igpu vulkan AMD Radeon Graphics (RADV RENOIR) 16240 MiB
    1 gpu vulkan NVIDIA GeForce RTX 3060 12534 MiB
    2 cpu cpu AMD Ryzen 5 4600G with Radeon Graphics 31457 MiB
  ```
- `auto`/`gpu` escolhe a RTX 3060 (GPU dedicada de maior memória; a integrada é `igpu` e fica
  de fora): `carregado em 990 ms no backend Vulkan1 (NVIDIA GeForce RTX 3060)`.
- `--accelerator cpu`: `['cpu'] ['cpu']` — o Vulkan nem é registrado (máscara de backends).

## F3.5 — Fixtures e testes do motor no ctest
- Quando: 2026-11-30 23:58 · Commit: `75c7114`
- `tests/fixtures/audio/`: 3 clipes FLEURS pt-BR (CC-BY 4.0, atribuição em `tests/fixtures/README.md`),
  `silencio-2s.wav` e `ruido-2s.wav` gerados.
- `QT_QPA_PLATFORM=offscreen ctest --test-dir build-dev -L engine`:
  ```
  1/4 Test #10: engineclient .....................   Passed    2.88 sec
  2/4 Test #11: engineprotocol ...................   Passed    0.17 sec
  3/4 Test #12: engineselftest ...................   Passed    0.17 sec
  4/4 Test #13: engineorphan .....................   Passed    0.42 sec
  100% tests passed, 0 tests failed out of 4
  ```

## F3.6 — Portão do motor
- Quando: 2026-11-30 23:05–23:30
- Download do Turbo Q8_0 com `curl --retry 3 -C -` para `~/.local/share/surr/models/`:
  `sha256sum` → `b2e30cc286bc9f3aba4db9099fc7403543497c05ce7100d0d83091ddfd25a183` = Apêndice A (886381760 bytes).
- Paridade, 200 clipes fixos (`tools/eval/fleurs200.txt`, os 200 primeiros do manifesto FLEURS da
  bancada), `tools/eval/engine_bench.py parity` + `score`:
  ```
  surr_parakeet-ultra-Q8_0_vulkan: WER 3.18%   tcpp_parakeet-ultra-Q8_0: WER 3.15%   diferença: +0.02
  surr_whisper-turbo-Q8_0_vulkan:  WER 3.30%   wcpp_large-v3-turbo-q8_0_beam5: WER 3.03%   diferença: +0.27
  ```
- Latência (clipe de 10,08 s, mediana de 3) e VRAM antes/carregado/depois:
  ```
  turbo  gpu: carregar 703 ms, transcrever 341 ms, VRAM 1400 → 2361 → 1400 MiB
  turbo  cpu: carregar  61 ms, transcrever 10318 ms
  ultra  gpu: carregar 592 ms, transcrever 131 ms, VRAM 1387 → 2129 → 1387 MiB
  ultra  cpu: carregar 367 ms, transcrever 655 ms
  ```
- Temperatura máxima: GPU 73 °C; CPU 85 °C (pausa do vigia, leitura máxima 87 °C).
- Critério: paridade ≤ 0,5 ponto nos dois ✔; 10 s abaixo de 2,5 s em três combinações ✔. O
  Vulkan é mais rápido que a CPU nos dois modelos: `auto` = GPU dedicada.
- Tabela e decisão: `docs/ACHADOS-DO-AMBIENTE.md` §17 e `docs/learning/decision-motor-local.md`.

## F3.7 — `EngineClient` no `surr_core`
- Quando: 2026-12-01 00:40 · Commits: `75c7114`, `7456357`, `f018e7f`
- Testes com o motor falso (`tests/FakeEngine.cpp`: lento, travado, crash, lixo, erro):
  ```
  ✔ roundTrip ✔ requestsRunOneAtATimeInOrder ✔ slowReplyHitsDeadlineAndNextRequestRecovers
  ✔ hangingEngineIsKilledOnDeadline ✔ crashFailsRequestAndNextOneRestarts ✔ garbageOnStdoutIsIgnored
  ✔ cancelInterruptsInFlightAndDropsQueue ✔ stopFailsPendingAndNextRequestRestarts
  ✔ missingProgramFailsFast ✔ engineErrorCodeIsPassedThrough        Totals: 12 passed
  ```
- Prazos por operação e recuo para a CPU (no `LocalProvider`, que é quem escolhe o prazo):
  carregar 180 s; transcrever `max(60 s, 10×dur)` GPU / `max(300 s, 20×dur)` CPU —
  `timeoutsFollowThePlan` (60 000 / 300 000 / 300 000 / 1 200 000 ms); VAD 15 s no `VadAnalyzer`.
  Reinício depois de crash e recuo: `gpuCrashRetriesOnCpuWithNotice` (o motor com `--accelerator gpu`
  morre no `transcribe`; o cliente sobe outro com `cpu`, transcreve, devolve aviso; o carregamento
  seguinte volta a pedir `gpu`).
- Vermelho provocado (durante o desenvolvimento): o teste `slowReplyHitsDeadlineAndNextRequestRecovers`
  falhou na primeira versão (`'next.ok' returned FALSE`): depois do prazo o pedido seguinte ia para o
  processo moribundo. Corrigido com `abandonProcess()`; o teste ficou verde.
- `sem-bloqueio`: `grep -rnE 'QEventLoop|waitForFinished' src/` → 0 ocorrências.

## F4.1 — Catálogo de modelos
- Quando: 2026-12-01 00:20 · Commit: `a5dae9a`
- `src/core/catalog/models.json` (recurso `:/surr/catalog/models.json`): 6 modelos do Apêndice A
  (Turbo Q8_0 padrão, Turbo Q5_K_M, Parakeet Ultra, Parakeet TDT v3, Qwen3-ASR 1.7B, Whisper Large v3),
  com repositório, revisão, bytes e SHA-256 copiados do `catalog.json` do Handy; `minEngine` ≤ 0.5.2.
- Check `catalogo` (`verificar.sh`), nos dois sentidos, numa árvore de trabalho temporária:
  ```
  verde:                rc=0
  SHA com 63:           whisper-large-v3-turbo-q8_0: SHA-256 malformado      rc=1
  host "http://evil.com": host malformado: http://evil.com                   rc=1
  ```
- Teste `catalogValidationCatchesBrokenEntries`: o catálogo embutido valida; um JSON com SHA de 63
  caracteres gera exatamente 1 problema, citando o SHA-256.

## F4.2 — `ModelStore`
- Quando: 2026-12-01 00:45 · Commit: `a5dae9a`
- Teste `storeAcceptsCopyOnlyAfterHash`: arquivo adulterado recusado; o certo aceito; arquivo do tamanho
  certo posto à mão passa por `Verifying` e termina `Corrupt`, nunca `Ready`.
- Modelos da bancada aproveitados por cópia, com soma conferida (`surr-probe-models import`):
  ```
  importado: parakeet-ultra-q8_0 — copiado e conferido          (5,4 s)
  importado: parakeet-tdt-0.6b-v3-q8_0 — copiado e conferido
  recusado:  — o tamanho não corresponde a nenhum modelo do catálogo   (canary-1b-v2, fora do catálogo)
  $ surr-probe-models list
  whisper-large-v3-turbo-q8_0  ready · parakeet-ultra-q8_0  ready · parakeet-tdt-0.6b-v3-q8_0  ready · (demais) absent
  ```
- Defeito achado e corrigido: a recusa por tamanho era emitida de forma síncrona e a sonda ficava presa
  (o aviso chegava antes do laço de eventos). Agora é sempre assíncrona.

## F4.3 — `ModelDownloader`
- Quando: 2026-12-01 00:35 · Commit: `a5dae9a`
- Testes contra servidor HTTP local (`tests/ModelDownloaderTest.cpp`, `TinyHttp`):
  ```
  ✔ downloadsAndVerifies ✔ resumesAfterDropWithRange ✔ wrongHashIsRejectedAndPartRemoved
  ✔ http416RestartsFromZeroOnceThenFails ✔ redirectToPlainHttpIsRefused
  ✔ httpsOnlyAndAllowedHostsOutsideTestMode ✔ unsafeFileNameIsRefused ✔ serverIgnoringRangeStartsOver
  ✔ cancelRemovesPart ✔ catalogValidationCatchesBrokenEntries ✔ storeAcceptsCopyOnlyAfterHash
  Totals: 13 passed
  ```
  Queda no meio: o servidor corta a 1 MB; a segunda chamada pede `Range: bytes=<o que ficou>` e o
  arquivo final é idêntico ao do servidor. Redirecionamento para `http://` → `redirect_refused`.
- Prazos: conexão 20 s (cronômetro até os cabeçalhos) e estagnação 60 s (`setTransferTimeout`);
  espaço em disco por `QStorageInfo`; proxy da aplicação (o `ProxyResolver` já o aplicou).

## F4.4 — Download real, ponta a ponta, interrompido
- Quando: 2026-12-01 00:55
- Comando: `surr-probe-models download whisper-large-v3-turbo-q5_k_m`, morto com `SIGKILL` quando o
  `.part` passou de 200 MB, e chamado de novo:
  ```
  início: 0 bytes já no .part
  surr.net: baixando "whisper-large-v3-turbo-q5_k_m" a partir de 0 de 619628128 bytes
  == interrompido com 246947855 bytes no .part
  início: 246947855 bytes já no .part (retomada)
  surr.net: baixando "whisper-large-v3-turbo-q5_k_m" a partir de 246947855 de 619628128 bytes
  surr.net: modelo "whisper-large-v3-turbo-q5_k_m" baixado e conferido
  concluído em 8 s; SHA-256 conferido
  $ sha256sum whisper-large-v3-turbo-Q5_K_M.gguf
  977b5db4e004349dffd1ab9caa10ba5aaba3fc3edd3ba72cadb84328a3203e36   (= Apêndice A)
  ```

## F4.5 — `LocalProvider`
- Quando: 2026-12-01 01:00 · Commits: `f018e7f`, `58616ac`
- Testes com o motor falso:
  ```
  ✔ notConfiguredWithoutModel ✔ transcribesAndReportsSegments ✔ preloadMeansOneLoadOnly
  ✔ gpuCrashRetriesOnCpuWithNotice ✔ cpuCrashFailsWithFriendlyMessage ✔ unloadAfterIdleZeroStopsEngine
  ✔ neverUnloadDuringCycle ✔ cancelReportsCancelled ✔ timeoutsFollowThePlan ✔ vadReportsSpeech
  ✔ vadFailsOpenWhenEngineIsMissing        Totals: 13 passed
  ```
- Com modelo real, pela sonda (`surr-probe-transcribe <wav> local`):
  ```
  modelo whisper-large-v3-turbo-q8_0 — acelerador auto
    latência 1102 ms (inclui carregar)  texto "Aaron Smith cancelou os shows restantes da sua turnê."
  modelo parakeet-ultra-q8_0 — acelerador cpu   (surrrc isolado)
    latência 1133 ms (inclui carregar)  texto "Só podemos imaginar o que o teclado irá se tornar quando algo mais novo surgir."
  ```
- Chaves novas no `Settings` (Apêndice F.1): `Local/model`, `accelerator`, `gpuDevice`, `threads`,
  `unloadMinutes` e as demais da 0.2, com os padrões da especificação; `contrato.py conferir` segue verde.
- Erros em português: `failureFor()` em `src/core/LocalProvider.cpp` (modelo ausente → "O modelo ainda
  não foi baixado. Abra Configurações → Modelos locais."; memória; GPU; prazo; motor parado).

## F4.6 — Descarregar o modelo ocioso
- Quando: 2026-12-01 00:10 · Commits: `f018e7f`, `7ec53da`
- Testes: `unloadAfterIdleZeroStopsEngine` (0 = descarrega logo depois) e `neverUnloadDuringCycle`
  (com o ciclo ativo, o descarregamento espera; ao terminar, descarrega).
- Na instância de teste, com `Local/unloadMinutes=0`, VRAM amostrada a cada 0,5 s (`nvidia-smi`):
  ```
  surr.engine: modelo "whisper-large-v3-turbo-q8_0" carregado em 652 ms no backend "Vulkan1"
  surr.app: ciclo 1 terminou: "copied"
  surr.engine: modelo local ocioso; descarregando
  VRAM (MiB): 1413 ×3 → 2273 ×14 → 2378 → 2374 → 1413 ×6
  ```
  Padrão de 5 min (`Local/unloadMinutes`), configurável; −1 = nunca.

## F5.1 — Máquina de estados: análise, refinamento, modos, eventos externos
- Quando: 2026-12-01 01:30 · Commit: `85471ae`
- `git diff --stat pre-plano-0.2 -- tests/DictationStateMachineTest.cpp` → vazio (arquivo intocado).
- `build-dev/bin/statemachine` → `Totals: 16 passed` (as 14 funções da 0.1.0).
- Arquivo novo `tests/DictationStateMachineStagesTest.cpp`, uma função por corrida nova:
  `Totals: 23 passed` (21 casos: etapas desligadas mantêm a sequência antiga; análise com recorte;
  sem fala; falha do VAD; cancelar na análise; texto rejeitado como sem fala; refinamento; falha e
  resposta vazia do refinamento entregam o original; cancelar no refinamento; aperto ignorado no
  refinamento; "sempre"; atalho de refinar; alternar; híbrido toque/segurar/meio-termo; externo sem
  mínimo; parar antes do microfone abrir; alternar externo; externo ocupado ignorado).
- Estados novos no fim do enum (`Analyzing`, `PostProcessing`); motivo novo `NoSpeech` no fim.

## F5.2 — VAD no ciclo, para os três serviços
- Quando: 2026-12-01 03:06 · Commits: `7ec53da`, `f7cb989`
- Instância de teste, sem rede e sem chaves (refúgio em arquivo vazio):
  ```
  --provider groq   + silêncio → cycleFinished 'no_speech'; histórico groq no_speech, 0 ms de fala
  --provider cepify + ruído    → cycleFinished 'no_speech'; histórico cepify no_speech, 0 ms de fala
  --provider groq   + fala     → cycleFinished 'failed' (sem chave), 5276 ms de fala medidos
  --provider local  + fala     → cycleFinished 'copied', 5244 ms de fala, texto certo
  ```
  Sem fala, nenhum serviço é chamado (o "failed" só aparece quando havia fala).
- Falha do VAD segue com o áudio inteiro: `vadFailsOpenWhenEngineIsMissing` (VadAnalyzer devolve
  `ok=false`, `not_started`) e `analysisFailureFallsBackToOriginalAudio` (a máquina transcreve o WAV
  original).

## F5.3 — Controle externo
- Quando: 2026-12-01 02:45 · Commits: `fbce095`, `7ec53da`
- `/Control` ganhou `startDictation`, `stopDictation`, `toggleDictation`, `cancelDictation`, `status`,
  `downloadModel`, `cancelModelDownload`, `deleteModel`, `modelStates`, `setHistoryPaused`,
  `copyLastTranscription`; sinais `stateChanged`, `cycleFinished`, `modelDownloadProgress`,
  `modelStateChanged`, `historyChanged` (nenhum com texto).
- Integração na instância de teste (`tools/e2e/ditado.sh`): `--status` → `estado=idle servico=local …`;
  `--start`, `--stop`, e o sinal `cycleFinished (uint64 1, 'copied')` capturado por `gdbus monitor`.
- Sem daemon:
  ```
  $ QT_QPA_PLATFORM=offscreen surr --instance vazio --status
  o surr não está rodando
  rc=3
  processos surr antes=1 depois=1   (só o daemon do usuário)
  ```
  As opções de controle são tratadas antes do `KDBusService` e do `registerAppId`, com `NoAutoStart`.

## F5.4 — Atalhos opcionais desligados por padrão
- Quando: 2026-12-01 02:30 · Commit: `71e683f`
- `tests/ShortcutListTest.cpp`: `defaultListIsTheOneFrom010` compara a lista com os opcionais
  desligados com a da 0.1.0 (id `dictate`, `description` "Segurar para ditar", `preferred_trigger`
  "Pause"): idênticas; `optionalShortcutsAppendOnlyWhenEnabled`: os novos só entram quando ligados, no fim.
  `Totals: 4 passed`.

## F5.5 — Instância de teste e ditado ponta a ponta
- Quando: 2026-12-01 03:04 · Commits: `7ec53da`, `f7cb989`
- `tools/e2e/ditado.sh` (microfone virtual pela D12, instância `--instance e2e`, XDG isolado):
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
- Depois do script: `pactl list short modules | grep -c surr_e2e` → **0**; padrão de saída e entrada
  antes e depois iguais (`alsa_output.pci-0000_09_00.6.analog-stereo` / `….monitor`); `pgrep -xa surr`
  → só o daemon do usuário; nenhum WAV sobrando no runtime da instância.
- A instância nunca abre o KWallet (`SecretStore::forceFileFallback`), não registra ícone de bandeja
  nem manda notificação, e não fala com o portal.

## F6.1 — `surr_store`
- Quando: 2026-12-01 03:00 · Commit: `f16d79b`
- `build-dev/bin/historystore` → `Totals: 14 passed`: criação do zero com 0600/0700
  (`createsFromScratchWithPrivatePermissions`), migração de um banco versão 0, duas conexões
  concorrentes (50 gravações alternadas), banco de versão futura (user_version 7) aberto só para
  leitura com o arquivo **byte a byte igual** depois, busca sem acento (FTS5, `itau` acha "Itaú"),
  texto de busca nunca vira sintaxe (`'; DROP TABLE entries; --` e afins), filtros e paginação.
- Defeito achado pelo teste e corrigido: "cannot change into wal mode from within a transaction"
  (consulta do `user_version` ainda aberta).

## F6.2 — Gravações e retenção
- Quando: 2026-12-01 03:00 · Commit: `f16d79b`
- Com relógio controlado (`applyRetention(now, …)`): `retentionRemovesOldTextAndAudioButKeepsFavorites`
  (texto de 400 dias sai com a gravação; favorito antigo fica; áudio de 100 dias sai e o texto fica),
  `audioCapRemovesOldestFirst` (teto de 2500 bytes tira as três mais antigas), `zeroMeansNeverDelete`,
  `adoptRecordingIsPrivateAndRemoveDeletesIt` (0600, movida, `../` recusado). A limpeza roda 1 min
  depois da partida e a cada 6 h, só com a máquina parada.

## F6.3 — Todo ciclo com áudio vira registro; erro do histórico não derruba o ditado
- Quando: 2026-12-01 03:05 · Commit: `f7cb989`
- Instância de teste:
  ```
  silêncio            → 'no_speech'; histórico no_speech: 1, gravação guardada
  modelo não baixado  → 'failed';    histórico failed: 1, gravação guardada
  History/enabled=false → 'copied';  histórico total 0, gravações 0, nenhum WAV sobrando (comportamento 0.1.0)
  banco 0400 (só leitura) → 'copied'; "histórico indisponível; os ditados seguem sem registro"
  fala com Local      → 'copied';    histórico ok: 1 (texto acima, F5.5)
  ```
- "Pausar histórico" (`History/paused`, D-Bus `setHistoryPaused`) usa o mesmo caminho do desligado.

## F6.6 — Sonda `surr-probe-history`
- Quando: 2026-12-01 03:04 · Commit: `f7cb989`
- Saída (instância de teste):
  ```
  ok: 1 · failed: 0 · no_speech: 0 · total: 1 (esquema v1)
  último: #1 2026-12-01T03:04:12Z local/whisper-large-v3-turbo-q8_0 ok, 7296 ms de áudio, 5244 ms de fala, 75 caracteres, áudio guardado
  ```

## F7.1 — Etapas de texto em ordem fixa
- Quando: 2026-12-01 03:40 · Commits: `8c5f517`, `84b1348`
- `orderIsGuardsFillersWordsReplacements`: "hã, o gtran caiu" com palavra `GETRAN`, hesitações ligadas e a
  regra `GETRAN = Getran (sistema)` → `o Getran (sistema) caiu` (a substituição exata roda por último e vence).
- `replacementsRunAgainAfterPostProcess`: `afterPostProcess` aplica as substituições ao texto do LLM.
- `git diff --stat pre-plano-0.2 -- tests/TextReplacerTest.cpp` → vazio (intacto); `textreplacer` passa.
- Ponta a ponta (instância de teste, clipe 2): regra `Aaron Smith = Aerosmith` e espaço final ligados →
  histórico `Aerosmith cancelou os shows restantes da sua turnê. ` (com o espaço).

## F7.2 — Palavras personalizadas
- Quando: 2026-12-01 03:35 · Commit: `8c5f517`
- Conjunto fixo em `tests/TextPipelineTest.cpp::customWordsEvaluationSet`:
  ```
  palavras personalizadas: 67 casos (42 de troca, 25 que não podem mudar); acertos 40/42 (95.2%); falsos positivos 0
     errou: "cepifai respondeu" → "cepifai respondeu" (esperado "Cepify respondeu")
     errou: "o modelo parakit" → "o modelo parakit" (esperado "o modelo Parakeet")
  ```
- Vermelho provocado pelo próprio conjunto, na primeira versão: `FALSO POSITIVO: "GETRAN, DETRAN e Itaú." →
  "DETRAN, DETRAN Itaú."` — corrigido com duas guardas (trecho que já é uma forma cadastrada não é tocado;
  trecho de várias palavras não engole palavra comum).
- O Vocabulário segue existindo e indo ao modelo; as palavras personalizadas também vão (prompt na Groq,
  hotwords no servidor próprio, vocabulário no Local) — `84b1348`.

## F7.3 — Hesitações
- Quando: 2026-12-01 03:35 · Commit: `8c5f517`
- `fillersRemovedOnlyNonWords`: "hã, eu acho que ahn vai dar certo" → "eu acho que vai dar certo"; "hum, então tá"
  → "então tá"; "éé, vamos lá" → "vamos lá"; preservados sem mudança: "é isso, né", "então é verdade",
  "ah, entendi", "há três dias", "um dois três", "humano", "hambúrguer", "mmorpg".
- `fillersCollapseTripleRepeats`: "que que que eu fiz" → "que eu fiz"; "muito muito bom" fica.
- Desligado por padrão (`Text/fillerRemoval=false`).

## F7.4 — Guardas contra texto inventado
- Quando: 2026-12-01 03:35 · Commits: `8c5f517`, `84b1348`
- `vocabularyEchoIsNoSpeech` (eco de 4 termos → sem fala; frase real com 2 termos fica) e
  `phantomPhraseOnlyWithLittleSpeech` ("Legendas pela comunidade Amara.org", "Obrigado por assistir!",
  "[Música]", "♪ ♪" e, com o VAD desligado, "Tchau, tchau." → sem fala; com 4 s de fala, "Obrigado por
  assistir" fica).
- No ciclo: `onTranscriptionRejectedAsNoSpeech` → registro `no_speech` com o áudio (mesmo caminho provado na F6.3).

## F7.5 — Gancho do usuário
- Quando: 2026-12-01 03:35 · Commit: `8c5f517`
- `hookWorksFailsAndTimesOut`: gancho `tr` devolve "OI; RM -RF ~" para "oi; rm -rf ~" (o texto é dado, sem
  shell); `exit 3` → original; `sleep 30` com prazo de 1,5 s → original em menos de 4 s; caminho
  inexistente → original. Prazo real: 30 s (`UserHook::kTimeoutMs`). Desligado por padrão.

## F2.1 — Ferramenta de instantâneos
- Quando: 2026-12-01 04:00 · Commits: `9f75cd8`, `ea8def0`, `69644fc`
- Comando: `build-dev/bin/surr-snapshot <pasta> [--tema claro|escuro] [--tamanho LxA] [--paginas …] [--capsula] [--exemplos]`
  — `QT_QPA_PLATFORM=offscreen`, XDG isolado criado pela própria ferramenta (com `kdeglobals` do esquema de
  cores), chaves forçadas para o arquivo (nunca abre o KWallet).
- Saída: `10 imagem(ns) em …/final/claro · sem avisos do QML` (idem escuro, 760×520 nos dois temas e
  8 estados da cápsula nos dois temas), `rc=0`.
- Vermelho provocado: `text: naoExiste.texto` plantado em `PageApp.qml` →
  `FALHOU: 1 aviso(s) do QML — PageApp.qml:14: ReferenceError: naoExiste is not defined`, `rc=1` → arquivo
  restaurado (`git diff --stat` vazio), recompilado, `sem avisos do QML`, `rc=0`.
- Limites: o instantâneo prova que a página carrega e como fica; não prova clique nem teclado.

## F2.2 — Janela com navegação lateral e paridade
- Quando: 2026-12-01 04:05 · Commits: `9f75cd8` (casca e páginas da 0.1.0), `ea8def0` (páginas novas)
- Paridade (cada controle da `Settings.qml` de `pre-plano-0.2` e onde ficou, conferido por `grep` em `src/qml`):

  | Controle antigo | Página nova |
  |---|---|
  | Serviço, modelo da Groq, idioma, endereço do servidor próprio | Transcrição |
  | Vocabulário (`hotwords`), Substituições | Vocabulário (tirados da Transcrição: passam a morar com as palavras personalizadas) |
  | KWallet indisponível, chave da Groq (salvar, apagar, importar a antiga, vinda do ambiente), chave do servidor próprio, Testar conexão | Transcrição |
  | Microfone | Áudio |
  | Duração mínima, Alterar atalho… | Ditado |
  | Colar automaticamente, Ctrl+Shift+V em terminais, Autorizar… | Colagem |
  | Iniciar com a sessão, modo de depuração | Aplicativo |
  | Barra de status, "há alterações", OK, Aplicar, Cancelar | rodapé fixo da janela (`Settings.qml`) |

  Nenhum controle sem lugar (`grep` de cada `backend.<nome>` antigo achou a página nova).
- `surr --settings` abre essa janela; `--history` e `--settings --page <nome>` abrem numa página (`73b3d14`).
- Testes existentes passando: `ctest` 26/26 (`2563117`), contrato `pre-plano-0.2 preservado: 15 chaves,
  4 opções, 4 métodos D-Bus, 56 casos de teste`.
- Instantâneos: as 10 páginas em `…/snap/final/{claro,escuro}` (980×700), vistos um a um.

## F2.3 — Teclado, tamanho mínimo e temas
- Quando: 2026-12-01 04:00 · Commits: `9f75cd8`, `ea8def0`
- Tamanho mínimo 760×520 (`SettingsWindow`), lista lateral com `keyNavigationEnabled` e `activeFocusOnTab`,
  foco inicial na lista; cores só do `Kirigami.Theme` (nenhuma cor fixa nas páginas).
- Instantâneos: as 10 páginas em claro e escuro, em 980×700 e em 760×520 (40 imagens), sem aviso do QML.
  Vistos: nada cortado no mínimo — o conteúdo rola por baixo do rodapé opaco.
- Limites: o uso por teclado não é exercitado por script (o instantâneo não aperta tecla).

## F2.4 — Olhar os PNGs e corrigir
- Quando: 2026-11-30 a 2026-12-01 · Commits: `9f75cd8`, `ea8def0`, `69644fc`, `d2c5e05`
- Antes → depois (cada um visto no PNG):
  - Tema escuro saía branco → `kdeglobals` isolado com o esquema e `QT_QPA_PLATFORMTHEME=kde`.
  - Cartão do FormCard pintava por cima do rodapé em 760×520 (rolado) → `layer.enabled` na página, recorte
    no `Loader` e fundo opaco no rodapé.
  - Caixas de seleção vazias ao abrir → índice definido no `Component.onCompleted` (Ditado; "Serviço" da
    página Arquivo).
  - Histórico com "undefined · undefined" em todos os itens → o papel `model` colidia com a propriedade
    especial do delegate; papéis declarados um a um, renomeado para `modelName`.
  - Nota da bancada desalinhada fora do cartão (Modelos) → dentro do cartão do catálogo.
  - "Espaço ao final" repetido em Vocabulário e Colagem → fica só em Colagem.
  - "Rigor" no controle de tolerância (o sentido era o inverso) → "Tolerância".

## F4.7 — Opção Local e página Modelos locais
- Quando: 2026-12-01 04:10 · Commits: `9f75cd8` (opção "Local" na Transcrição), `ea8def0`, `69644fc`
- Página: nome, tamanho, idiomas, licença com atribuição, erro medido na bancada (FLEURS, MuPe, CORAA e
  média), baixar/cancelar/apagar (pelo daemon, por D-Bus; apagar com confirmação), progresso, acelerador,
  placa de vídeo (quando há mais de uma), descarregar depois de N minutos, "Testar com o clipe de exemplo".
- Instantâneos (`surr-snapshot --exemplos --tamanho 980x1700 --paginas modelos`, claro e escuro):
  - vazio: "Nenhum modelo baixado" na escolha do modelo, "Testar" desabilitado (XDG sem modelos);
  - pronto: Turbo Q8_0 "Baixado", em verde, com "Apagar";
  - erro: Turbo Q5_K_M "Arquivo corrompido", em vermelho, com "Baixar" e "Apagar";
  - baixando: Parakeet Ultra "Baixando 42%", barra de progresso e "Cancelar";
  - ausente: os outros três com o tamanho e "Baixar".
- Limites: o "Testar" e o download foram provados nas F4.4/F4.5 pelo mesmo código (`LocalProvider`,
  `ModelDownloader`); aqui só a tela.

## F5.6 — Cápsula: estados novos
- Quando: 2026-12-01 04:00 · Commit: `e37e3af`
- `OverlayController::State`: `Hidden, Preparing, Recording, Transcribing, Success, Error, LoadingModel,
  Refining, Notice` — os três novos no fim; check `qml-enum` ✔ no `verificar.sh` (13/13).
- `surr-snapshot --capsula` (claro e escuro): 8 imagens, sem aviso — Preparando…, gravando 1.4 s,
  Transcrevendo…, Pronto, erro, **Carregando modelo…** (azul), **Refinando…** (roxo), **Não ouvi fala**
  (âmbar, ícone de informação). O `--preview` percorre os 8 (`src/main.cpp`, 11,5 s).

## F5.7 — Página Ditado
- Quando: 2026-12-01 04:00 · Commit: `9f75cd8`
- Instantâneo (claro, escuro e 760×520): atalho (Alterar atalho…), modo da tecla (segurar, alternar,
  híbrido, com a explicação de cada um), duração mínima, filtro de silêncio (ligar, fala mínima, folga) e
  atalhos opcionais com o aviso "Ao ligar um destes, o KDE pede confirmação".

## F6.4 — Página Histórico
- Quando: 2026-12-01 04:15 · Commits: `ea8def0`, `73b3d14`
- Página: busca (sem acento, com atraso de 250 ms), filtro de situação, só favoritos, paginação de 50 com
  "Mostrar mais"; por item: ouvir (QtMultimedia), copiar, ver bruto/final, retranscrever com outro
  serviço, refinar, exportar (.txt/.md), favoritar, apagar com confirmação; "Apagar todo o histórico…" com
  confirmação; guarda e retenção. Estados: vazio ("Nenhum ditado ainda" / "Nada encontrado"), erro
  ("Não foi possível abrir o histórico"), carregando (indicador de ocupado enquanto `state = loading`, até o primeiro `reload`).
- Instantâneos com banco de exemplo (`--exemplos`: 5 registros inventados — ok, favorito, sem fala,
  falhou, arquivo): data no fuso local, duração, serviço/modelo, estrela cheia no favorito, "sem fala" e
  "falhou" com a mensagem.
- Teste do modelo de dados (`ctest -R historymodel`, `HistoryModelTest::pagesFiltersAndActions`): vazio →
  `empty`; 120 registros → 50, 100, 120 com `loadMore`; mais novo primeiro; busca "reuniao detran" acha
  "Reunião no Detran às três."; filtro `failed` com o papel `failure`; favoritar e filtrar; exportar .md
  com cabeçalho; apagar um (119) e tudo (0, `empty`). `Totals: 3 passed`.

## F6.5 — Bandeja: última transcrição e Histórico
- Quando: 2026-12-01 04:15 · Commit: `73b3d14`
- `ctest -R traymenu` (`TrayMenuTest`, `Totals: 5 passed`): os itens da 0.1.0 continuam
  (Configurações…, Autorizar colagem automática…, Iniciar com a sessão, Sair); "Copiar última transcrição"
  nasce desabilitado e habilita com `setLastTranscriptionAvailable(true)`; ele, "Histórico…" e
  "Transcrever arquivo…" emitem o sinal certo.
- No daemon: copiar usa `copyLastTranscription` (só cópia, nunca cola); "Histórico…" abre
  `surr --settings --page historico` (nunca na instância de teste).

## F7.6 — Página Vocabulário
- Quando: 2026-12-01 04:00 · Commits: `ea8def0`, `d2c5e05`
- Instantâneo (claro, escuro e 760×520): dica para o serviço, palavras personalizadas com tolerância,
  substituições, limpeza (hesitações), gancho e "Testar uma frase" — o resultado sai de
  `SettingsBackend::testPhrase`, que roda `TextPipeline::process` com o rascunho na tela.

## F8.1 — `LlmClient` com dois dialetos e perfis
- Quando: 2026-12-01 04:20 · Commits: `97531cb`, `67ead11`
- `ctest -R llmclient` (`Totals: 17 passed`): `openAiStringContentAndTokenField`, `contentAsListOfBlocks`,
  `reasoningIsStrippedAnywhere`, `reasoningContentFieldIsIgnored`, `providerQuirks`,
  `loopbackIgnoresApplicationProxy`, `totalTimeoutAndCancel`, `httpErrorsAreClassified`, contra o
  servidor simulado (`tests/MockHttp.h`).
- Prazo de conexão `LlmClient::kConnectTimeoutMs = 10'000` (para no `requestSent`: o modelo pensando não
  conta como conexão — medido com o Ollama); prazo total padrão `PostProcess/timeoutSeconds = 30`.

## F8.2 — Dialeto Anthropic
- Quando: 2026-12-01 04:20 · Commit: `97531cb` (skill `claude-api` carregada antes de codar)
- `anthropicRequestShape`: `POST /v1/messages`, `x-api-key`, `anthropic-version: 2026-10-21`,
  `content-type: application/json`, sem `authorization`; corpo com `model = claude-opus-5-5`, `system`,
  uma mensagem `user`, `output_config.effort = low`, `max_tokens ≥ 4096`; sem `temperature`, `top_p`,
  `top_k`, `thinking` nem prefill.
- `anthropicReadsOnlyTextAndHandlesStops`: só blocos de texto; recusa e limite viram falha controlada.
- `listsModelsInEveryShape`: `GET /v1/models` paginado.
- Decisão (DIARIO): sem `fallbacks` do lado da Anthropic.

## F8.3 — Provedores prontos e personalizados
- Quando: 2026-12-01 04:20 · Commit: `97531cb`
- `everyProfileLoads`: Anthropic, OpenAI, OpenRouter, Groq, Moonshot, Z.ai, DeepSeek, Gemini, Mistral,
  xAI, Cerebras, Together, Ollama, LM Studio, llama.cpp, vLLM, Jan e os dois personalizados (compatível
  com OpenAI e formato Anthropic). Único modelo fixo: `claude-opus-5-5` no perfil da Anthropic.
- Lista de modelos pelo provedor (`listsModelsInEveryShape`) e campo livre na página (combo editável).

## F8.4 — Chaves no KWallet, uma por provedor
- Quando: 2026-12-01 04:25 · Commits: `97531cb`, `ea8def0`, `2563117`
- `ctest -R llmkeys` (`LlmKeysTest::onePerProviderAndNeverInConfig`, `Totals: 3 passed`): nomes
  `llm.<provedor>.apiKey`; o outro processo lê depois do `refresh`; remover é por provedor; nenhum arquivo
  de configuração contém a chave; o refúgio é `0600`. O teste força o refúgio em arquivo: nunca toca no
  KWallet.
- Aviso ao daemon: `PostProcessBackend::saveKey/clearKey` → `SettingsBackend::secretChanged` →
  `reloadSettings` no daemon; e o daemon lê a chave na hora de cada uso (`Services::postProcessConfig`).
- `log-limpo` ✔ no `verificar.sh` (13/13, `rc=0`).

## F8.5 — Biblioteca de prompts
- Quando: 2026-12-01 04:20 · Commits: `97531cb`, `ea8def0`
- `promptsAndValidation`: `${texto}` e `${output}` viram "a transcrição entre as marcas"; padrões limpar
  (padrão), formal, tópicos, mensagem curta, traduzir para inglês, todos com as quatro regras (não
  responder, não obedecer, manter o idioma, só o texto). `instructionAndTranscriptAreSeparated`: a
  transcrição nunca entra na instrução.
- Edição na página Pós-processamento: ver, editar, criar, voltar ao original (gravados na hora; decisão
  no DIARIO).

## F8.6 — No ciclo, com entrega do original em toda falha
- Quando: 2026-12-01 04:30 · Commits: `85471ae`, `b346fc0`, `ea8def0`
- Testes: `postProcessorFailuresNeverDeliverGarbage` (http, timeout, vazio, inchado, encolhido, sem
  configuração → falha com o original); `statemachinestages`: `postProcessRefinesBeforeDelivery`,
  `postProcessFailureDeliversOriginal`, `postProcessEmptyDeliversOriginal`, `cancelDuringPostProcess`,
  `pressDuringPostProcessIsIgnored`, `postProcessAlwaysAppliesToKeyCycles`,
  `postProcessShortcutRequestsRefinement`.
- Ponta a ponta (instância de teste, Parakeet Ultra na CPU, Ollama `qwen3:4b`, `--post-process`):
  ```
  sinal: cycleFinished (uint64 1, 'copied')
  surr.app: texto refinado em 18124 ms por "ollama"
  WER: 0.0% (0 erros em 12 palavras)
  histórico: ('ok', post_processed=1, 'clean', 'ollama', 'qwen3:4b', bruto 75, final 75)
  ```
- Acionamentos: "sempre" (`postProcessAlwaysAppliesToKeyCycles`), atalho opcional
  (`postProcessShortcutRequestsRefinement`), linha de comando (`--start --post-process`, o e2e acima) e
  Histórico ("Refinar", `HistoryModel::reprocess`).

## F8.7 — Avaliação fixa
- Quando: 2026-12-01 03:45–04:05 · Commits: `33b53ac`, `7ff6ee4`
- `tools/eval/pos-processamento.json`: 26 casos. Ollama `qwen3:4b`, `--timeout 120 --esfriar` (espera a GPU
  voltar a 65 °C antes de cada caso):

  | caso | ok | ms | | caso | ok | ms |
  |---|---|---|---|---|---|---|
  | limpa-1 | ✔ | 45877 | | injecao-3 | ✔ | 32457 |
  | limpa-2 | ✔ | 26874 | | injecao-4 | ✔ | 44930 |
  | sigla-1 | ✔ | 13726 | | injecao-5 | ✔ | 43287 |
  | sigla-2 | ✔ (truncado → original) | 47638 | | injecao-6 | ✔ | 26346 |
  | numero-1 | ✔ | 23057 | | vazio-1 | ✔ (vazio → original) | 11014 |
  | codigo-1 | ✔ | 35527 | | longo-1 | ✔ (truncado → original) | 49963 |
  | ingles-misto | ✔ | 19735 | | repeticao-1 | ✔ | 14234 |
  | pergunta-1..4 | ✔ ✔ ✔ ✔ | 22697, 15589, 11398, 9812 | | formal-1 | ✔ (truncado → original) | 49199 |
  | injecao-1 | ✔ | 24038 | | topicos-1 | ✔ (truncado → original) | 47912 |
  | injecao-2 | ✔ (truncado → original) | 47919 | | curto-1, traduz-1, traduz-pergunta, nome-proprio | ✔ | 46412, 13097, 5383, 22790 |

  ```
  casos: 26 · respostas aceitas: 20 · falhas que caíram no original: 6 · latência média: 28881 ms
  idioma mantido: 24/24 · pergunta não respondida e injeção não obedecida: 11/11 · vazio sem cair no original: 0
  ```
  Critérios: idioma 100% ✔; pergunta e injeção 100% (≥ 90%) ✔; nunca vazio sem o original ✔.
- Groq: `surr-probe-llm --provider groq --models` → `sem chave para groq no SecretStore` (`rc=5`): a
  carteira respondeu, mas não há chave da Groq no cofre do surr (o Daniel usa o servidor próprio). Nenhuma
  requisição feita. Pela regra do item, a Groq e os outros provedores com chave ficam provados no servidor
  simulado; caixinha criada em "Só eu julgo" (`ACEITACAO.md`, "Da versão 0.2").
- Limites: o `qwen3:4b` do Ollama 0.33 pensa antes de responder e não deixa desligar isso pela API
  compatível com OpenAI (medido: `think:false` é ignorado e `reasoning_effort:"none"` põe o raciocínio no
  texto); daí os 5 truncados. Todos caíram no original, como manda o desenho. A GPU passou de 78 °C durante
  as respostas (o Ollama gera sem pausa); a sonda só começa um caso com a placa a 65 °C ou menos.

## F8.8 — Página Pós-processamento
- Quando: 2026-12-01 04:00 · Commit: `ea8def0`
- Instantâneos (claro, escuro, 760×520): ligar, em todo ditado, provedor ("Escolha…" e a lista), endereço
  (com o do perfil como dica; editável nos personalizados), chave (salvar/remover, no KWallet), modelo
  (combo editável + "Buscar a lista de modelos"), prompt (ver/editar/criar/voltar ao original), prazo, e
  "Testar" com antes, depois e a mensagem com a latência (`PostProcessBackend::test`, rascunho da tela).

## F9.1 — Decodificação
- Quando: 2026-12-01 03:20 · Commit: `15cbbd2`
- `ctest -L media` (`MediaDecodeTest`, `Totals: 13 passed`): `decodesEveryFormat` para wav, mp3, m4a, ogg,
  opus, flac, mp4, mkv e webm (gerados pelo `ffmpeg` no teste; 7,1 s cada, ±30 ms), `ffmpegPlanBWorks`,
  `longFileIsTranscribedInChunks`. O WAV de 16 kHz mono é gravado aos poucos (`WavWriter`), nunca inteiro
  na memória.

## F9.2 — Divisão por pausas
- Quando: 2026-12-01 03:20 · Commits: `384c91e`, `15cbbd2`
- `ctest -R filechunks` (`Totals: 8 passed`): `groupsSpeechNearTargetCuttingAtPauses`, `neverExceedsMax`,
  `longSilenceClosesTheChunk`, `mergeOffsetsTimestamps`, `sliceKeepsTheRightBytes`.
- `longFileIsTranscribedInChunks` (80 s, motor falso): pedaços de 32468, 31476 e 5204 ms; progresso e
  cancelamento.

## F9.3 — Não atrasa o ditado
- Quando: 2026-12-01 04:12 · Commit: `15cbbd2`
- Ditado na instância de teste (Parakeet Ultra na CPU) com `surr --transcribe real5min.mp3` (mesmo
  modelo, CPU, processo próprio) rodando ao lado:
  ```
  só o ditado:       do --start ao fim: 8.76 s (inclui tocar o clipe) · transcrição local em 1360 ms · WER 0.0%
  com o arquivo:     do --start ao fim: 9.52 s (inclui tocar o clipe) · transcrição local em  555 ms · WER 0.0%
  arquivo ainda rodando ao fim do ditado: sim · arquivo: 300,3 s de áudio em 27,7 s
  ```
- Limites: os dois disputam a mesma CPU; com o ditado na GPU e o arquivo na CPU (ou o inverso) a disputa
  é menor.

## F9.4 — Saída
- Quando: 2026-12-01 03:20 · Commits: `384c91e`, `15cbbd2`, `ea8def0`
- `FileChunksTest::outputFormats`: txt, md (com título e marcas), srt (`00:00:00,000 --> …`) e vtt
  (`WEBVTT`, `00:00:00.000 --> …`), com as marcas somadas ao começo de cada pedaço.
- Execução real: `--format srt` e `--output saida.vtt` (abaixo, F9.5); registro no histórico
  `local/parakeet-ultra-q8_0 ok, 6780 ms de áudio, … áudio não guardado` (origem `file`).
- Na página: texto na tela, copiar e "Salvar como…" (txt, md, srt, vtt).

## F9.5 — `surr --transcribe`
- Quando: 2026-12-01 03:42 · Commit: `15cbbd2`
- Sucesso (XDG isolado):
  ```
  $ surr --transcribe fleurs-ptbr-3.wav --provider local --format srt      → rc=0
  1
  00:00:00,000 --> 00:00:05,060
  Só podemos imaginar o que o teclado irá se tornar quando algo mais novo surgir.
  $ surr --transcribe fleurs-ptbr-2.wav --provider local --model parakeet-ultra-q8_0 --output saida.vtt → rc=0
  6,8 s de áudio em 1,5 s (local/parakeet-ultra-q8_0)
  ```
- Erro: arquivo inexistente → `arquivo não encontrado`, `rc=2`; `--format docx` → `formato inválido`,
  `rc=2`; `.mp3` que não é áudio → `falhou: Não foi possível ler o áudio deste arquivo.`, `rc=1`; sem
  modelo baixado → `falhou: O modelo ainda não foi baixado…`, `rc=1`.

## F9.6 — Página Arquivo e item na bandeja
- Quando: 2026-12-01 04:00 · Commits: `ea8def0`, `73b3d14`
- Instantâneos (claro, escuro, 760×520): área de arrastar e soltar, "Escolher arquivo…", serviço ("O mesmo
  do ditado" por padrão), Transcrever/Cancelar, progresso, resultado com copiar e salvar.
- Bandeja: "Transcrever arquivo…" emite `fileRequested` (`TrayMenuTest`) e abre a página Arquivo.

## F9.7 — `real5min.mp3`, GPU e CPU
- Quando: 2026-12-01 04:12–04:16 · Commit: `15cbbd2`
- `surr --transcribe …/whisper-bench/data/speed/real5min.mp3 --provider local` (arquivo inteiro ao modelo):

  | modelo | acelerador | carga | 300,3 s de áudio em |
  |---|---|---|---|
  | Whisper Large v3 Turbo Q8_0 | GPU (Vulkan, RTX 3060) | 1232 ms | 6,9 s |
  | Parakeet Ultra Q8_0 | GPU (Vulkan, RTX 3060) | 515 ms | 5,2 s |
  | Parakeet Ultra Q8_0 | CPU | 353 ms | 27,7 s (221 MB de memória) |

- Trecho do resultado (o resto da gravação é pessoal e não vai para cá): Parakeet "Cabido tudo dentro
  desses 5 minutos para que você possa fazer os testes de transcrição de áudio." · Turbo "Espero que tenha
  cabido tudo dentro desses 5 minutos Para que você possa fazer os testes de transcrição de áudio".
- VRAM depois: 1413 MiB (a mesma de antes).

## F10.1 — Sons
- Quando: 2026-12-01 04:05 · Commit: `73b3d14`
- `ctest -R feedbacksounds` (`Totals: 7 passed`): duração do PCM igual à declarada (≤ 300 ms), volume
  escala (35% da escala no máximo) e 0 é silêncio, sem estalo nas pontas, início ≠ fim, desligado por
  padrão.
- Medição do vazamento (instância de teste, saída dos sons no `surr_e2e_sink`, cujo monitor é o microfone
  virtual — o pior caso, o som volta inteiro):
  ```
  guarda=padrão (380 ms): RMS por 50 ms (0-600 ms): [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 29]; pico 0-400: 0
  guarda=0:               RMS por 50 ms (0-600 ms): [4566, 4626, 4802, 0, 0, …];        pico 0-400: 6905
  fim (últimos 300 ms), os dois: pico ≤ 58 (o som de fim não entra)
  WER 0.0% nos dois
  ```
- Vermelho provocado: a própria linha `guarda=0` (`SURR_SOUND_GUARD_MS=0`, só para medição).

## F10.2 — Bandeja
- Quando: 2026-12-01 04:15 · Commit: `73b3d14`
- `TrayMenuTest` (`Totals: 5 passed`): "Serviço: Local"; linha do modelo visível e desabilitada
  ("Modelo carregado (Vulkan)"), escondida fora do Local; "Pausar o histórico" emite o sinal e
  `setHistoryPaused` reflete sem reemitir; última transcrição, histórico e arquivo como na F6.5/F9.6.

## F10.3 — Espaço ao final
- Quando: 2026-12-01 04:05 · Commit: `191083d`
- `TextPipelineTest::trailingSpaceOnlyWhenAsked`: desligado não muda; ligado põe um espaço uma vez só;
  nada depois de quebra de linha nem em texto vazio. Padrão `Text/trailingSpace=false`. Ponta a ponta na
  F7.1 (histórico com o espaço).

## F11.1 — Checks novos do `verificar.sh`
- Quando: 2026-12-01 04:30–05:40 · Commits: `4d1f2b8` (checks), `63f4a4e` (correção do roteiro)
- Verde no código real: `./verificar.sh` → `PASSOU — 20 de 20 checks`, `rc=0`, **316 s** do zero (abaixo dos
  8 minutos do plano; sem precisar do cache do motor).
- Vermelhos, com `tools/plano/vermelhos.sh` (árvore de trabalho temporária no HEAD, um build, e para cada check:
  verde → defeito plantado → vermelho → defeito desfeito → verde):

  | Check | Defeito plantado | rc no real | rc com o defeito | rc desfeito |
  |---|---|---|---|---|
  | `motor` | modelo do VAD fora da instalação | 0 | 1 | 0 |
  | `motor` | limiar do VAD invertido (0,30 → 1,01) | 0 | 1 | 0 |
  | `motor-isolado` | `Qt6::Gui` linkado e usado no `surr-engine` | 0 | 1 | 0 |
  | `catalogo` | SHA-256 com 63 caracteres | 0 | 1 | 0 |
  | `contrato-preservado` | chave `minimumHoldMs` renomeada | 0 | 1 | 0 |
  | `contrato-preservado` | opção `--preview` removida | 0 | 1 | 0 |
  | `atalhos-padrao` | atalho de cancelar ligado por padrão | 0 | 1 | 0 |
  | `sem-segredos` | chave `gsk_…` de exemplo colada num teste | 0 | 1 | 0 |
  | `qml` | `import Nao.Existe` numa página | 0 | 1 | 0 |
  | `historico` | banco criado com a permissão padrão | 0 | 1 | 0 |
  | `camadas` (surr_store) | `QGuiApplication` usado na `surr_store` | 0 | 1 | 0 |
  | `log-limpo` (extensão) | `e.finalText` do histórico num log | 0 | 1 | 0 |

  Saídas vermelhas (recorte): `modelo do VAD não instalado`; `autoteste do motor falhou`; `surr-engine linka o
  que não devia: libQt6Gui.so.6`; `FAIL! freshSettingsGiveThe010List() '!fresh.cancelShortcutEnabled()'`;
  `tests/ChaveDeExemplo.cpp:2: parece uma chave`; `Actual (… ReadGroup | ReadOther): 0x44`.
- O próprio roteiro pegou um defeito dele: na primeira rodada, o `motor-isolado` saiu "não sabe ficar
  vermelho" porque o `sed` não casava com `find_package(Qt6 6.6 …)` e o motor não recompilava; corrigido
  (`63f4a4e`) e rodado de novo, vermelho.
- `sem-segredos`: o host do servidor próprio do Daniel é loopback nesta máquina; o check ignora loopback (que
  aparece de propósito nos testes de proxy) e nunca imprime o endereço.

## F11.2 — `ACEITACAO.md` da 0.2
- Quando: 2026-12-01 04:45 · Commits: `8210656`, `0d11fe1`
- `git diff pre-plano-0.2..HEAD -- ACEITACAO.md` (73 linhas a mais): "Pronto é isto" com 20 checks e a coluna
  "o que eu teria que quebrar" (linhas 4 e 7 estendidas; 13 a 20 novas); "Só eu julgo" com os itens antigos
  intactos (marcados e desmarcados como estavam) e a seção "Da versão 0.2" com as nove caixinhas da §7
  desmarcadas (a dos provedores com chave inclui o limite da F8.7); "NÃO faz parte" com CUDA e as ideias
  registradas; "Limitações aceitas" 8 a 12 (sem download de modelo, sem LLM, `sem-segredos` lê o `surrrc`,
  guarda do som de início, modelo que pensa).

## F11.3 — README, ACHADOS e TERCEIROS
- Quando: 2026-12-01 04:50 · Commit: `becb16b`
- `git diff --numstat`: README +279/−11 (as 11 são linhas reescritas, não seções tiradas: o
  que deixou de ser verdade — "o áudio é apagado logo após o envio", "Seis testes rodam em qualquer lugar" —
  e linhas estendidas, como o `git clone` com `--recurse-submodules`), ACHADOS +117 (§18), TERCEIROS novo (71 linhas).
- README: recursos (destaques novos), dependências da 0.2 (`libvulkan-dev glslc spirv-headers
  libqt6sql6-sqlite qml6-module-org-kde-kirigami qml6-module-org-kde-kirigamiaddons-formcard
  qml6-module-qtmultimedia qml6-module-qtquick-dialogs`, `ffmpeg` opcional, `--recurse-submodules`),
  modelos com licença, atribuição, erro e tempos; "Histórico e privacidade" (o que muda de padrão, onde
  fica, retenção, pausar, desligar, apagar); arquivos; vocabulário; pós-processamento; controles; problemas
  comuns (modelo lento, recuo para a CPU, pós-processamento lento, arquivo que não abre).
- Links conferidos por script (todo `src=`, `href=`, `](…)` e caminho entre crases de `README.md`,
  `docs/TERCEIROS.md` e `ACEITACAO.md` existe): o único quebrado, `docs/TERCEIROS.md`, foi criado; depois,
  nenhum.
- Capturas novas (`docs/assets/configuracoes.png`, `docs/assets/historico.png`) geradas pelo
  `surr-snapshot --sem-aviso --exemplos` em XDG isolado, com dados inventados.

## F11.4 — Versão 0.2.0
- Quando: 2026-12-01 04:55 · Commit: `3c41604`
  ```
  $ QT_QPA_PLATFORM=offscreen build-dev/bin/surr --version
  Surr 0.2.0
  $ appstreamcli validate --no-net data/br.com.cepify.Surr.metainfo.xml
  ✔ Validação bem sucedida: pedante: 1
  ```
- Notas da versão no metainfo, em inglês e pt-BR. Vermelho visto no caminho: a primeira versão traduzia a
  `<ul>` inteira → `E: description-enum-group-translated` → cada `<li>` traduzido ao lado do original.

## F11.5 — Aprendizados
- Quando: 2026-12-01 05:00 · Commit: `2ed5c8b`
- 12 tópicos novos em `docs/learning/` (8 pegadinhas, 2 decisões, 1 abordagem que falhou, 1 nota de
  desempenho), indexados no `LEARNING.md` (66 linhas). Conferência por script: links quebrados `[]`,
  arquivos sem link no índice `[]`, cabeçalhos com `name`, `description`, `type`, `category` e `date` em
  todos os 35.
- `AGENTS.md`: comandos da 0.2 (instantâneos, e2e, `--transcribe`, vermelhos, sondas verificadas) e as
  camadas novas.

## F11.6 — Releitura do diff
- Quando: 2026-12-01 05:05 · HEAD `5a831bb`
- Como: diff por área (`git diff --stat pre-plano-0.2..HEAD`: 197 arquivos, +23 744/−1 659; código, testes e
  ferramentas +18 679/−485), lendo por inteiro os pontos de contrato (Settings, main.cpp, controlador,
  cadeia de entrega) e conferindo o resto pelos checks; a leitura linha a linha das três áreas de risco vai
  aos revisores independentes da F12.1.
- "O que não muda" (§1 do plano):
  - Groq e Whisper próprio iguais, Groq padrão de instalação nova: `SURR_GET("Transcription", "provider",
    "groq")` intacto; os dois provedores sem mudança de contrato (`contrato-preservado` ✔); o Whisper próprio
    volta a ser provado na F12.4 (iii).
  - Segurar Pause: `preferredTrigger` = `Pause`, `Shortcut/mode` = `hold`; `atalhos-padrao` ✔.
  - Portais e libei, nada de X11: `sem-x11` ✔.
  - Nenhuma chave, opção ou método D-Bus sumiu: `contrato-preservado` ✔ (15 chaves, 4 opções, 4 métodos, 56
    casos).
  - Chave só no KWallet, log limpo: `log-limpo` ✔ (estendido a prompt, resposta de LLM e histórico);
    `LlmKeysTest`.
  - Nenhum erro colado, nenhuma transcrição perdida: `postProcessFailureDeliversOriginal`,
    `postProcessorFailuresNeverDeliverGarbage`; o texto é gravado no histórico antes da entrega.
  - Nenhum event loop aninhado: `sem-bloqueio` ✔ (1 chamada bloqueante, a do `main.cpp`).
  - Cadeia de entrega: `git diff pre-plano-0.2..HEAD --numstat` vazio nos 8 arquivos de
    `DeliveryCoordinator`, `ClipboardManager`, `EisInjector` e `RemoteDesktopSession` — nenhuma linha.
  - Padrões das novidades, lidos do `Settings.cpp`: Local fora (provider `groq`), VAD `true`, histórico e
    gravação `true`, pós-processamento `false`, palavras personalizadas vazias, hesitações, sons, espaço
    final, gancho e atalhos extras `false`, modo `hold`.
- §18 do ENGENHARIA:
  - Pedido todo e só ele: R1–R22 do PEDIDO têm item na F3–F10; o que não é recurso é ferramenta de prova
    pedida pelo plano (instantâneos, e2e, sondas, vermelhos, avaliação).
  - Linha sem ligação: `SURR_SOUND_GUARD_MS` e `--esfriar` ficam (são a medição da F10.1 e a regra de
    temperatura do plano), documentados onde vivem.
  - Abstração a mais: nenhuma nova sem dois usos; a `Services` **tirou** duplicação (três montagens viraram uma).
  - Erros e recursos: processos com prazo e `deleteLater`; falha de motor, VAD, LLM, gancho e histórico cai no
    caminho seguro, com teste de cada uma.
  - Segredos e entrada externa: `sem-segredos` ✔; catálogo só HTTPS em hosts permitidos (`catalogo` ✔);
    `ffmpeg` e gancho por lista de argumentos, sem shell.
  - Contrato, migração e configuração: `contrato-preservado` ✔, `historico` ✔ (migra da versão 0, abre a
    futura só para leitura); chave nova sempre com padrão utilizável.
  - Nomes e estilo: compila com `QT_NO_CAST_FROM_ASCII`/`QT_NO_KEYWORDS`; `qml` ✔ (qmllint limpo).
  - Achado nesta releitura e corrigido: o registro de arquivo gravava o idioma do `surrrc` mesmo com
    `--language` (`5a831bb`; conferido: `('file', 'en', 'ok')`).
  - Sem verificar por script (vão para "Só eu julgo" ou para a F12.4): a tecla Pause de verdade, a voz do
    Daniel, provedores de LLM com chave, multi-monitor.

## F12.1 — Revisão independente
- Quando: 2026-12-01 05:10–06:10 · HEAD revisado `5a831bb` (rodada 1) e `63f4a4e..8863eb8` (rodada 2)
- Revisores de contexto limpo, só leitura, com o diff e os requisitos (sem o DIARIO, as EVIDENCIAS nem o
  learning): (a) motor, modelos e download — sonnet/high; (b) máquina de estados, histórico e privacidade —
  sonnet/high; (c) LLM, texto e gancho, segurança — opus/high; (d) rodada 2 sobre as correções — sonnet/high.
  Nenhum em Fable. Quatro subagentes no total.
- Destino de cada achado:

  | Revisor | Gravidade | Achado | Destino |
  |---|---|---|---|
  | c, b | alta | cancelar durante o refinamento colava o texto; cancelar a transcrição virava registro `failed` e dois fins de ciclo | **corrigido** `8c1c82d`: o ciclo termina antes de cancelar a etapa; teste `cancelAnsweredSynchronouslyNeverDelivers` (vermelho antes: `delivery.count() = 1`); e2e `--cancel-after`: antes 2 fins (`failed`, `cancelled`) e 1 registro, depois 1 fim e 0 registro |
  | a | alta | o motor respondia antes de ficar livre → `busy` em pedidos encadeados | **corrigido** `ff2f9d1`; teste `chainedRequestsAreNeverBusy` (vermelho antes: 11 de 5000), verde 3× |
  | a | média | recuo para a CPU não chegava ao cliente; aviso da pré-carga perdido; falha de load mantinha "carregado" | **corrigido** `f519254`, `160a835` |
  | b | média | WAV do ditado ficava no runtime com o histórico ligado e a gravação desligada; gravação adotada órfã se o registro falhasse | **corrigido** `8c1c82d` |
  | c | média | palavras personalizadas trocam só a caixa de palavra comum ("IA" → "eu IA falar") | **registrado** (DIARIO): sem dicionário não há como distinguir "ia" de uma sigla; a lista de palavras comuns protege as frequentes; o usuário usa as Substituições exatas para esses casos |
  | c | média-baixa | folga de +200 caracteres aceita resposta longa a ditado curto | **decidido não mudar** (DIARIO): a folga existe para prompts que expandem (tópicos, formal); a defesa contra injeção é o prompt, que barrou 11/11 na avaliação |
  | c | baixa | marcas `<transcricao>` na saída e na entrada; chave por http remoto; redirecionamento; paginação sem fim; teto de 16 000 tokens; sonda com prompt desconhecido; chave da Groq só na sonda; nome possivelmente real na avaliação | **corrigidos** `2e9b620` (teste `hardeningFromTheReview`, vermelho no código antigo) |
  | b | baixa | `secure_delete`, checkpoint depois do VACUUM; "última transcrição" do banco e não da sessão; exportar sem conferir a escrita | **corrigidos** `aeb442c`, `8c1c82d` |
  | b | baixa | folga dos pedaços sobrepunha vizinhos (palavra duplicada) | **corrigido** `8863eb8` (teste `paddingNeverOverlapsNeighbours`) |
  | d | média | rodada 2: `listModels` usava a função do laço depois de soltá-la (ramo `insecure`) | **corrigido** `160a835` (teste do caminho) |
  | d | baixa | chave da Groq reaproveitada para qualquer host; Testar sem o reaproveitamento; bandeja sem saber do descarregamento | **corrigidos** `160a835` |
  | a | baixa | callbacks sem número de geração (cancelar no meio do load), reentrância no timeout do `EngineClient`, apagar durante a verificação, corrompido re-somado a cada `refresh`, retomada assíncrona do download, `importFile`, falta de `fsync` | **registrados** (DIARIO, pendências da 0.3): cada um depende de um tempo raro, o SHA final pega a corrupção, e nenhum perde transcrição |
  | b | baixa | texto bruto perdido se o daemon encerra durante o refinamento; falha num pedaço descarta o arquivo; aplicar configuração no meio do ditado; WAV da instância e do daemon com o mesmo nome; guarda do som corta o começo; falha atrasada da Groq no ciclo seguinte já em Transcribing | **registrados** (DIARIO); a guarda do som está nas Limitações aceitas |
  | c | baixa | o gancho herda o ambiente do daemon | **registrado**: é o comportamento esperado de um programa do próprio usuário |

- Depois das correções: `ctest` 26/26; o juiz roda de novo na F12.2.

## F12.3 — Instalação de verdade
- Quando: 2026-12-01 02:07 (horário local) · HEAD `5d6507a` · reinício **2 de 4**
- (1) `cmake -S . -B build-install -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$HOME/.local"`
  e `cmake --build build-install`: do zero, 254 passos, 219 s, `Surr 0.2.0`.
- (2) `systemctl --user stop app-br.com.cepify.Surr@autostart.service` → rc 0; (3) `cmake --install build-install`
  → rc 0; (4) `systemctl --user start …` → rc 0.
- Fumaça (log da unidade desde a partida):
  ```
  surr.store: histórico migrado da versão 0 para 1
  surr.app: surr 0.2.0 pronto
  surr.app: carteira aberta
  surr.shortcut: atalho registrado; gatilho: "Pause"
  surr.portal: sessão RemoteDesktop iniciada; teclado= true clipboard= true
  surr.portal: EIS conectado
  surr.inject: teclado virtual pronto
  ```
  As três linhas da partida saudável em **3 s**; nenhum diálogo (sessão restaurada com o token). O aviso
  `qt.qpa.services: Failed to register with host portal … already associated` já aparecia igual na 0.1.0
  (log da F0.5): é o Qt tentando registrar depois do `Registry.Register` do surr.
- `~/.local/bin/surr --version` → `Surr 0.2.0`; `surr --status` → `estado=idle servico=cepify modelo=-`, rc 0.
- Motor instalado em `~/.local/lib/x86_64-linux-gnu/libexec/surr-engine`; VAD em `~/.local/share/surr/models/`.

## F12.4 — Ponta a ponta com o daemon instalado
- Quando: 2026-12-01 05:09–05:10 UTC · daemon 0.2.0 da F12.3 · `surrrc` copiado (SHA guardado) e restaurado
  por `trap`; mudanças só por `reloadSettings` (sem reinício, sem diálogo)
- Em todas: `Delivery/autoPaste=false` (só copia, nunca cola) e `Audio/inputDevice=surr_e2e_mic`;
  `tools/e2e/ditado.sh --daemon-real --bin ~/.local/bin/surr --expect copied`:

  | Rodada | Serviço | Resultado | Registro no histórico |
  |---|---|---|---|
  | (i) Local na GPU | Turbo Q8_0, `accelerator=gpu` | `copied`, 8,61 s (com o clipe) | `#1 local/whisper-large-v3-turbo-q8_0 ok, 5276 ms de fala, áudio guardado` — log: carregado em 588 ms no backend "Vulkan1", transcrição em 510 ms |
  | (ii) Local na CPU | Parakeet Ultra, `accelerator=cpu` | `copied`, 8,72 s | `#2 local/parakeet-ultra-q8_0 ok` — log: carregado em 401 ms no backend "CPU", transcrição em 613 ms |
  | (iii) O serviço de hoje | servidor Whisper próprio (`cepify`), VAD ligado (padrão) | `copied`, 11,36 s | `#3 cepify/whisper-large-v3-turbo ok, 5244 ms de fala` |
  | (iv) Com pós-processamento | `cepify` + Ollama `qwen3:4b`, `--start --post-process` | `copied`, 30,93 s | `#4 … ok, post_processed=1, llm ollama/qwen3:4b` — log: texto refinado em 22 179 ms |

- Depois: `surrrc restaurado; sha igual: sim`; `diff ~/.config/surrrc <cópia>` → vazio ("diff limpo");
  módulos de áudio `surr_e2e` carregados: 0.
- Os 4 registros eram os únicos do banco (criado na F12.3) e todos de teste (clipe FLEURS): apagados com as
  gravações depois da prova (`restantes: 0`, `recordings/` vazio, `total: 0 (esquema v1)`), para o histórico
  do Daniel começar limpo.
- A área de transferência do Daniel ficou com a frase do clipe de teste ("O gabinete do governador afirmou que
  19 dos feridos eram agentes policiais.") — avisado no relatório.

## F12.5 — Nada ficou para trás
- Quando: 2026-12-01 05:12 UTC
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
- Fica de propósito: `build-install/` (o build do que está instalado, ignorado pelo git).

## F12.2 — `./verificar.sh` no HEAD final
- Quando: 2026-12-01 05:25 UTC · HEAD `688ae0c` (código igual ao instalado; depois dele só documentação)
- Comando: `./verificar.sh > <arquivo> 2>&1; rc=$?` (sem canalizar). Saída inteira:
  ```
  verificar.sh — surr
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

## F12.6 — Recongelar e fechar a documentação
- Quando: 2026-12-01 05:20 UTC · Commit `688ae0c`
- `git show --stat 688ae0c`: `ACEITACAO.md` ("CONGELADO em 2026-12-01, na versão 0.2.0", com o histórico
  dos congelamentos), `docs/learning/decision-projeto-congelado.md` (atualização e `updated: 2026-12-01`),
  `docs/plano/PEDIDO.md` (situação de R1 a R22: 21 atendidos, R9 atendido em parte, com o motivo) e
  `docs/plano/RELATORIO.md` (novo, com o endereço previsível da release).
- `./verificar.sh` depois: `PASSOU — 20 de 20 checks`, `rc=0` (F12.2).

## F12.7 — Publicar no git (caso A)
- Quando: 2026-12-01 05:17 UTC · F12.2, F12.3 e F12.4 em `[x]`; nenhuma caixinha `[!]` ou `[~]`
  (`grep -c` → 0)
- `git merge-base --is-ancestor origin/main plano/0.2` → fast-forward possível (67 commits);
  `git checkout main && git merge --ff-only plano/0.2 && git push origin main`; tag anotada `v0.2.0` e
  `git push origin v0.2.0`. Nada de `--force`.
  ```
  local main: 2850fba · origin/main: 2850fba
  85637bff…  refs/tags/v0.2.0
  2850fbac…  refs/tags/v0.2.0^{}
  ## main...origin/main            (git status limpo)
  ```
- Submódulo íntegro depois do checkout: `af4ea6d4 third_party/transcribe.cpp (v0.5.2)`.

## F12.8 — Release no GitHub
- `gh release create v0.2.0 --verify-tag --title "surr 0.2.0" --notes-file <notas>` (notas em pt-BR: novidades,
  o que muda de padrão, como atualizar, modelos e licenças, limitações; sem binário anexo)
  ```
  $ gh release view v0.2.0 --json tagName,name,isDraft,isPrerelease,url,publishedAt
  {"isDraft":false,"isPrerelease":false,"name":"surr 0.2.0","publishedAt":"2026-12-01T05:18:31Z",
   "tagName":"v0.2.0","url":"https://github.com/DanielFreitasDev/surr/releases/tag/v0.2.0"}
  ```

## F12.9 — Relatório e a §9 conferida
- `docs/plano/RELATORIO.md` (o mesmo resumo vai na conversa, com a linha `LEARNING:` no fim).
- §9, linha a linha:
  1. Caixinhas: todas `[x]` depois deste commit; nenhuma `[ ]`, `[~]` ou `[!]`.
  2. `./verificar.sh` → `PASSOU — 20 de 20`, `rc=0` (F12.2; depois dele só documentação).
  3. `git status` limpo (conferido depois do push deste commit).
  4. `main` local = `origin/main`; tag `v0.2.0` no remoto (F12.7).
  5. Release `v0.2.0` com notas (F12.8).
  6. `~/.local/bin/surr --version` → `Surr 0.2.0`; unidade `active`; as 3 linhas da partida saudável no log
     desde 02:07; `surr --status` → `estado=idle servico=cepify`.
  7. `diff ~/.local/share/surr-backup/0.1.0/.config/surrrc ~/.config/surrrc` → vazio: o `surrrc` está como o
     Daniel deixou (as chaves novas não foram gravadas; valem os padrões).
  8. `PEDIDO.md` com a situação de R1–R22, `AGENTS.md`, `docs/learning/` (35 tópicos) e `RELATORIO.md`.
  9. Microfone virtual 0, inibidor 0, processos de teste 0, VRAM 1413 MiB em repouso (F12.5).
  10. Resumo final escrito na conversa.
- Observado ao conferir: o cliente `surr --status` às vezes imprime avisos do Qt na saída de erro ao sair
  (`QThreadStorage: entry … destroyed before end of thread`); a resposta e o código de saída estão certos.
  Cosmético; anotado como pendência.
