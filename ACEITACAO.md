# ACEITACAO.md — o contrato do surr

Este arquivo define o que significa **pronto** neste projeto. Quem decide não é
opinião de leitura de código: é o código de saída do `./verificar.sh`.

```bash
./verificar.sh     # sai 0 = PASSOU · sai 1 = FALHOU
```

---

## Serve para

Ditar por voz em qualquer aplicativo do KDE Plasma 6 no Wayland: segurar a tecla
Pause, falar, soltar, e o texto aparecer onde o cursor já estava.

---

## Pronto é isto

Vinte e três checks (doze desde a 0.1.0, oito novos na 0.2 e três na 0.7). Cada um é decidido pela
máquina sozinha, sem rede e sem sessão gráfica. `./verificar.sh` roda todos, imprime ✔/✘ por check e sai 0 só se todos
passarem. Nada aqui altera o projeto, a instalação em `~/.local` ou o
`~/.config/surrrc`: a compilação e a instalação de teste vão para um diretório
temporário, apagado no fim.

| # | Check | O que promete | Como se prova | O que eu teria que quebrar para ficar vermelho |
|---|---|---|---|---|
| 1 | `build` | O repositório compila do zero. | `cmake -S . -B <tmp> -G Ninja -DCMAKE_BUILD_TYPE=Release` + `cmake --build` → rc 0 | Qualquer erro de compilação, dependência faltando, ou um `#include` de DBus/GUI dentro de `src/core/`. |
| 2 | `instala` | O `cmake --install` produz os cinco artefatos que o portal e o Plasma precisam achar. | `cmake --install` num prefixo temporário; existem `bin/surr`, o `.desktop`, o `.metainfo.xml`, o ícone e o `surr.notifyrc` | Apagar um `install(...)` do `data/CMakeLists.txt`. |
| 3 | `testes` | A suíte inteira passa. | `QT_QPA_PLATFORM=offscreen ctest` → rc 0 e `100% tests passed` | Quebrar a máquina de estados, o header do WAV, a conversão de PCM, o parsing dos providers, o mapeamento de erro HTTP, a resolução de proxy ou os padrões do `Settings`. |
| 4 | `camadas` | `surr_core` continua sem GUI, DBus, Quick, Multimedia, KConfig ou KWallet — é isso que mantém os testes rodando sem sessão gráfica. Desde a 0.2, a `surr_store` (histórico) também: só Core e Sql. | `nm --undefined-only` em `libsurr_core.a` e `libsurr_store.a` não cita nenhum símbolo desses | Linkar `Qt6::DBus` em `surr_core` e usá-lo na máquina de estados; ou usar `QGuiApplication` na `surr_store`. |
| 5 | `sem-x11` | Nada de `xdotool`, XTest, `/dev/uinput` ou `ydotool` — no Wayland eles falham **em silêncio**, sem erro e sem exceção. | `grep` em `src/` e `tools/` não acha nenhum | Uma sessão futura "consertar a colagem" chamando `ydotool`. |
| 6 | `sem-bloqueio` | Nenhum event loop aninhado na thread principal, que reordenaria os sinais `Activated`/`Deactivated` do portal e quebraria o push-to-talk. | `grep` não acha `QEventLoop` nem `waitForFinished`; há exatamente **uma** chamada D-Bus bloqueante (`QDBus::Block`), no `src/main.cpp` — o `Registry.Register` | Trocar um `asyncCall` do portal por uma chamada síncrona, ou abrir um `QEventLoop` para "esperar a resposta". |
| 7 | `log-limpo` | Nenhum log registra chave de API, restore token, áudio ou o texto ditado. Desde a 0.2, nem prompt, nem resposta de LLM, nem texto do histórico. Só tamanhos, durações e códigos. | Analisador varre todo `qCDebug`/`qCInfo`/`qCWarning`/`qCCritical` de `src/`, ignora o texto entre aspas e os `.size()`/`.length()` | Acrescentar `<< apiKey`, `<< result.text` ou `<< entry.finalText` num log. |
| 8 | `qml-enum` | A cápsula mostra o estado certo. Esta é a **única** fronteira do projeto sem rede de proteção do compilador: o estado atravessa como inteiro cru. | `OverlayController::State` e a tabela do `Overlay.qml` batem em nome, ordem e índice, e o QML trata todos os estados | Inserir um estado no meio do enum sem mexer no QML. Hoje isso não gera erro nenhum — a cápsula só passa a mostrar a coisa errada. |
| 9 | `desktop-exec` | A permissão de colagem fica guardada sob o app-id certo. O `PATH` do portal não inclui `~/.local/bin`; com `Exec` relativo o `g_desktop_app_info_new()` devolve `NULL`. | O `Exec=` do `.desktop` instalado é caminho absoluto de um arquivo executável que existe | Trocar `Exec=@SURR_BIN@` por `Exec=surr`. |
| 10 | `desktop-valido` | O `.desktop` obedece ao padrão XDG. | `desktop-file-validate` → rc 0 | Uma chave inválida ou uma categoria inexistente no `.desktop.in`. |
| 11 | `metainfo-valido` | O metainfo **do repositório** é válido. | `appstreamcli validate --no-net data/br.com.cepify.Surr.metainfo.xml` → rc 0 | Quebrar o XML. Existe separado do `appstreamtest` do ECM de propósito: aquele valida a cópia *instalada* e, sem `install_manifest.txt`, imprime *"Not installed yet, skipping"* e passa sem olhar nada. Este não tem como ser pulado. |
| 12 | `binario-sobe` | O executável inicializa de verdade e oferece as opções que o README documenta. | `surr --help` sai 0 e lista `--settings` e `--preview` | Um crash na partida (linkagem, `KAboutData`, i18n) ou remover uma opção documentada. |
| 13 | `catalogo` | Todo modelo do catálogo tem endereço HTTPS em host permitido, revisão fixa, tamanho e SHA-256. | Lê `src/core/catalog/models.json` | Um endereço `http://` ou um SHA com 63 caracteres. |
| 14 | `motor` | O `surr-engine` instalado sobe e o VAD embutido separa fala de silêncio. | Modelo do VAD instalado, com o SHA do repositório; `surr-engine --selftest` com o caminho instalado: 0 segmentos no silêncio e no ruído, ≥ 1 na fala | Tirar o modelo do VAD da instalação, ou inverter o limiar. |
| 15 | `motor-isolado` | O motor mora fora de `src/` e não linka GUI nem D-Bus: um crash de driver mata só ele. | `engine/` existe, `src/` não inclui a `transcribe.cpp`, `ldd surr-engine` sem Qt Gui/Quick/DBus/Network nem KF6 | Linkar e usar `Qt6::Gui` no `surr-engine`. |
| 16 | `contrato-preservado` | Nada da 0.1.0 sumiu: chaves do `surrrc` com o mesmo padrão, opções de linha de comando, métodos D-Bus, casos de teste. | `tools/contract/contrato.py conferir tests/contract/0.1.0.json <bin>` | Renomear uma chave ou remover `--preview`. |
| 17 | `atalhos-padrao` | Com os opcionais desligados (o padrão), a lista enviada ao portal é a da 0.1.0: a atualização não abre diálogo. | Casos `defaultListIsTheOneFrom010` e `freshSettingsGiveThe010List` do teste `shortcutlist` | Ligar o atalho de cancelar por padrão. |
| 18 | `sem-segredos` | O repositório público não carrega chave, chave privada, caminho com nome de usuário, o endereço do servidor do usuário, modelo, gravação nem banco. | Varre o que está versionado e o que entraria no próximo commit; o host do servidor é lido do `surrrc` do usuário, se existir, e nunca é impresso (loopback não conta) | Colar uma chave de exemplo num teste. |
| 19 | `qml` | Todo QML passa no `qmllint` e toda página e todo estado da cápsula renderizam sem aviso. | `qmllint --unqualified disable -W 0` (as páginas usam propriedades de contexto de propósito) e `surr-snapshot` nos dois temas | Um `import` inexistente numa página. |
| 20 | `historico` | O banco nasce `0600` (pasta `0700`), migra da versão 0, abre o de versão futura só para leitura e a busca nunca vira SQL. | Casos do teste `historystore`, por nome | Criar o arquivo com a permissão padrão. |
| 21 | `cores` | Toda cor da janela de configurações sai de um token do `Brand.js`, que tem o par claro e escuro medido; cor fixa só com o motivo escrito ao lado. | Varre `src/qml/*.qml`, `components/` e `pages/` atrás de hexadecimal, `Qt.rgba` ou nome de cor sem um comentário `cor fixa:` | Escrever `"#ff0000"` num componente. |
| 22 | `nome-do-app` | A janela aberta acompanha a troca de tema do Plasma: o nome e o domínio do app são os definitivos antes de nascer o `QApplication`. | Lê a ordem em `src/main.cpp` | Pôr o `setApplicationName` depois do `QApplication`. |
| 23 | `icone` | O ícone do app é o desenhado na grade de cada tamanho (16, 22, 24, 32 e o de 48), e não um SVG editado à mão. | `tools/design/icone.py` gera de novo numa pasta temporária e compara com `data/icons/` | Editar à mão o SVG de 22 px. |

