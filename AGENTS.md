# surr — ditado por voz push-to-talk para o KDE Plasma 6 no Wayland

Segure a tecla (Pause), fale, solte: o áudio vai para uma transcrição (na
Nuvem, um provedor do catálogo à escolha desde a 0.8: Groq, OpenAI,
OpenRouter, Deepgram, um servidor próprio…; ou, desde a 0.2, um modelo local no
`surr-engine`), o texto volta, é copiado e colado onde o cursor estava. No Wayland o compositor é dono do teclado e da área de
transferência: o ferramental de X11 (`xdotool`, XTest, `ydotool`,
`/dev/uinput`) **falha em silêncio**, por isso toda entrada e saída passa por
portais XDG (`GlobalShortcuts`, `RemoteDesktop`, `Clipboard`) e pela libei.

Leituras de apoio: `README.md` (uso, instalação), `docs/ARQUITETURA.md` (o que
não é óbvio, explicado por inteiro), `docs/ACHADOS-DO-AMBIENTE.md` (medições
brutas que justificam as decisões) e `docs/design/SISTEMA-VISUAL.md` (cor,
sombra, tipo, ritmo e movimento da janela e da cápsula, com valores e porquês).

## Comandos

Na raiz do repositório. Verificados em 2026-11-30 salvo indicação.

- Configurar e compilar (desenvolvimento, prefixo temporário — nunca troca o
  binário em uso):
  `cmake -S . -B build-dev -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$XDG_RUNTIME_DIR/surr-plano/prefixo"`
  e `cmake --build build-dev`.
- Testar: `QT_QPA_PLATFORM=offscreen ctest --test-dir build-dev --output-on-failure --timeout 120`
  (o teste `settings` linka `Qt6::Gui` e precisa do `offscreen` sem sessão).
- Gerar o `.deb` no Kubuntu 26.04: `dpkg-buildpackage -b -us -uc` com as
  dependências de `debian/control`. Validação em instalação limpa, origem dos
  binários e publicação estão em [docs/EMPACOTAMENTO.md](docs/EMPACOTAMENTO.md).
  Release nova sai como pré-release (`gh release create v<versão> --prerelease …`):
  o workflow a promove a mais nova só depois de anexar o pacote e as
  assinaturas (desde a 0.9.2; check `atualizacao`).
- Juiz do "pronto": `out=$(mktemp "$XDG_RUNTIME_DIR/verificar.XXXXXX"); ./verificar.sh > "$out" 2>&1; rc=$?`
  (arquivo só seu: outra sessão pode rodar o juiz em outro checkout ao mesmo tempo).
  **Nunca canalize** o script: no zsh o `PIPESTATUS` não existe e o veredito some.
  São 25 checks, ~6 min do zero (verificado em 2026-12-03). Nesta máquina o
  `/tmp` é memória: rode com `TMPDIR=~/.cache/surr-verificar-tmp
  CMAKE_BUILD_PARALLEL_LEVEL=12` (`docs/learning/gotcha-tmp-em-memoria-e-build-paralelo.md`).
  Check novo se prova
  vermelho com `tools/plano/vermelhos.sh` (árvore de trabalho temporária).
- Instantâneos da janela e da cápsula, sem tela, em XDG isolado e sem D-Bus:
  `build-dev/bin/surr-snapshot <pasta> [--tema escuro] [--tamanho 760x520] [--paginas a,b] [--exemplos] [--capsula] [--tema-capsula claro] [--estilos a,b] [--sem-aviso] [--atalho Pause] [--segurar MS] [--surrrc ARQUIVO]`
  (verificado em 2026-12-01; `--surrrc`, que semeia a configuração isolada com
  uma cópia, em 2026-12-03). Sai 1 se o QML avisar qualquer coisa. Desenha por
  software; para ver os efeitos de GPU (vidro, brilho), o mesmo comando dentro
  de `xvfb-run -a -s "-screen 0 1920x1200x24" env QT_QPA_PLATFORM=xcb …`
  (verificado em 2026-12-01). `--capsula` percorre todo estilo do catálogo.
