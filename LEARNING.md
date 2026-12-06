# LEARNING.md — base de conhecimento do surr

Tudo que já custou tempo para descobrir neste projeto. **Escaneie este índice
antes de investigar do zero** e abra só os tópicos ligados ao que você vai
mexer. Cada tópico mora em `docs/learning/<categoria>-<slug>.md`, com data,
evidência e motivo. Medição bruta e reproduzível (comando + saída) fica em
`docs/ENVIRONMENT-FINDINGS.md`; aqui fica a lição.

Como registrar e manter: seção "Aprendizado" do `AGENTS.md`.

## Bugs e soluções

- [No boot, o surr nasce antes do portal e monta as sessões em dobro](docs/learning/bug-boot-duplicate-sessions.md) — o vigia confunde a estreia do portal com reinício; no boot duplicava as sessões.
- [A janela de configurações nunca gravava nada no disco](docs/learning/bug-settings-never-saved.md) — sem botão de salvar, nada chegava ao `surrrc`; nasceu o rascunho com OK/Aplicar/Cancelar.
- [A janela herdava o layer-shell pelo ambiente](docs/learning/bug-layer-shell-inherited-from-environment.md) — `useLayerShell()` é variável de ambiente que o `QProcess` repassa; o `--settings` faz `qunsetenv`.
- [A chave salva na janela não chegava ao daemon](docs/learning/bug-key-never-reached-daemon.md) — cópia em memória sem aviso; `applySecrets()` no `reloadSettings` e aviso ao salvar a chave.
- [O microfone do fone Bluetooth sumia da lista](docs/learning/bug-bluetooth-qt-pipewire-backend.md) — o backend PipeWire do Qt esconde o loopback; força-se `QT_AUDIO_BACKEND=pulseaudio`.
- ["GETRAN" saía G-Tran/GTRAN](docs/learning/bug-vocabulary-never-reached-groq.md) — o Vocabulário não ia à Groq; vai como `prompt` com ponto final, e o `TextReplacer` garante.
- [Modelo avulso sem "progress" fazia o QML avisar](docs/learning/bug-standalone-model-missing-progress.md) — barra escondida também avalia a ligação; o avulso sai com os campos do catálogo.
- [A barra de rolagem que aparece e some travava a janela](docs/learning/bug-scrollbar-froze-window.md) — o ScrollView do KDE tirava a largura dela do texto; laço de layout sem fim. Barra é sobreposição.
- [O brilho que segue o mouse aparecia cortado num quadrado](docs/learning/bug-glow-clipped-to-square.md) — `clip` ou forma que acaba antes do gradiente zerar deixa borda reta; desenhe com a forma exata. O do cabeçalho mora na janela, fora do recorte da página.
- [A janela não seguia a troca de tema do Plasma](docs/learning/bug-window-ignored-live-theme-change.md) — o nome do app mudava depois do `QApplication`; o Kirigami lia cores que ninguém relia. Nome definitivo antes dele.
- [Um valor calculado no getter nunca vai para o disco pelo rascunho](docs/learning/bug-getter-computed-value-never-saved.md) — `cloudProvider` saía do `provider`; passar pelo Local e aplicar não gravava nada, e a Nuvem voltava na Groq. Grave no setter da origem.
- [Nenhuma notificação do surr aparecia, da 0.1 à 0.8](docs/learning/bug-notifications-never-appeared.md) — sem componente, o KNotification procura o `Surr.notifyrc` (nome do app); o arquivo é `surr.notifyrc`. Toda notificação nasce no `newNotification()`.

## Pegadinhas de ambiente, dependências e bibliotecas

