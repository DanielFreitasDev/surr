# Arquitetura do surr: o que não é óbvio

Texto que morava no `CLAUDE.md` até a 0.1.0, movido para cá sem mudança de
sentido quando o `AGENTS.md` passou a ser a entrada comum (plano 0.2, F1.2).
O `AGENTS.md` traz o resumo de cada regra; aqui fica a explicação completa.


**A separação em três bibliotecas é imposta pelo linker, não é decoração.**
`surr_core` linka só `Qt6::Core` e `Qt6::Network`. Um `#include <QDBusMessage>`
perdido na máquina de estados vira **erro de compilação** — é isso que mantém
a suíte de testes rodando sem sessão gráfica. Não adicione DBus, Gui ou
Multimedia a `surr_core` para "resolver" um include.

**Nenhum event loop aninhado na thread principal.** Toda chamada de portal e o
`KWallet::openWallet` são assíncronos. Uma chamada bloqueante roda um event
loop aninhado e pode **reordenar os sinais `Activated`/`Deactivated`** do
portal — ou seja, quebrar o push-to-talk. A única exceção deliberada é o
`Registry.Register` no `main.cpp`, que precisa terminar antes de qualquer
outra conversa com o portal.

**Instalar é requisito, não conveniência.** O `Registry.Register` resolve o
app-id com `g_desktop_app_info_new()`, que devolve `NULL` se não existir um
`.desktop` instalado **ou** se o binário do `Exec` não estiver no `PATH` — e o
`PATH` do portal (serviço systemd de usuário) não inclui `~/.local/bin`. Daí o
`.desktop` ser gerado pelo CMake com caminho absoluto. Rodando de `build/` sem
instalar, a permissão de colagem é guardada sob o app-id de quem lançou o
processo (foi assim que a permissão do app anterior foi parar em
`org.kde.konsole`).

**O `restore_token` do portal é de uso único.** O `Start` devolve um novo a
cada restauração bem-sucedida; não gravar o novo perde a permissão na próxima
vez. Ele mora no KWallet junto das chaves de API, porque é uma capacidade de
injetar teclas — não um dado comum.

**Dois processos de propósito.** `LayerShellQt::Shell::useLayerShell()` vale
para o processo inteiro: toda janela vira superfície de layer-shell. Por isso
o daemon tem só a cápsula e `--settings` roda separado, conversando por D-Bus
em `/Control` (`br.com.cepify.Surr.Control`). Caminho próprio porque
`/MainApplication` já pertence ao `KDBusService`.

Só que a separação **não basta sozinha**: `useLayerShell()` é um
`qputenv("QT_WAYLAND_SHELL_INTEGRATION", "layer-shell")`, e o
`QProcess::startDetached` repassa o ambiente ao filho. Por isso o `main.cpp`
faz `qunsetenv` dessa variável no modo `--settings`. Antes de confiar que um
processo separado isola alguma coisa, verifique se a biblioteca não trabalha
por variável de ambiente.

**Configuração não atravessa os dois processos sozinha.** A janela de
configurações trabalha num rascunho em memória; só o Aplicar/OK grava
(`KConfig::sync()`, via `Settings::save()`) e chama `/Control.reloadSettings`,
que faz `reparseConfiguration()` no daemon e repassa os valores em
`applyLiveSettings()`. Sem esse aviso o daemon seguiria com o que leu na
partida — o KConfig não percebe que outro processo gravou. Pelo mesmo motivo o
`shutdown()` do daemon **não** chama `save()`: despejaria a cópia velha por
cima do que a janela acabou de gravar. **Valor novo que alguma peça guarde em
cópia entra no `applyLiveSettings()`** — senão ele só passa a valer no próximo
boot, e isso não dá erro nenhum.