- Laboratório de estilos da cápsula, sem compilar (lê o QML do fonte, salva
  PNG de cada fase na pasta atual, reprova qualquer aviso):
  `QT_QPA_PLATFORM=offscreen /usr/lib/qt6/bin/qmltestrunner -input tools/capsulas/tst_laboratorio.qml [Laboratorio::test_estilo:<id>]`
  (verificado em 2026-12-01; GPU com o mesmo `xvfb-run … QT_QPA_PLATFORM=xcb`).
- Experimentar um estilo na tela, sem mudar o surrrc:
  `surr --preview --capsule-style neon [--capsule-color '#1fd1c1'] [--capsule-size large] [--capsule-position top] [--capsule-theme light]`
  (verificado no Xvfb em 2026-12-01; a pergunta ao KWin precisa do barramento
  da sessão, sem ele a cápsula nunca aparece).
- Ver a janela com a sombra e o desfoque do KWin sem tocar na sessão: num KWin
  aninhado, `tools/design/kwin-aninhado.sh [--escala 2] -- <roteiro>`. As
  imagens do README saem de `tools/design/readme.sh <pasta>` (os dois temas,
  escala 2, 1 min 18 s; verificado em 2026-12-02): olhe e só então copie para
  `docs/assets/`. Retrato, medida e mesa de luz: `tools/design/README.md`.
- Ajudante root da atualização (0.9) de ponta a ponta, como root, num Ubuntu
  26.04 descartável com apt e dpkg de verdade (pacotes falsos, chave
  descartável, 16 cenários; precisa do alvo `surr-update-helper-e2e`):
  `tools/atualizacao/e2e-ajudante.sh [build-dev]` (verificado em 2026-12-03).
  Numa rede só com proxy, o contêiner sai pelo `https_proxy`
  (`docs/learning/gotcha-docker-so-sai-pelo-proxy.md`).
- Ditado de ponta a ponta sem humano e sem tocar no surr em uso:
  `tools/e2e/ditado.sh --bin build-dev/bin/surr --provider local --model parakeet-ultra-q8_0 --accelerator cpu`
  (instância isolada, microfone virtual; verificado em 2026-12-01). Na nuvem,
  sem chave nenhuma: `--provider custom --set Transcription.custom/baseUrl=http://127.0.0.1:<porta>
  --set Transcription.custom/model=<id>` contra um servidor falso local
  (verificado em 2026-12-03). A instância guarda chave só em arquivo próprio:
  provedor com chave se prova pela linha de comando (item Arquivo, abaixo).
- Botão "Baixar e instalar no Ollama" de ponta a ponta, sem tela e sem tocar
  no Ollama em uso (Ollama e surr isolados, pedido pelo D-Bus; baixa 3,35 GB
  do Hugging Face): `tools/e2e/modelo-pos.sh --pasta ~/.cache [--eval]`
  (verificado em 2026-12-02). A receita do Hub contra o `Modelfile`, 129 casos:
  `tools/ajuste-fino/publicacao/confere-ollama.sh [--hf Daniel178452/surr-ditado-e2b]`
  (verificado em 2026-12-02). Teste de receita sempre em Ollama isolado: o
  `ollama rm` de um nome descarrega o modelo em uso do mesmo arquivo.
- Cópias e páginas no Hugging Face: `tools/espelho-hf/README.md`; a página do
  modelo do surr: `tools/ajuste-fino/README.md` §8. Antes de publicar, valide
  no Hub e capture a página (`docs/learning/gotcha-paginas-do-hugging-face.md`).
- Arquivo: `build-dev/bin/surr --transcribe <arquivo> [--output x.srt] [--provider local|<id do catálogo>] [--model <id>]`
  — rode com `XDG_DATA_HOME` temporário, senão o registro vai para o histórico real.
  Usa as chaves do KWallet, inclusive a emprestada do Pós-processamento; é o
  jeito de provar um provedor da nuvem com chamada real, nos clipes de
  `tests/fixtures/audio/` (verificado em 2026-12-03 na Groq e no servidor próprio).
