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
