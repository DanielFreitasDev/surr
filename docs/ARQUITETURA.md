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
- Desde a 0.6, a cápsula segue o tema: o `CapsuleView` recebe a escolha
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
| Chaves de API e `restore_token` | KWallet, pasta `surr` (refúgio `secrets.json` 0600) |
| Autostart | `~/.config/autostart/br.com.cepify.Surr.desktop` (cópia do instalado) |
| WAV do ciclo | `$XDG_RUNTIME_DIR/surr/ditado-<runId>.wav` |

`GROQ_API_KEY` no ambiente vence o KWallet — conveniência de desenvolvimento,
nunca gravada em disco.