- Instalar de verdade (troca o daemon em uso): build próprio com
  `-DCMAKE_INSTALL_PREFIX="$HOME/.local"`, daemon parado durante o
  `cmake --install`. **Instalar é requisito**: o `Registry.Register` do portal só
  resolve o app-id com o `.desktop` instalado e `Exec` absoluto.
  Desde 2026-12-02, o daemon desta máquina vem do `.deb` (`/usr/bin/surr`):
  atualize com `sudo apt install ./surr_<versão>-1_amd64.deb` e reinicie a
  unidade. Um `cmake --install` em `~/.local` passaria a valer no terminal e
  no menu, mas o autostart seguiria no pacote
  (`docs/learning/gotcha-migrar-do-local-para-o-pacote.md`). Em 2026-12-03, o
  daemon em uso estava de novo em `~/.local/bin/surr` (0.7.0, `cmake --install`;
  o `.deb` não estava instalado): antes de atualizar, confira com
  `readlink /proc/$(pgrep -x surr | head -1)/exe`.
- Reiniciar o daemon: `systemctl --user restart app-br.com.cepify.Surr@autostart.service`;
  log: `journalctl --user -u 'app-br.com.cepify.Surr@autostart.service' -n 50 -o cat`.
  Partida saudável: `atalho registrado`, `sessão RemoteDesktop iniciada`, `EIS conectado`.
- Depurar (não verificado nesta sessão): `QT_LOGGING_RULES="surr.*.debug=true" surr`;
  categorias `surr.app`, `.audio`, `.net`, `.portal`, `.shortcut`, `.inject`, `.ui`.
- Sondas (não verificadas nesta sessão): `surr --preview`, `build-dev/bin/surr-probe`,
  `surr-probe-audio`, `surr-probe-transcribe <wav> [groq|cepify|local]`.
  Verificadas em 2026-12-01: `surr-probe-models`, `surr-probe-history` (não cria
  banco), `surr-probe-llm --provider ollama --model gemma4:12b-it-qat --text "…"`,
  `surr-engine --devices`.
  `surr-probe-paste` **injeta teclas**: só com humano presente.
- Medir um LLM do pós-processamento pelo caminho do surr (53 casos do Ditado
  natural, o método da tabela do README; verificado em 2026-12-01):
  `build-dev/bin/surr-probe-llm --provider ollama --model <modelo> --eval tools/eval/ditado.json --mostrar --esfriar --timeout 30`.
  A campanha inteira (proxy, rodadas, ditado longo, nuvem), com scripts e
  dados brutos: `tools/bancada-llm/README.md`; a máquina, na ACHADOS §20.
  Trocou a sugestão? `modelHint` do perfil, README e
  `docs/learning/performance-llm-local-no-pos-processamento.md` mudam juntos.
- Ajuste fino do LLM do pós-processamento (Gemma 4 E2B: dados, treino na RTX
  3060, GGUF para o Ollama, medição): `tools/ajuste-fino/README.md`
  (verificado em 2026-12-02). Ambiente, dados e modelos ficam fora do git, em
  `~/.local/share/surr-ajuste-fino/`; o treino tira o gemma4:12b da placa.
  Nenhum texto do Claude entra nos dados
  (`docs/learning/decision-ajuste-fino-sem-dados-do-claude.md`), e o
  `tools/eval/ditado-teste.json` só se mede no candidato final, uma vez.
- Nunca use `pgrep -f`/`pkill -f`: casam o próprio shell e o matam. Use
  `pgrep -x surr` e mate por PID. Dois processos `surr` é normal (daemon + janela).

## Convenções e restrições

- **Language: English everywhere, by the owner's decision (2026-12-06).**
  surr is a public project aimed at an international audience, and English
  reaches the most people. Code, identifiers, comments, log messages, scripts,
  tests, build files, docs, commit messages and PR descriptions are written in
  US English. User-facing text is the only planned exception: it becomes
  translatable. Data that is Portuguese by nature stays as is: the pt-BR
  dictation datasets and measurements in `tools/eval/`, `tools/bancada-llm/`
  and `tests/fixtures/`.
- O comentário explica o **porquê**, citando a medição que o motivou. Descobriu
  o motivo de algo: comentário junto do código e tópico em `docs/learning/`.
