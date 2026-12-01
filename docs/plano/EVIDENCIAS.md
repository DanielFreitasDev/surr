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