- [Reinício do portal vira `org.kde.konsole`](docs/learning/gotcha-restarted-portal-becomes-konsole.md) — surr lançado do terminal perde o app-id quando o portal reinicia; teste pela unidade do autostart.
- [Sair do processo descarta a mensagem D-Bus assíncrona](docs/learning/gotcha-async-dbus-dies-on-exit.md) — espere o `QDBusPendingCallWatcher`; `Qt.quit()` não fecha `QQuickView`.
- [Filho de `ScrollView` usa `availableWidth`](docs/learning/gotcha-scrollview-availablewidth.md) — com a largura da janela, a barra de rolagem cobre a margem direita.
- [O teste `settings` não roda sem display](docs/learning/gotcha-settings-test-needs-display.md) — linkar `Qt6::Gui` muda o `QTEST_MAIN`; sem sessão, `QT_QPA_PLATFORM=offscreen`.
- [`appstreamtest` valida o metainfo INSTALADO](docs/learning/gotcha-appstreamtest-validates-installed.md) — sem instalar, passa sem validar; valide o fonte com `appstreamcli`.
- [O separador de dígitos do C++ quebra varredores](docs/learning/gotcha-digit-separator-breaks-scanner.md) — `90'000` engana um varredor ingênuo; teste todo check nos dois sentidos.
- [`PIPESTATUS` é do bash; no zsh o veredito some](docs/learning/gotcha-pipestatus-in-zsh.md) — nunca canalize o `verify.sh`; redirecione para um arquivo só seu (`mktemp`) e leia o `$?`.
- [Mover a pasta do projeto inutiliza o `build/`](docs/learning/gotcha-moving-folder-breaks-build.md) — o `CMakeCache` guarda caminhos absolutos; apague e reconfigure.
- [Capturas para o README](docs/learning/gotcha-readme-screenshots.md) — `tools/design/readme.sh`: KWin aninhado, escala 2, os dois temas; cápsula com fundo transparente, janela num cartão com o palco.
- [O FormCard pinta por cima do rodapé](docs/learning/gotcha-formcard-paints-outside-clip.md) — o ShadowedRectangle ignora o clip; `layer.enabled` na página corta.
- [Papel "model" deixa tudo indefinido no delegate](docs/learning/gotcha-qml-model-role-collides-with-delegate.md) — nunca use `model`, `index` ou `modelData` como papel.
- [i18n no QML exige o KLocalizedContext](docs/learning/gotcha-klocalizedcontext-in-qml.md) — o Kirigami Addons chama `i18ndc`.
- [Abrir o histórico cria o banco](docs/learning/gotcha-sqlite-creates-file-on-open.md) — ferramenta de leitura checa o arquivo antes; testes em XDG temporário.
- [QAudioDecoder avisa erro e depois "terminou"](docs/learning/gotcha-qaudiodecoder-error-then-finished.md) — o plano B (ffmpeg) disparava duas vezes.
- [Recurso .qrc em biblioteca estática](docs/learning/gotcha-qrc-resources-in-static-library.md) — sem `Q_INIT_RESOURCE`, o linker descarta.
- [Prazo de conexão do LLM e modelo que pensa](docs/learning/gotcha-llm-connection-timeout-and-thinking-model.md) — o prazo para no envio; no mínimo 4096 tokens de saída.
- [AppStream: traduza o item, não a lista](docs/learning/gotcha-appstream-translate-item-not-list.md) — `<li xml:lang>`, nunca `<ul xml:lang>`.
- [O surr-snapshot desenha por software](docs/learning/gotcha-snapshot-without-gpu.md) — MultiEffect e shader somem sem aviso; efeito de GPU se confere no Xvfb com llvmpipe.
- [Behavior em propriedade readonly derruba o componente](docs/learning/gotcha-behavior-on-readonly-property.md) — erro só ao carregar ("Type … unavailable" na página); o qmllint não acusa.
- [Desfoque do KWin atrás da janela](docs/learning/gotcha-kwin-blur-behind-window.md) — alfa antes de a janela existir; o KWin aninhado fotografa (variável no ambiente dele) e só fica na escala 2 pelo `kscreen-doctor`.
- [O teste do pacote roda sem o tema do KDE e com outra fonte](docs/learning/gotcha-package-test-without-kde-theme.md) — teclas padrão e medidas de texto mudam; reproduza com Docker igual ao CI.
- [O contêiner Docker só chega à internet pelo proxy](docs/learning/gotcha-docker-only-reaches-internet-via-proxy.md) — "Unable to connect to archive.ubuntu.com" é falta do proxy, que escuta no host: `--network host` e o proxy no APT.
- [O /tmp é memória, e o build inteiro em paralelo a esgota](docs/learning/gotcha-tmp-in-memory-and-parallel-build.md) — tmpfs de 7,7 GB e 24 tarefas: o juiz morreu por falta de memória. `TMPDIR` no disco e 12 tarefas.
- [O dh_installsystemd --no-start não recarrega o systemd](docs/learning/gotcha-dh-installsystemd-no-start-no-reload.md) — a unidade trocada fica velha até o boot ("changed on disk"); o `debian/surr.postinst` recarrega.
- [O espelho do Ubuntu às vezes fica lento no CI](docs/learning/gotcha-slow-mirror-in-ci.md) — 338 MB em 55 min cancelaram um ensaio aos 60; o job tem 120. Confira o "Fetched" antes de mexer no código.
- [Redimensionar uma janela viva e destruí-la em seguida perde o tamanho](docs/learning/gotcha-resize-before-destroy.md) — o resize espera a plataforma confirmar; destrua antes, redimensione depois.
- [Pegadinhas ao desenhar um estilo da cápsula](docs/learning/gotcha-pitfalls-designing-capsule-style.md) — medidas inteiras por software, borda do ShadowedRectangle, `left` FINAL, ondas sem contorno.
- [A cápsula só aparece depois de o KWin responder](docs/learning/gotcha-capsule-waits-for-kwin.md) — sem barramento de sessão ela nunca aparece; instantâneo usa `grabWindow`.
- [O `disconnect` nulo no fim do `--preview` é o Qt saindo](docs/learning/gotcha-qt-warning-at-preview-exit.md) — `~QQuickWindow` depois de o app se desmontar; no daemon, desde a 0.9, o controlador sai antes do app (teste `saida-limpa`). Origem de aviso do Qt: `%{backtrace}`.
- [O Ollama no pós-processamento](docs/learning/gotcha-ollama-in-postprocessing.md) — modelo novo pede Ollama novo; 4096 de contexto corta ditado de ~5 min; qwen3.5 relê 500 tokens na CPU; `ollama ps` subestima a RAM; 0.11.5 a 0.12.3 recusam o "none"; `ollama pull hf.co/` sem `template`/`params`/`system` vem sem a receita; `ollama rm` de teste descarrega o modelo em uso.
- [Link para título com emoji no GitHub](docs/learning/gotcha-link-to-emoji-heading.md) — ⚙️ e 🎛️ deixam um U+FE0F invisível no id; `#-como-funciona` não tinha destino. Confira no HTML do `gh api`.
- [Migrar do `~/.local` para o .deb pelo terminal](docs/learning/gotcha-migrating-from-local-to-package.md) — parar a unidade, apt, renomear dois arquivos e recopiar o autostart; nada pede permissão. Depois, atualize só pelo .deb.
- [Atualizar pelo .deb](docs/learning/gotcha-updating-via-deb.md) — o .deb novo por cima atualiza (0.8.0 → 0.8.1 provado); a mesma versão não reinstala; o processo aberto segue no binário antigo até reiniciar.
- [QVERIFY dentro de função auxiliar só sai dela](docs/learning/gotcha-qverify-in-helper-function.md) — o caso segue; um laço girou e o log encheu o /tmp (7,4 GB). `SURR_STEP` e `ulimit -f` nas provas de vermelho.
- [QLatin1String com acento nunca casa](docs/learning/gotcha-qlatin1string-with-accent.md) — lê os bytes UTF-8 como Latin-1: "histórico" vira "histÃ³rico". Acento vai em `QStringLiteral`.
- [O prazo do setTransferTimeout chega como TimeoutError](docs/learning/gotcha-qnetworkreply-timeout.md) — no Qt 6.10, não `OperationCanceledError`; tratar só o cancelamento diz "sem rede".
- [A sombra do KWin aparece através da barra translúcida](docs/learning/gotcha-kwin-shadow-through-translucent-bar.md) — zero por dentro da forma da janela; a lateral sai de uma linha fora do arco da camada deslocada.
- [T.AbstractButton não tira tamanho do conteúdo](docs/learning/gotcha-abstractbutton-no-implicit-size.md) — sem `implicitWidth`/`implicitHeight` nasce 0 × 0, sem aviso; os chips da Cápsula sumiram da 0.4 à 0.6.
- [Negrito de estado alarga o rótulo](docs/learning/gotcha-bold-state-widens-label.md) — a pílula marcada crescia 3–4 px e empurrava as vizinhas; o `ToggleLabel` reserva a largura do negrito.
- [O `media-record-symbolic` do Breeze é colorido](docs/learning/gotcha-media-record-icon-colored.md) — só o shader o tinge, e por software saía vermelho; o `PageGlyph` desenha o disco.
- [Medir contraste de texto numa imagem](docs/learning/gotcha-measuring-contrast-in-image.md) — borda suavizada, franja de subpixel, cópias de brilho e piscar enganam; o `tst_contrast.qml` contorna os quatro.
- [O rodapé do T.Dialog encosta na borda](docs/learning/gotcha-dialog-footer-and-popup-grab.md) — o `footer` fica fora do `padding`; foto de popup espera o `opened`, não um tempo fixo.
- [Ícone do app no Plasma](docs/learning/gotcha-app-icon-in-plasma.md) — `currentColor` sem `current-color-scheme` sai preto; a janela manda o ícone dela ao KWin; teste isola o `XDG_DATA_HOME`.
- [No zsh, `$var` não vira várias palavras](docs/learning/gotcha-zsh-no-word-splitting.md) — `set -- $spec` e `$CMD args` passam uma string só; use `${=var}` ou um array.
- [No laboratório, o estado de um controle composto se simula no filho](docs/learning/gotcha-lab-composite-control-state.md) — hover no meio do segmentado pega a opção marcada; foco na raiz não acende anel.
- [O grabImage, por software em escala 2, guarda só um quarto](docs/learning/gotcha-grabimage-software-scale-2.md) — corta a janela dobrada pelas medidas lógicas, sem aviso; foto de laboratório passa pelo `tools/design/capture.js`.
- [A versão pode sair do main enquanto o branch está em revisão](docs/learning/gotcha-version-published-during-review.md) — confira `gh release list` antes do PR e do merge; a do branch vira a próxima menor, e a publicada fica intacta nos conflitos.
- [O LLM que gera dados de treino copia os exemplos das regras](docs/learning/gotcha-data-generator-copies-prompt.md) — telefone e data dos exemplos repetidos, "09h15", "17h00"; sorteie de novo o que foi copiado e recuse o que o rótulo não decide.
- [Treinar o Gemma 4 E2B numa RTX 3060 de 12 GB](docs/learning/gotcha-training-gemma4-e2b-on-3060.md) — PLE na CPU, várias falas por sequência com o prompt uma vez, K/V compartilhado só na resposta; pico de 8 GiB.
- [LoRA mesclado num modelo QAT perde o ajuste em Q4_0](docs/learning/gotcha-lora-merged-into-qat-model.md) — o arredondamento devolve os pesos à grade; o `merge_q4_0.py` grava o ajuste no Q4_0 oficial com arredondamento estocástico; o Ollama 0.40 recusa ADAPTER.
- [Os dados de treino precisam do tamanho e do equilíbrio do uso real](docs/learning/gotcha-training-data-balance.md) — fala de 36 palavras contra 9 nos casos, sinal mais assunto que comando; a validação não acusa. Rode o `balance.py`.
- [O moc perde a classe com aspa ímpar numa string crua](docs/learning/gotcha-moc-loses-class-with-odd-quote.md) — `.moc` vazio sem erro, "undefined reference to vtable" no linker; corpos fora da classe.
- [Páginas de modelo no Hugging Face](docs/learning/gotcha-hugging-face-pages.md) — selo sem link empilha; SHA-256 em tabela estoura; `> [!NOTE]` vira destaque; `no` vira `false` no PyYAML; capture a página publicada.
- [A licença se confere no modelo original](docs/learning/gotcha-check-license-on-original-model.md) — o Whisper Turbo é MIT; a conversão dizia apache-2.0 e o surr copiou até a 0.5.
- [O combo editável do Qt troca o texto pelo item da lista](docs/learning/gotcha-editable-combo-replaces-text.md) — ao carregar e a cada troca de lista o `editText` vira o item atual; Transcrição e Pós-processamento (0.8.1) usam campo + lista separados.
- [No zsh, `path` é o PATH](docs/learning/gotcha-zsh-path-variable.md) — `for path in …` apaga o PATH e todo comando vira "command not found"; use outro nome.