**A janela de configurações desenha a própria moldura.** Ela abre com
`Qt::FramelessWindowHint`, porque a barra de título do Breeze destoava do
visual, e o QML faz o que a moldura fazia. Mover e redimensionar passam pelo
compositor (`startSystemMove` e `startSystemResize`), porque no Wayland só ele
move janelas; assim o encaixe nas bordas do KWin continua valendo. O KWin
também desenha a sombra (`KWindowShadow`, ladrilhos calculados no
`SettingsWindow`) e o desfoque atrás da barra lateral (`KWindowEffects`). O
desfoque depende do efeito "Desfoque" estar ligado, e o surr relê isso a cada
ativação. Para a janela ter partes translúcidas, a superfície tem canal alfa
desde antes de existir. Por isso **toda área do QML precisa pintar o próprio
fundo**: o que ficar sem pintar fica transparente de verdade. Os cantos
arredondados são uma máscara que só existe com GPU. No renderizador por
software dos instantâneos, o canto fica reto: é melhor do que a janela sumir,
que é o que um efeito sem GPU faria.

**A máquina de estados não conhece áudio, rede nem UI.** Mudança de política
(o que conta como ditado válido, o que acontece num erro) vai nela; o
`ApplicationController` só liga peças e reporta. É o que torna as corridas de
apertar/soltar testáveis — no Wayland não dá para simular a tecla.

**Contrato QML↔C++ por inteiro cru.** A cápsula recebe `state` como `int`
espelhando `OverlayController::State`. Reordenar o enum quebra a cápsula em
silêncio; os dois lados mudam juntos. Desde a 0.4 o inteiro vira fase num lugar
só, o `capsules/CapsuleView.qml`, e os estilos leem só a fase. O check
`qml-enum` confere a tabela e reprova estilo que compare o inteiro cru.

**A cápsula tem estilos, e o daemon e a janela desenham a mesma.** Desde a 0.4:
- `Overlay.qml`, a raiz da janela do daemon, é só um `CapsuleView`. O
  `CapsuleView` traduz o estado em fase, texto e cor, e carrega o estilo
  escolhido por `Loader`.
- Cada estilo (`capsules/Capsule*.qml`) só desenha, seguindo o contrato do
  `CapsuleStyle.qml`. O catálogo (id, nome, arquivo, cor padrão) mora no
  `Styles.js`.
- A página **Cápsula** das Configurações usa o mesmo `CapsuleView`: a prévia é
  o que aparece na tela, não uma imitação.
- O **Ver na tela** roda `surr --preview` com o rascunho (`--capsule-*`), noutro
  processo. Só um processo inteiro pode ligar o layer-shell, e a janela de
  configurações não pode.
- Desde a 0.7, a cápsula segue o tema: o `CapsuleView` recebe a escolha
  (`themeChoice`: auto, light, dark) e o tema do sistema (`systemDark`, relido
  a cada gravação, pela mesma regra da janela), e cada estilo desenha a versão
  clara e a escura. Toda medida passa por `px()` na escala `unit`: nada amplia
  o desenho pronto (`docs/learning/decision-capsula-segue-o-tema.md` e
  `decision-capsula-desenha-em-cada-tamanho.md`).

**A janela da cápsula é maior que a cápsula, e a margem desconta a diferença.**
- **O tamanho da janela:** a moldura vem do QML (`canvasWidth`/`canvasHeight`,
  560 × 144 no tamanho médio), e todo estilo cabe nela. A janela é transparente
  e não recebe clique, então a folga não atrapalha.
- **A folga:** a cápsula fica a 24 px da borda da janela do lado da tela.
  Brilho e sombra se apagam ali dentro; se encostassem na borda da janela,
  virariam um corte reto.
- **A margem:** o layer-shell recebe a margem menos essa folga. A cápsula fica
  sempre a 74 px da borda de baixo (48 da de cima), em qualquer tamanho: é a
  distância de antes da 0.4.
- **Quando muda:** tamanho e posição recriam a superfície. Com a cápsula na
  tela, ela piscaria no meio do ditado, então a mudança espera a cápsula sumir.
  Estilo e cor valem na hora.