- Namespace `surr::`; PIMPL (`struct Private`) nas classes de peso;
  `Q_SIGNALS`/`Q_SLOTS` (`QT_NO_KEYWORDS`); `QStringLiteral`/`QLatin1String`,
  nunca literal cru (`QT_NO_CAST_FROM_ASCII`).
- `Settings` lê e grava pelas macros `SURR_GET`/`SURR_SET`; chave nova precisa de
  padrão utilizável sem abrir as configurações. Nenhuma chave existente é
  renomeada ou removida (check `contrato-preservado`).
- **Camadas impostas pelo linker:** `surr_core` linka só `Qt6::Core` e
  `Qt6::Network`; `surr_store` (histórico), só `Qt6::Core` e `Qt6::Sql`; o
  motor (`engine/`, processo `surr-engine`) mora fora de `src/` e não linka GUI
  nem D-Bus (checks `camadas` e `motor-isolado`). Não puxe DBus, Gui ou Multimedia para ela "para resolver um
  include": é o que mantém a suíte rodando sem sessão gráfica.
- **Nenhum event loop aninhado na thread principal do daemon.** Portal e KWallet
  são assíncronos; um bloqueio reordena `Activated`/`Deactivated` e quebra o
  push-to-talk. Exceção única: o `Registry.Register` do `main.cpp`.
- **`restore_token` é de uso único** e mora no KWallet; cada `Start` devolve um
  novo, que precisa ser gravado.
- **Dois processos de propósito:** daemon (cápsula em layer-shell, bandeja) e
  `surr --settings`, falando por D-Bus em `/Control`. `useLayerShell()` é variável
  de ambiente: o `--settings` faz `qunsetenv`.
- **A janela de configurações não tem a moldura do sistema:** a faixa de título,
  os botões de janela e as bordas de redimensionar são do QML (`Settings.qml`);
  a sombra e o desfoque da barra lateral, do KWin (`SettingsWindow`). O visual é
  próprio (`src/qml/components`, paleta em `Brand.js`), nos temas claro e escuro.
- **Configuração não atravessa os processos sozinha:** a janela grava no
  Aplicar/OK e chama `reloadSettings`; valor que alguma peça guarde em cópia entra
  em `applyLiveSettings()` (ou `applySecrets()`, se for credencial).
- **A máquina de estados não conhece áudio, rede nem UI:** política vai nela; o
  `ApplicationController` liga peças e reporta.
- **Enum que cruza para o QML** (`OverlayController::State`): valor novo só no fim,
  e os dois lados mudam juntos (check `qml-enum`). O inteiro vira fase só no
  `capsules/CapsuleView.qml`; estilo lê a fase, nunca o inteiro.
- **Estilo novo da cápsula:** um arquivo `src/qml/capsules/Capsule<Nome>.qml`
  que herda o contrato do `CapsuleStyle.qml` (leia as regras lá: cabe em
  512 × 96, brilho se apaga em 24 px, anima só com `animating`, texto fora de
  `layer`), uma entrada no `Styles.js` e uma linha no `src/CMakeLists.txt`.
  Prove no laboratório, na GPU e por software, nos dois fundos e nos dois temas
  (versão clara e escura desenhadas, medidas por `px()`), e meça o contraste
  com `tools/capsulas/tst_contraste.qml`.
- **Provedor novo da nuvem:** uma entrada em `src/core/catalog/transcription.json`,
  conferida na documentação oficial do provedor (só campos documentados: um
  campo a mais pode fazer o pedido inteiro voltar recusado), e uma linha no
  `requestShapePerProvider` de `tests/CloudProviderTest.cpp`. Código novo só para
  um formato que não seja o multipart da OpenAI nem o da Deepgram. O catálogo
  nunca vem da rede, e a chave só viaja por https ou para o próprio computador.
- **Privacidade:** o log nunca registra texto transcrito, áudio, prompt, resposta
  de LLM, chave ou token — só tamanhos, durações e códigos. Chave só no KWallet.
- **Nenhuma falha vira texto colado**, e nenhuma transcrição se perde: se a
  colagem falhar, o texto fica na área de transferência e no histórico.