Os oito checks novos foram vistos vermelhos com o defeito da última coluna
plantado numa árvore de trabalho temporária (`tools/plano/vermelhos.sh`; tabela
em `docs/plano/EVIDENCIAS.md`, F11.1). Os três da 0.7 também, pelo mesmo
roteiro, e o `instala` passou a exigir os ícones por tamanho (diário em
`docs/design/PLANO.md`).

---

## Só eu julgo

Nada aqui é reavaliado a cada rodada. É caixinha que eu marco **uma vez**.
O Wayland não deixa simular a tecla Pause, então nenhum script vai testar isto.

- [x] **O ditado funciona de ponta a ponta no uso real.** Cursor no Kate →
      segurar Pause → falar → soltar → o texto aparece no cursor → `Ctrl+V` em
      outro lugar cola o mesmo texto. *Confirmado por mim, e registrado com
      traço completo em `docs/ACHADOS-DO-AMBIENTE.md` §9 e §10.*
- [x] **A tela de configurações é uma janela de verdade e grava o que se muda
      nela.** Borda e botões de fechar/minimizar/maximizar, nada encostando na
      barra de rolagem, *Aplicar* acendendo ao mudar e apagando ao desfazer, e
      o daemon adotando o valor novo sem reiniciar. *Confirmado por mim em
      2026-08-31, sobre o commit `894d6c7`.*