- **O Grande:** os tamanhos são escala (`scale`), o que mantém texto e formas
  nítidos. Por isso texto nunca passa por `layer` nem `MultiEffect`: a textura
  ficaria borrada no Grande.

**O modelo do surr se instala pela API do Ollama, não pelo `ollama pull`.**
Desde a 0.6, a página Pós-processamento tem um botão que instala o
`surr-ditado:e2b`, o Gemma 4 E2B ajustado para o surr (catálogo,
`postProcessModels`). O `ollama pull hf.co/…` seria um comando só. Sem
arquivos de receita no repositório, o Hugging Face entrega ao Ollama, para o
Gemma 4, um TEMPLATE genérico e só os parâmetros de parada: sem o
`RENDERER gemma4`, sem temperatura 0 e sem os 8192 de contexto com que o
modelo foi medido ([pegadinha](learning/gotcha-ollama-no-pos-processamento.md),
item 9). O repositório do modelo passou a trazer `template`, `params` e
`system`, e o `pull` agora dá as mesmas respostas do `Modelfile`. O botão
continua pela API: baixa pelo `ModelDownloader` do surr (SHA-256 conferido,
retomada, progresso, hosts permitidos) e cria o modelo com o
`RENDERER gemma4` do próprio Ollama, o da medição. O `LlmModelInstaller`
(`surr_core`) refaz o caminho do `ollama create`, em etapas:

- confere se o Ollama responde (`GET /api/version`) antes de baixar 3,3 GB
  que não teriam para onde ir;
- pergunta se o Ollama já tem o arquivo (`HEAD /api/blobs/sha256:…`): se só
  a criação falhou da outra vez (Ollama antigo), não se baixa de novo;
- baixa pelo `ModelDownloader`, com as regras de todo download do surr
  (HTTPS, hosts do catálogo, revisão fixa, retomada, SHA-256), para
  `~/.cache/surr/llm/`;
- envia ao Ollama (`POST /api/blobs/sha256:…`), que confere a soma de novo, e
  apaga o arquivo do cache: o Ollama guarda a cópia dele;
- cria o modelo (`POST /api/create`) com a receita do catálogo: arquivo,
  renderer, parser e parâmetros. Comparado em 2026-12-02 com o
  `ollama create -f Modelfile`: a mesma receita.

Quem instala é o daemon, como nos modelos de voz: o download sobrevive à
janela fechada, e o fim vira notificação. A janela manda junto o endereço do
Ollama que está no rascunho, porque o daemon só conhece o que já foi
aplicado. O instalador tem um `ModelDownloader` próprio, para o modelo de
texto nunca entrar no `ModelStore` dos modelos de voz. Os estados (`checking`,
`downloading`, `sending`, `creating`, `done`, `failed`, `idle`) são texto
estável, porque cruzam o D-Bus.

**Os provedores da nuvem são dados; o formato da conversa é código.** Desde a
0.8, a Transcrição tem duas modalidades: Local (o `surr-engine`) e Nuvem, com
o provedor à escolha. Os provedores moram em `src/core/catalog/transcription.json`
(`TranscriptionProfiles`): endereço, caminho, onde vai a chave, o nome do campo
do modelo e do idioma, como vai o Vocabulário, limites, campos extras e
modelos sugeridos, cada um conferido na documentação oficial
([referência](learning/reference-provedores-de-transcricao.md)). O código
conhece dois formatos, no `CloudProvider`:

- **multipart**, o formulário com arquivo do `/audio/transcriptions` da
  OpenAI. Ele cobre também quem foge do padrão só nos nomes: a ElevenLabs
  (`model_id`, `language_code`, chave em `xi-api-key`), a xAI (caminho
  `/stt`), a Mistral (`context_bias`). O arquivo vai sempre por último, porque
  a xAI recusa campo depois dele;
- **deepgram**, o áudio cru no corpo e o resto na URL.