## Decisões de arquitetura

- [Quem derruba a sessão do portal é um caminho só](docs/learning/decision-single-owner-for-session-teardown.md) — derrubar tem um dono; reabrir passa pela guarda `active || opening`.
- [O estado da cápsula cruza para o QML como inteiro](docs/learning/decision-capsule-state-as-int.md) — valor novo só no fim do enum; o check `qml-enum` confere.
- [O veredito de "pronto" é o `rc` do `verify.sh`](docs/learning/decision-verdict-is-verify-exit-code.md) — só entra check que a máquina decide e que se sabe deixar vermelho.
- [Congelamento do projeto](docs/learning/decision-project-frozen.md) — sem auditoria espontânea; mudar só com pedido explícito do Daniel ou defeito real.
- [Motor local: transcribe.cpp em processo separado, com Vulkan](docs/learning/decision-local-engine.md) — crash do driver mata só o filho; sair devolve a VRAM; auto = GPU dedicada.
- [Pacote para Kubuntu](docs/learning/decision-kubuntu-package.md) — CPU portátil, módulos de execução e o init que recolhe o motor órfão no teste em contêiner.
- [O servidor Whisper próprio não tem endereço padrão](docs/learning/decision-no-default-self-hosted-server-url.md) — repositório público; padrão vazio até o usuário digitar.
- [O som de início silencia o comecinho da gravação](docs/learning/decision-start-sound-mutes-recording-start.md) — 380 ms de guarda, medidos com o microfone virtual.
- [Serviços montados num lugar só](docs/learning/decision-services-assembled-in-one-place.md) — daemon, janela e CLI pelo mesmo código; chave lida na hora.
- [Caixa de várias linhas cresce com o texto](docs/learning/decision-text-boxes-grow.md) — altura fixa escondia o fim da lista; `GrowingTextArea` cresce e a página segue o cursor.
- [O prompt padrão é o "Ditado natural"](docs/learning/decision-natural-dictation-prompt.md) — autocorreção, listas, comandos falados; Vocabulário, palavras e Substituições vão ao LLM; 53/53 no Haiku 5.5.
- [A janela de configurações tem visual próprio](docs/learning/decision-window-custom-visuals.md) — paleta em Brand.js e controles sobre QtQuick.Templates; sem FormCard; a roda rola a página.
- [A janela de configurações não tem a moldura do sistema](docs/learning/decision-frameless-window.md) — o QML arrasta e redimensiona pelo compositor; sombra do KWindowShadow; cantos por máscara só com GPU.
- [A cápsula tem estilos, e o daemon e a janela desenham a mesma](docs/learning/decision-capsule-styles.md) — CapsuleView traduz, o estilo só desenha; janela com folga de 24 px e margem descontada.
- [LLM local sem raciocínio, com temperatura 0 e modelo sugerido](docs/learning/decision-local-postprocess-model.md) — perfis Ollama e llama.cpp; a página sugere surr-ditado:e2b, gemma4:12b (GPU) e nemotron-3.5-bolt (CPU), sem virar padrão.
- [A cápsula segue o tema do Plasma](docs/learning/decision-capsule-follows-theme.md) — `Capsule/theme` (auto, light, dark) relida a cada gravação; versões clara e escura desenhadas; tons de estado da janela, menos o pronto na cápsula turquesa e o âmbar de forma do aviso no claro.
- [A cápsula desenha em cada tamanho](docs/learning/decision-capsule-draws-per-size.md) — `unit` e `px()`, nunca `scale`: no Grande, barras 3, 4, 4, 4 e passos 7, 7, 7, 8 → 4 e 8.
- [O ícone do app é a marca, na grade de cada tamanho](docs/learning/decision-app-icon-is-the-brand.md) — quadrado violeta com o microfone branco, um SVG por tamanho pelo `icon.py`; o check `icone` compara.
- [O ajuste fino não usa nenhum texto do Claude](docs/learning/decision-finetune-without-claude-data.md) — a Política de Uso proíbe destilar o Claude; dados do gemma4:12b e de um programa que desfaz a escrita; a chave só mede o Haiku.
- [O modelo ajustado se escolhe por regra escrita antes](docs/learning/decision-finetuned-model-selection.md) — 1 ou 2 casos vão e voltam entre pontos; regra no diário antes de medir, teste cego uma vez, só no escolhido.
- [A Transcrição tem Local e Nuvem, e a Nuvem é um catálogo](docs/learning/decision-cloud-catalog.md) — provedor é entrada no `transcription.json`, dois formatos em código; chave emprestada só no endereço oficial.
- [A atualização pelo próprio surr é uma transação com um ajudante root](docs/learning/decision-self-update-transaction.md) — manifesto assinado, ajudante pelo pkexec que confere de novo, supervisor que só confirma com a nova de pé, volta automática e diário com recuperação no boot.
- [Os modelos vêm de cópias na conta do projeto no Hugging Face](docs/learning/decision-model-copies-on-hugging-face.md) — mesmo arquivo e mesmo SHA-256, origem em `origin`; página completa em português em cada uma; o modelo do surr se instala por um botão.