- [ ] A cápsula não rouba foco (o cursor continua piscando no Kate durante a
      gravação) e aparece no monitor certo em setup multi-monitor.
- [ ] A colagem funciona nos aplicativos que eu uso — inclusive um app
      XWayland — com acentuação, emoji e múltiplas linhas.
- [x] **Reiniciar o app não faz reaparecer o diálogo de permissão**
      (`restore_token` persistido). *Confirmado por mim em 2026-08-31, sobre o
      commit `40fbd6b`: boot completo da máquina, nenhuma caixa de diálogo, e a
      carteira regravada 3 s depois do `EIS conectado` — o token novo entrando
      no lugar do usado.*
- [x] **Autostart: depois de logout/login o ditado funciona sem abrir
      terminal** — inclusive o proxy, que **não** é herdado do `.zshrc` nesse
      cenário. *Confirmado por mim em 2026-08-31, sobre o commit `40fbd6b`:
      boot completo, Pause → falar → soltar → texto colado, com o log trazendo
      `surr.net: proxy: do kioslaverc`.*
- [ ] **O ditado de ponta a ponta pelo Whisper próprio.** Pause → falar →
      soltar → o texto do meu servidor aparece no cursor. *Em 2026-09-01 a
      máquina provou tudo menos a tecla: fala sintetizada → `CepifyProvider` →
      o servidor Whisper próprio devolveu o texto certo em 1179 ms, com a chave
      lida do KWallet (`docs/ACHADOS-DO-AMBIENTE.md` §14). O que resta sem
      prova é só a composição com o gatilho — o Wayland não deixa um script
      apertar Pause nem falar ao microfone.*