O formato muda até dentro de um provedor: o `gpt-transcribe` da OpenAI troca
`language` por `languages[]` e recebe termos em `keywords[]`. Por isso o
catálogo sobrepõe campos por modelo (e por versão datada do modelo). Provedor
novo que fala um dos dois formatos é uma entrada no JSON; um terceiro formato
seria uma classe nova só se o OpenRouter, que já traz Deepgram, ElevenLabs,
AssemblyAI e Gemini no formato da OpenAI, não bastar. O catálogo vem dentro
do binário e nunca é baixado: uma lista remota poderia desviar a chave do
usuário para outro endereço.

O daemon tem um `CloudProvider` só, reconfigurado a cada recarga pelo
`Services::configureCloud` (endereço, chave, modelo e Vocabulário). A
reconfiguração vale para o próximo pedido; o que está em andamento segue com
o que já foi montado. `Transcription/provider` continua sendo a chave da
escolha (`local` ou o id do catálogo), com o padrão `groq` da 0.1.0, e a Groq e
o servidor próprio continuam lendo `groqModel` e `cepifyBaseUrl`.

**A chave da nuvem só viaja cifrada, e pode ser emprestada.** Com chave, o
pedido só sai por `https`, ou por `http` para o próprio computador; o
redirecionamento só segue na mesma origem (a regra do `LlmClient`). Sem chave
própria, a Transcrição usa a do Pós-processamento do mesmo provedor
(`sharesKeyWith` no catálogo) e vice-versa, mas só quando o Pós-processamento
usa o endereço oficial: uma chave feita para outro host fica onde está. A
emprestada nunca volta emprestada, e Personalizado e servidor próprio nunca
emprestam. Salvar outra chave numa tela separa as duas.

**A atualização é uma transação, e quem instala é um ajudante root mínimo.**
Desde a 0.9, o surr se atualiza pelo próprio `.deb`
([plano](plano/0.9-ATUALIZACAO.md)). Instalar exige root, e o desenho parte
disso: nada que rode na sessão do usuário consegue fazer o root instalar o que
a chave do projeto não assinou.

- **A confiança mora na assinatura.** Cada release publica o
  `surr-atualizacao.json` (versão, arquivo, SHA-256 e tamanho do `.deb`) e a
  assinatura OpenPGP dele, feita no workflow por uma chave que só o
  environment `assinatura` (tags `v*`) lê. A chave pública vem no pacote, e a
  impressão digital fica fixa no binário. Quem confere é o `gpgv`, o mesmo do
  APT. O daemon confere para não avisar à toa; o ajudante confere de novo, do
  lado do root, e é essa conferência que vale. O daemon pergunta ao
  `releases/latest`; a release sai como pré-release, que fica fora dele, e o
  workflow só a promove a mais nova depois de anexar tudo (desde a 0.9.2).
- **Três processos, um papel cada.** O **daemon** verifica (a cada hora),
  avisa e, quando a pessoa pede, procura de novo (o Atualizar instala a mais
  nova publicada naquele instante) e baixa o `.deb` novo e o da versão
  instalada (a volta) pelo `ModelDownloader`. Depois de entregar ao
  supervisor, acompanha o PID dele: se o supervisor terminar e o daemon
  continuar de pé (senha cancelada, recusa, adiamento), a versão volta a ser
  oferecida. O **supervisor** (`surr --update-apply`)
  nasce do binário atual antes de qualquer instalação; ele conduz a troca, e
  continua capaz de voltar mesmo que a versão nova nem suba. O **ajudante**
  (`surr-update-helper`, pelo `pkexec`, ação `br.com.cepify.surr.atualizar`
  com senha de administrador) só linka o `Qt6::Core`: copia os arquivos para
  `/var/lib/surr/atualizacao/<id>/` (sem seguir link, só arquivos do próprio
  usuário, com limite), confere assinatura, SHA-256, campos do pacote e
  versões, simula o `apt-get` e só então instala.