## Abordagens que NÃO funcionaram

- [O `prompt` do Whisper sozinho não fixa a grafia de uma sigla](docs/learning/failed-whisper-prompt-does-not-pin-acronym.md) — imita estilo, não obedece lista; a garantia fica depois da transcrição.
- [Desligar o raciocínio do qwen3 pelo Ollama](docs/learning/failed-disable-qwen3-reasoning-in-ollama.md) — o qwen3 de 2025 pensa sempre pela `/v1`; `reasoning_effort` none o põe no texto, fechado por `</think>`, que o surr remove.
- [Especulação por n-gramas no ditado longo, na CPU](docs/learning/failed-ngram-speculation-on-cpu.md) — 72 s viraram 112 e 155 s; a pontuação da resposta quebra as sequências que repetem a fala.

## Notas de performance

- [Quanto o modo Local leva](docs/learning/performance-local-transcription-and-files.md) — clipe de 10 s e arquivo de 5 min, por modelo, na GPU e na CPU.
- [Qual LLM local usar no pós-processamento](docs/learning/performance-local-llm-postprocessing.md) — 21 modelos: gemma4:12b 52/53 em 0,9 s na GPU; nemotron-3.5-bolt 49/53 em 2,4 s na CPU; Haiku 5.5 (nuvem) 53/53 em 0,6 s; E2B ajustado 52/53 em 1 s na CPU. Dados em `tools/llm-bench/`.

## Referências externas

- [Provedores de transcrição na nuvem](docs/learning/reference-transcription-providers.md) — quem transcreve por API, o caminho e os campos de cada um (gpt-transcribe, xAI, Deepgram, ElevenLabs…), modelos e desligamentos; fontes de 2026-12-03.

## Como o Daniel quer o trabalho

- [Como o Daniel quer que se trabalhe no surr](docs/learning/feedback-how-daniel-wants-the-work.md) — acrescentar sem remover, dizer o óbvio, só parar com tudo entregue e publicado.