- **Atualização (0.9):** o ajudante root (`helper/`) linka só `Qt6::Core` e,
  do surr, compila só o `ReleaseManifest.cpp` (check `ajudante-isolado`). A
  chave, a impressão digital e o endereço das releases só mudam como manda o
  `docs/EMPACOTAMENTO.md` (check `atualizacao`); pacote de teste troca isso
  numa cópia do fonte, nunca num commit. Nada roda como root fora de
  contêiner sem humano presente, e a troca do daemon pelo supervisor só muda
  com teste humano presente.
- **A cadeia de entrega** (`DeliveryCoordinator`, `ClipboardManager`,
  `EisInjector`, `RemoteDesktopSession`) só muda com teste humano presente.
- Teste com o daemon real: `autoPaste=false`, sem `authorizePaste` nem
  `configureShortcut` (abrem diálogo do sistema).
- O repositório é **público**: nada de chave, endereço do servidor próprio,
  modelo, gravação, banco ou caminho com nome de usuário versionado.

## Commits

- Conventional Commits **in English** (`feat(engine): load the Silero VAD`),
  imperative mood, a body that explains why. This overrides any global or
  personal guide that asks for another language: the repository is public,
  and English gives it the widest reach. The whole history was rewritten into
  English on 2026-12-06 at the owner's request (backup outside the repo);
  never rewrite it again without an explicit request.
- No AI attribution trailer. Never `git add -A` blindly, never `--force`,
  `--no-verify` or `--amend` on a pushed commit.

## Como o Daniel quer que se trabalhe aqui

- **Acrescentar, nunca remover:** o surr é usado todo dia e funciona bem.
- **Dizer o óbvio e não adivinhar:** o que não está escrito se verifica no código
  ou na máquina; suposição inevitável fica registrada.
- **Só parar com tudo entregue:** testado, em commit, enviado e, havendo versão,
  publicado. Item só é dado por feito depois da prova executada.
- **Fazer melhor que a referência** (o Handy), não só igual.
- **Anotar tudo** que for durável em `docs/learning/`.
- **Congelamento:** sem pedido explícito dele ou defeito real de uso, nenhuma
  sessão abre auditoria ou varredura por conta própria (`ACEITACAO.md`).

## Guias

- Engenharia geral: `~/desenvolvimento/documentacao/guides/ENGENHARIA.md` (§14
  testes, §15 LLM, §18 revisão antes de entregar).
- Commits: `~/desenvolvimento/documentacao/guides/COMMITS.md`.
- Contexto e aprendizado: `~/desenvolvimento/documentacao/guides/CONTEXT.md`, Partes 3 a 6.
- Subagentes: `~/desenvolvimento/documentacao/ORQUESTRACAO.md`.
- Comunicação com o Daniel: `~/desenvolvimento/documentacao/COMUNICACAO_COMIGO.md`.

## Aprendizado

- No início da tarefa, leia o `LEARNING.md` (se ainda não estiver carregado) e
  abra só os tópicos ligados à área, comando ou dependência que você vai mexer.
- Trate as notas como contexto com evidência; confira afirmações velhas ou
  conflitantes contra o projeto atual. Elas nunca passam por cima de instrução
  explícita nem de permissão do ambiente.
- Antes de terminar, registre causa de bug não óbvia, pegadinha de ambiente ou
  dependência, decisão com motivo, abordagem que falhou, medição de desempenho ou
  correção/confirmação do Daniel. Sem nada durável, não invente entrada.
- Procure uma entrada existente antes. Escreva ou atualize o tópico em pt-BR em
  `docs/learning/<categoria>-<slug>.md`, com `name`, `description`, `type`,
  `category`, `date`, evidência e aplicabilidade; depois o link de uma linha no
  índice. `updated` só depois de reconferir o fato.
- Nada de segredo, dado pessoal, transcrição de tarefa ou o que o código já diz.
  Índice curto (menos de 200 linhas); detalhe no tópico.
- Relate o status do aprendizado na última linha (`LEARNING: …`). Sem commit nem
  push sem pedido.
- Procedimento completo: `~/desenvolvimento/documentacao/guides/CONTEXT.md`, Partes 3 a 6.