- **O protocolo.** Supervisor e ajudante conversam por linhas no stdin e no
  stdout: `ready` (tudo conferido) → `install` → `installed` → `commit`. Só
  depois do `ready` o daemon atual sai, e só quando o ditado em curso termina
  (`quitForUpdate`). O supervisor confere o `surr --version`, o autoteste do
  motor e o `health()` do daemon novo (pronto, a versão certa, o atalho sem
  falha), e de novo depois de 10 s; só então manda `commit` e avisa
  "atualizado". Se o processo que ele subiu sair sem responder, a volta
  começa na hora, sem esperar o prazo de 60 s.
- **O padrão é voltar.** `rollback`, fim do stdin (o supervisor caiu), prazo
  ou qualquer falha da instalação levam o ajudante a reinstalar o `.deb`
  anterior, conferido do mesmo jeito, com `--allow-downgrades`. O supervisor
  devolve o histórico à cópia feita antes da troca (o daemon anterior abriria
  um banco migrado só para leitura) e sobe o daemon anterior.
- **O diário sobrevive à queda.** Cada passo vai antes para
  `/var/lib/surr/atualizacao/transacao.json` (arquivo novo, `fsync`,
  `rename`). `surr-update-helper recover` desfaz o que não foi confirmado,
  terminando antes a configuração que o dpkg deixou pela metade; a unidade
  `surr-atualizacao-recuperar.service` o chama no boot, antes dos logins, e o
  supervisor o chama na hora se o ajudante morrer.
- **Limite declarado:** o dpkg não troca todos os arquivos num instante só. A
  garantia é tudo ou nada com volta automática, não uma troca atômica do
  sistema de arquivos.

**Regra de privacidade no log:** nunca registrar o texto transcrito, amostras
de áudio, chaves de API ou restore tokens. Só tamanhos, durações e códigos.
O WAV é apagado logo após o envio, salvo com **Modo de depuração** ligado.

**Nenhuma falha vira texto colado.** Mensagem de erro só aparece na cápsula, e
se a colagem falhar o texto **continua na área de transferência** — nunca se
perde uma transcrição.

## Onde o estado mora

| O quê | Onde |
|---|---|
| Configuração | `~/.config/surrrc` (KConfig) — gravado só no Aplicar/OK; a cápsula no grupo `Capsule` (estilo, cor, tema, tamanho, posição) |
| Chaves de API e `restore_token` | KWallet, pasta `surr` (refúgio `secrets.json` 0600): `groq.apiKey` e `cepify.apiKey` desde a 0.1, `llm.<id>.apiKey` desde a 0.2, `stt.<id>.apiKey` desde a 0.8 |
| Provedor, modelo e endereço da nuvem | `surrrc`: `Transcription/provider` e `cloudProvider`; grupos `Transcription.<id>` (`model`, `baseUrl`); a Groq em `groqModel` e o servidor próprio em `cepifyBaseUrl` |
| Autostart | `~/.config/autostart/br.com.cepify.Surr.desktop` (cópia do instalado) |
| WAV do ciclo | `$XDG_RUNTIME_DIR/surr/ditado-<runId>.wav` |
| GGUF do modelo do surr, durante a instalação | `~/.cache/surr/llm/` (sai quando o Ollama recebe o arquivo; depois, só no Ollama) |
| Atualização: verificação e avisos | `surrrc`, grupo `Updates` (`checkAutomatically`, `skippedVersion`, `notifiedVersion`, `notifiedAt`) |
| Atualização: o que o daemon baixa | `~/.cache/surr/atualizacao/<versão>/` (manifestos, assinaturas, os dois `.deb` e a cópia do histórico) |
| Atualização: a transação | `/var/lib/surr/atualizacao/` (do root: o diário e as cópias conferidas, até confirmar ou voltar) |
| Chave pública das releases | `/usr/share/surr/chaves/atualizacoes.gpg` (no fonte, `data/chaves/`) |

`GROQ_API_KEY` no ambiente vence o KWallet — conveniência de desenvolvimento,
nunca gravada em disco.