- [ ] As mensagens de erro (chave inválida, internet fora, timeout, microfone
      ausente, permissão recusada) são compreensíveis para mim.
- [ ] O surr não atrapalha a sessão: não segura a tecla Pause quando está
      fechado, não deixa processo zumbi, não pesa.

### Da versão 0.2

- [ ] Ditar com o serviço **Local** pela tecla `Pause`, com a minha voz, e o texto
      colar onde o cursor estava.
- [ ] O ditado pelo serviço de hoje (o Whisper próprio) continua igual depois da
      0.2, com o filtro de silêncio ligado.
- [ ] Reiniciar a máquina com a 0.2 não faz o diálogo de permissão reaparecer.
- [ ] Ligar um atalho opcional (ditar com pós-processamento, cancelar), aprovar o
      diálogo do KDE e usá-lo.
- [ ] Ouvir uma gravação no Histórico e reconhecer a minha voz.
- [ ] Transcrever um arquivo pela janela (arrastar e soltar).
- [x] **A janela nova é bonita e clara para mim, nos temas claro e escuro.**
      *Confirmado por mim em 2026-12-01 ("gostei", ao testar o PR #3), com um
      pedido só: tirar a barra de título do sistema — feito na 0.3.0.*
- [ ] **O brilho que segue o mouse nos cartões não mostra mais o quadrado**
      (pedido meu de 2026-12-01, com captura). A forma nova está provada por
      teste e por imagem; falta eu passar o mouse pelas bordas na minha tela.
- [ ] **A cápsula do meu jeito:** escolher um estilo, uma cor, o tamanho e a
      posição em Configurações → Cápsula, aplicar, ditar e ver a cápsula nova.
      O "Ver na tela" mostra a cápsula com o rascunho antes de aplicar. Os dez
      estilos, a página e a janela da cápsula estão provados por teste e por
      imagem; falta o meu olho, na minha tela, com o KWin de verdade (posição
      embaixo e em cima, nos três tamanhos).
- [ ] As palavras personalizadas acertam os nomes que eu dito.
- [ ] **Pós-processamento com os provedores que precisam de chave** (Anthropic,
      OpenAI, OpenRouter, Groq, Moonshot, Z.ai, DeepSeek, Gemini, Mistral, xAI,
      Cerebras, Together e os dois personalizados). No cofre do surr desta
      máquina não há chave de nenhum deles: o formato de cada um foi provado contra servidor simulado
      (`ctest -R llmclient`) e a qualidade só contra o Ollama local
      (`docs/plano/EVIDENCIAS.md`, F8.7). Falta usar com uma chave de verdade e
      julgar o texto.

### Da versão 0.7 (refino visual)

- [ ] **A cápsula nos dois temas, na minha tela.** Trocar o tema do Plasma e
      ditar: a cápsula acompanha no ditado seguinte, sem reiniciar; em
      Configurações → Cápsula → Tema, fixar Claro ou Escuro. Provado por teste
      (`themeFollowsTheSystemOnEachRecording`), no laboratório nos dez estilos
      e pela medida de contraste de cada estilo × tema × fundo × fase
      (`tools/capsulas/tst_contraste.qml`); falta o meu olho, com o KWin de
      verdade, nos três tamanhos e nas duas posições. Em particular, o "Vidro
      claro" no tema escuro virou vidro fumê, o material reinterpretado como
      pedi; quem quiser o de antes fixa Claro. E as cores de estado são as da
      janela com duas exceções da revisão: o "Pronto" fica verde (não
      turquesa) numa cápsula ciano ou turquesa, como o Neon, para não ter a
      cor de gravando; e o aviso no claro é âmbar dourado com o sinal escuro,
      porque o âmbar da janela virava bronze nas formas grandes.
- [ ] **O ícone novo do app** (a marca: o microfone branco no quadrado
      violeta) no menu, na barra de tarefas e no Alt+Tab, nos dois temas. A
      revisão independente apontou a troca como possível conflito com "não
      trocar os ícones"; ficou por ser o mesmo microfone, na identidade do
      banner, e porque o antigo saía preto nos dois temas. Se eu preferir o
      microfone de antes na cor do tema, é a alternativa A da F6.1 do
      `docs/design/PLANO.md`. O Plasma pode mostrar o ícone antigo até um novo
      login.
- [ ] **A janela refinada na minha tela,** com a minha fonte e a escala do
      meu monitor, nos dois temas: sombra, contraste, ritmo e estados. As onze
      páginas estão provadas por imagem, no KWin aninhado e por software, e as
      medidas estão no `docs/design/SISTEMA-VISUAL.md`.
- [ ] **As imagens do README** no GitHub, no tema claro e no escuro.

---

## Distribuição

A release oferece um `.deb` para Kubuntu 26.04 LTS, arquitetura amd64.
A validação do pacote instala o arquivo com APT em um Ubuntu 26.04 limpo,
confere o lançador e a versão, renderiza as configurações e a cápsula e roda
o motor com o detector de fala e o clipe instalados. Depois remove o pacote.
Esse teste complementa os 23 checks do aplicativo. [Procedimento](docs/EMPACOTAMENTO.md)

## NÃO faz parte

- Outro ambiente de desktop, outro compositor Wayland, ou X11. Só KDE Plasma 6
  no Wayland.
- Distribuição por Flatpak, AUR ou PPA.
- Tradução para outros idiomas além do pt-BR.
- Digitar caractere a caractere. O texto sempre vai pela área de transferência —
  é o que resolve Unicode, layout ABNT2 e dead keys de graça.
- Suporte ao `sussurro` (o predecessor em Python). Foi aposentado.
- Build com CUDA. O motor local usa Vulkan (e CPU); a medição da 0.2 mostrou o
  Vulkan à altura do Handy nesta placa.

Ideias registradas para depois, fora da 0.2: restaurar a área de transferência
depois de colar e Enter após colar (mexem na cadeia de entrega, que só se testa
com humano), silenciar o sistema ao gravar e ditado ao vivo.

---

## Limitações aceitas

Nada nesta seção é defeito. Nenhuma rodada de verificação deve relatá-las.

1. **O `verificar.sh` não usa rede.** Não manda áudio para a Groq nem lê chave
   de API. Um check que depende da internet, do proxy ou da Groq acusaria
   "FALHOU" sem o projeto ter defeito nenhum — e esta máquina exige proxy. A
   transcrição ao vivo se prova usando o app, não pelo script.
2. **O `verificar.sh` não fala com o servidor Whisper próprio, e isso não muda.**
   O `CepifyProvider` é exercitado offline pelos testes de parsing, com respostas
   gravadas; o teste ao vivo se faz à mão, pelo `surr-probe-transcribe` ou pelo
   *Testar conexão* da janela. *(O servidor esteve fora do ar — Cloudflare 1033,
   túnel caído — enquanto o projeto era feito. Voltou: em 2026-09-01 o
   `surr-probe-transcribe <wav> cepify` transcreveu fala de verdade em 1179 ms,
   com a chave lida do KWallet — `docs/ACHADOS-DO-AMBIENTE.md` §14. A limitação
   que resta é a do item 1, e é de desenho.)*
3. **Nenhum script consegue apertar a tecla Pause.** No Wayland o compositor é o
   dono do teclado; não há como simular a tecla. Todo o caminho
   atalho → gravação → colagem só se prova com um humano falando. Por isso ele
   está em "Só eu julgo" e não em "Pronto é isto".
4. **Nenhum check exige sessão gráfica, portal, microfone ou KWallet.** Tudo que
   depende desses vive nos probes de diagnóstico (`surr-probe`,
   `surr-probe-audio`, `surr-probe-paste`, `surr-probe-transcribe`), que se
   rodam à mão.
5. **Os checks 5, 6 e 7 leem o código-fonte, não o comportamento.** Eles impedem
   que um padrão proibido seja *reintroduzido*; não provam que o código faz a
   coisa certa. Quem prova isso são os checks 1–3 e o uso real.
6. **O teste `settings` grava configuração de verdade**, redirecionada pelo
   `QStandardPaths::setTestModeEnabled(true)` para a caixa de areia do Qt
   (`~/.qttest`). Ele nunca toca no `~/.config/surrrc`.
7. **Nenhum microfone desta máquina oferece 16 kHz mono nativo.** A captura
   acontece no formato nativo (48 kHz ou 32 kHz, estéreo) e o `PcmConverter` faz
   downmix e reamostragem. É por desenho, não por falta de acabamento.
8. **O `verificar.sh` não baixa modelo de transcrição.** O check `motor` usa só o
   VAD embutido (1,2 MB). Transcrever com o modelo local se prova pelo
   `tools/e2e/ditado.sh`, que usa os modelos já baixados, à mão.
9. **O `verificar.sh` não fala com nenhum LLM.** O formato de cada provedor se
   prova contra servidor simulado (`ctest -R llmclient`); a qualidade, pela
   avaliação fixa `tools/eval/pos-processamento.json` rodada à mão
   (`surr-probe-llm --eval`).
10. **O check `sem-segredos` lê o `~/.config/surrrc`**, só para saber o host do
    servidor próprio e procurá-lo nos arquivos versionados. Nunca grava nem
    imprime o endereço.
11. **O som de início silencia o comecinho da gravação.** Com os sons ligados, o
    que o microfone capta até 380 ms depois do som vira silêncio — medido: sem
    isso, o som voltava pela caixa e entrava na gravação. Quem fala antes disso
    perde a primeira sílaba; com os sons desligados (o padrão), nada muda.
12. **Pós-processamento por modelo que "pensa" fica lento.** Um modelo local de
    raciocínio (o `qwen3:4b` do Ollama, medido) gasta dezenas de segundos e às
    vezes estoura o limite de tokens; o surr então cola o texto original e
    avisa. Não há como desligar o raciocínio do `qwen3` pela API compatível com
    OpenAI do Ollama 0.33.

---

CONGELADO em 2026-12-01, na versão 0.2.0. Só mexer com pedido explícito meu ou
defeito real de uso.

Atualizado para a 0.2.1 em 2026-12-01, por pedido explícito do Daniel: caixas
de texto que crescem (defeito de uso) e o prompt "Ditado natural" como padrão.
O congelamento continua valendo.

Em 2026-12-01 o escopo passou a incluir a distribuição por `.deb`, publicada
como revisão de pacote da 0.2.1 por pedido explícito do Daniel.

Atualizado para a 0.3.0 em 2026-12-01, por pedido explícito do Daniel ("a tela
de configurações visualmente estou achando muito feia"): a janela de
configurações ganhou visual próprio — a identidade do banner, controles
próprios, sem a barra de título do sistema, com o desfoque do KWin na barra
lateral —, sem tirar nenhuma opção. Entrou junto a correção do aviso de modelo
avulso no log. A 0.3.0 não chegou a ter pacote: o teste de instalação do CI
pegou um travamento da janela com outras fontes, corrigido na 0.3.1, publicada
no mesmo dia. O congelamento continua valendo.

Atualizado para a 0.4.0 em 2026-12-01, por pedido explícito do Daniel ("eu
quero poder estilizar, personalizar, escolher a cor, ter vários temas de
cápsula"; e o brilho dos cartões que aparecia num quadrado): a cápsula ganhou
dez estilos, cor, tamanho e posição, com a Clássica de sempre como padrão, e
nenhuma opção saiu. O congelamento continua valendo.

Atualizado para a 0.5.0 em 2026-12-01, por pedido explícito do Daniel ("não
temos uma referencia de melhor modelo pequeno llm que rode local para o pos
processamento… qual o melhor em gpu e qual o melhor em cpu"): 21 modelos
locais medidos com o surr, na GPU e na CPU. Os perfis Ollama e llama.cpp
passaram a pedir resposta sem raciocínio e com temperatura 0, e a página
Pós-processamento sugere os modelos medidos, sem tirar nenhuma opção. O
congelamento continua valendo.

Atualizado para a 0.6.0 em 2026-12-02, por pedido explícito do Daniel ("um
repositório meu, um link de download para cada um, sendo meu, em vez de
depender de terceiros"; e o modelo do ajuste fino disponível para outros
usarem): os modelos de voz vêm de cópias na conta do projeto no Hugging
Face, e o modelo treinado para o surr se instala no Ollama por um botão da
página Pós-processamento. Nenhuma opção saiu. O congelamento continua
valendo.

Atualizado para a 0.7.0 em 2026-12-02, por pedido explícito do Daniel ("porém
eu quero refinar, eu quero um design mais bonito"; "a cor da cápsula, o design
deve acompanhar o tema, claro ou escuro"; `docs/design/PEDIDO.md`): a cápsula
segue o tema do Plasma, com a escolha fixa na página Cápsula, e os dez estilos
ganharam a versão que faltava; cápsula e janela foram refinadas em nitidez,
sombra, cor, ritmo e estados, com as regras no `docs/design/SISTEMA-VISUAL.md`;
o ícone do app passou a ser a marca. Nenhuma opção saiu. O congelamento
continua valendo.

Atualizado para a 0.8.0 em 2026-12-03, por pedido explícito do Daniel ("como
agora o projeto está publicado no GitHub e disponível publicamente, acredito
que seria interessante adotar uma abordagem mais genérica, flexível e
extensível"; `docs/plano/0.8-NUVEM.md`): a Transcrição tem as modalidades Local
e Nuvem, e a Nuvem oferece os provedores de um catálogo (Groq, OpenAI,
OpenRouter, Mistral, xAI, Together, DeepInfra, Deepgram, ElevenLabs, o servidor
Whisper próprio e o Personalizado), com a chave emprestada do
Pós-processamento do mesmo provedor. Groq, servidor próprio e Local seguem
como estavam. Nenhuma opção saiu; a chave deixou de viajar sem criptografia
para outro computador. O congelamento continua valendo.

Atualizado para a 0.8.1 em 2026-12-03, por pedido explícito do Daniel ("pode
seguir", sobre o defeito apontado na entrega da 0.8.0): o campo Modelo do
Pós-processamento não troca mais o modelo escolhido pelo primeiro da lista
buscada. Nenhuma opção saiu. O congelamento continua valendo.

Atualizado para a 0.9.0 em 2026-12-03, por pedido explícito do Daniel (o
pedido da atualização automática, `docs/plano/0.9-ATUALIZACAO.md`): o Surr
procura versões novas, avisa e, só quando a pessoa pede, instala com a senha
de administrador, confirmando com a versão nova de pé e voltando sozinho em
qualquer falha; a verificação pode ser desligada. As notificações, que nunca
apareciam, passam a aparecer. Nenhuma opção saiu. O congelamento continua
valendo.

Atualizado para a 0.9.1 em 2026-12-03, por escolha explícita do Daniel
("Lançar a 0.9.1 agora"): o pacote recarrega o systemd depois de trocar a
unidade de recuperação do boot, e a atualização seguinte não avisa mais
"changed on disk". Nenhuma opção saiu. O congelamento continua valendo.

Atualizado para a 0.9.2 em 2026-12-04, por pedido explícito do Daniel
("faça a melhoria da pré-release na próxima versão"): a release sai como
pré-release e só vira a mais nova depois de o pacote, o manifesto e as
assinaturas estarem anexados, e a consulta não diz mais, logo depois de cada
publicação, que a versão mais nova ainda não terminou de ser publicada.
Nenhuma opção saiu. O congelamento continua valendo.

Histórico: congelado em 27d27aa — 2026-08-31 (0.1.0); descongelado em
2026-11-30 por pedido explícito do Daniel (plano 0.2, `docs/plano/PEDIDO.md`).
