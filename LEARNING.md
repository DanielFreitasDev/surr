# LEARNING.md — base de conhecimento do surr

Tudo que já custou tempo para descobrir neste projeto. **Escaneie este índice
antes de investigar do zero** e abra só os tópicos ligados ao que você vai
mexer. Cada tópico mora em `docs/learning/<categoria>-<slug>.md`, com data,
evidência e motivo. Medição bruta e reproduzível (comando + saída) fica em
`docs/ACHADOS-DO-AMBIENTE.md`; aqui fica a lição.

Como registrar e manter: seção "Aprendizado" do `AGENTS.md`.

## Bugs e soluções

- [No boot, o surr nasce antes do portal e monta as sessões em dobro](docs/learning/bug-boot-sessoes-em-dobro.md) — o vigia confunde a estreia do portal com reinício; no boot duplicava as sessões.
- [A janela de configurações nunca gravava nada no disco](docs/learning/bug-configuracoes-nunca-gravavam.md) — sem botão de salvar, nada chegava ao `surrrc`; nasceu o rascunho com OK/Aplicar/Cancelar.
- [A janela herdava o layer-shell pelo ambiente](docs/learning/bug-layer-shell-herdado-pelo-ambiente.md) — `useLayerShell()` é variável de ambiente que o `QProcess` repassa; o `--settings` faz `qunsetenv`.
- [A chave salva na janela não chegava ao daemon](docs/learning/bug-chave-nao-chegava-ao-daemon.md) — cópia em memória sem aviso; `applySecrets()` no `reloadSettings` e aviso ao salvar a chave.
- [O microfone do fone Bluetooth sumia da lista](docs/learning/bug-bluetooth-backend-pipewire-do-qt.md) — o backend PipeWire do Qt esconde o loopback; força-se `QT_AUDIO_BACKEND=pulseaudio`.
- ["GETRAN" saía G-Tran/GTRAN](docs/learning/bug-vocabulario-nao-chegava-a-groq.md) — o Vocabulário não ia à Groq; vai como `prompt` com ponto final, e o `TextReplacer` garante.
- [Modelo avulso sem "progress" fazia o QML avisar](docs/learning/bug-modelo-avulso-sem-progresso.md) — barra escondida também avalia a ligação; o avulso sai com os campos do catálogo.
- [A barra de rolagem que aparece e some travava a janela](docs/learning/bug-barra-de-rolagem-travava-a-janela.md) — o ScrollView do KDE tirava a largura dela do texto; laço de layout sem fim. Barra é sobreposição.
- [O brilho que segue o mouse aparecia cortado num quadrado](docs/learning/bug-brilho-cortado-em-quadrado.md) — `clip` ou forma que acaba antes do gradiente zerar deixa borda reta; desenhe com a forma exata. O do cabeçalho mora na janela, fora do recorte da página.
- [A janela não seguia a troca de tema do Plasma](docs/learning/bug-janela-nao-seguia-o-tema-ao-vivo.md) — o nome do app mudava depois do `QApplication`; o Kirigami lia cores que ninguém relia. Nome definitivo antes dele.
- [Um valor calculado no getter nunca vai para o disco pelo rascunho](docs/learning/bug-provedor-da-nuvem-sumia-depois-do-local.md) — `cloudProvider` saía do `provider`; passar pelo Local e aplicar não gravava nada, e a Nuvem voltava na Groq. Grave no setter da origem.
- [Nenhuma notificação do surr aparecia, da 0.1 à 0.8](docs/learning/bug-notificacoes-nunca-apareciam.md) — sem componente, o KNotification procura o `Surr.notifyrc` (nome do app); o arquivo é `surr.notifyrc`. Toda notificação nasce no `newNotification()`.

## Pegadinhas de ambiente, dependências e bibliotecas

- [Reinício do portal vira `org.kde.konsole`](docs/learning/gotcha-portal-reiniciado-vira-konsole.md) — surr lançado do terminal perde o app-id quando o portal reinicia; teste pela unidade do autostart.
- [Sair do processo descarta a mensagem D-Bus assíncrona](docs/learning/gotcha-dbus-assincrono-morre-na-saida.md) — espere o `QDBusPendingCallWatcher`; `Qt.quit()` não fecha `QQuickView`.
- [Filho de `ScrollView` usa `availableWidth`](docs/learning/gotcha-scrollview-availablewidth.md) — com a largura da janela, a barra de rolagem cobre a margem direita.
- [O teste `settings` não roda sem display](docs/learning/gotcha-teste-settings-exige-display.md) — linkar `Qt6::Gui` muda o `QTEST_MAIN`; sem sessão, `QT_QPA_PLATFORM=offscreen`.
- [`appstreamtest` valida o metainfo INSTALADO](docs/learning/gotcha-appstreamtest-valida-o-instalado.md) — sem instalar, passa sem validar; valide o fonte com `appstreamcli`.
- [O separador de dígitos do C++ quebra varredores](docs/learning/gotcha-separador-de-digitos-quebra-varredor.md) — `90'000` engana um varredor ingênuo; teste todo check nos dois sentidos.
- [`PIPESTATUS` é do bash; no zsh o veredito some](docs/learning/gotcha-pipestatus-no-zsh.md) — nunca canalize o `verificar.sh`; redirecione para um arquivo só seu (`mktemp`) e leia o `$?`.
- [Mover a pasta do projeto inutiliza o `build/`](docs/learning/gotcha-mover-pasta-inutiliza-build.md) — o `CMakeCache` guarda caminhos absolutos; apague e reconfigure.
- [Capturas para o README](docs/learning/gotcha-capturas-para-o-readme.md) — `tools/design/readme.sh`: KWin aninhado, escala 2, os dois temas; cápsula com fundo transparente, janela num cartão com o palco.
- [O FormCard pinta por cima do rodapé](docs/learning/gotcha-formcard-pinta-fora-do-recorte.md) — o ShadowedRectangle ignora o clip; `layer.enabled` na página corta.
- [Papel "model" deixa tudo indefinido no delegate](docs/learning/gotcha-qml-papel-model-colide-com-delegate.md) — nunca use `model`, `index` ou `modelData` como papel.
- [i18n no QML exige o KLocalizedContext](docs/learning/gotcha-klocalizedcontext-no-qml.md) — o Kirigami Addons chama `i18ndc`.
- [Abrir o histórico cria o banco](docs/learning/gotcha-sqlite-cria-o-arquivo-ao-abrir.md) — ferramenta de leitura checa o arquivo antes; testes em XDG temporário.
- [QAudioDecoder avisa erro e depois "terminou"](docs/learning/gotcha-qaudiodecoder-erro-depois-fim.md) — o plano B (ffmpeg) disparava duas vezes.
- [Recurso .qrc em biblioteca estática](docs/learning/gotcha-recursos-qrc-em-biblioteca-estatica.md) — sem `Q_INIT_RESOURCE`, o linker descarta.
- [Prazo de conexão do LLM e modelo que pensa](docs/learning/gotcha-llm-prazo-de-conexao-e-modelo-que-pensa.md) — o prazo para no envio; no mínimo 4096 tokens de saída.
- [AppStream: traduza o item, não a lista](docs/learning/gotcha-appstream-traduz-item-nao-lista.md) — `<li xml:lang>`, nunca `<ul xml:lang>`.
- [O surr-snapshot desenha por software](docs/learning/gotcha-instantaneo-sem-gpu.md) — MultiEffect e shader somem sem aviso; efeito de GPU se confere no Xvfb com llvmpipe.
- [Behavior em propriedade readonly derruba o componente](docs/learning/gotcha-behavior-em-propriedade-readonly.md) — erro só ao carregar ("Type … unavailable" na página); o qmllint não acusa.
- [Desfoque do KWin atrás da janela](docs/learning/gotcha-desfoque-do-kwin-na-janela.md) — alfa antes de a janela existir; o KWin aninhado fotografa (variável no ambiente dele) e só fica na escala 2 pelo `kscreen-doctor`.
- [O teste do pacote roda sem o tema do KDE e com outra fonte](docs/learning/gotcha-teste-do-pacote-sem-tema-do-kde.md) — teclas padrão e medidas de texto mudam; reproduza com Docker igual ao CI.
- [O contêiner Docker só chega à internet pelo proxy](docs/learning/gotcha-docker-so-sai-pelo-proxy.md) — "Unable to connect to archive.ubuntu.com" é falta do proxy, que escuta no host: `--network host` e o proxy no APT.
- [O /tmp é memória, e o build inteiro em paralelo a esgota](docs/learning/gotcha-tmp-em-memoria-e-build-paralelo.md) — tmpfs de 7,7 GB e 24 tarefas: o juiz morreu por falta de memória. `TMPDIR` no disco e 12 tarefas.
- [O dh_installsystemd --no-start não recarrega o systemd](docs/learning/gotcha-dh-installsystemd-no-start-sem-reload.md) — a unidade trocada fica velha até o boot ("changed on disk"); o `debian/surr.postinst` recarrega.
- [O espelho do Ubuntu às vezes fica lento no CI](docs/learning/gotcha-espelho-lento-no-ci.md) — 338 MB em 55 min cancelaram um ensaio aos 60; o job tem 120. Confira o "Fetched" antes de mexer no código.
- [Redimensionar uma janela viva e destruí-la em seguida perde o tamanho](docs/learning/gotcha-resize-antes-de-destroy.md) — o resize espera a plataforma confirmar; destrua antes, redimensione depois.
- [Pegadinhas ao desenhar um estilo da cápsula](docs/learning/gotcha-pegadinhas-ao-desenhar-estilo-da-capsula.md) — medidas inteiras por software, borda do ShadowedRectangle, `left` FINAL, ondas sem contorno.
- [A cápsula só aparece depois de o KWin responder](docs/learning/gotcha-capsula-espera-o-kwin.md) — sem barramento de sessão ela nunca aparece; instantâneo usa `grabWindow`.
- [O `disconnect` nulo no fim do `--preview` é o Qt saindo](docs/learning/gotcha-aviso-do-qt-na-saida-da-previa.md) — `~QQuickWindow` depois de o app se desmontar; no daemon, desde a 0.9, o controlador sai antes do app (teste `saida-limpa`). Origem de aviso do Qt: `%{backtrace}`.
- [O Ollama no pós-processamento](docs/learning/gotcha-ollama-no-pos-processamento.md) — modelo novo pede Ollama novo; 4096 de contexto corta ditado de ~5 min; qwen3.5 relê 500 tokens na CPU; `ollama ps` subestima a RAM; 0.11.5 a 0.12.3 recusam o "none"; `ollama pull hf.co/` sem `template`/`params`/`system` vem sem a receita; `ollama rm` de teste descarrega o modelo em uso.
- [Link para título com emoji no GitHub](docs/learning/gotcha-link-para-titulo-com-emoji.md) — ⚙️ e 🎛️ deixam um U+FE0F invisível no id; `#-como-funciona` não tinha destino. Confira no HTML do `gh api`.
- [Migrar do `~/.local` para o .deb pelo terminal](docs/learning/gotcha-migrar-do-local-para-o-pacote.md) — parar a unidade, apt, renomear dois arquivos e recopiar o autostart; nada pede permissão. Depois, atualize só pelo .deb.
- [Atualizar pelo .deb](docs/learning/gotcha-atualizar-pelo-deb.md) — o .deb novo por cima atualiza (0.8.0 → 0.8.1 provado); a mesma versão não reinstala; o processo aberto segue no binário antigo até reiniciar.
- [QVERIFY dentro de função auxiliar só sai dela](docs/learning/gotcha-qverify-em-funcao-auxiliar.md) — o caso segue; um laço girou e o log encheu o /tmp (7,4 GB). `SURR_STEP` e `ulimit -f` nas provas de vermelho.
- [QLatin1String com acento nunca casa](docs/learning/gotcha-qlatin1string-com-acento.md) — lê os bytes UTF-8 como Latin-1: "histórico" vira "histÃ³rico". Acento vai em `QStringLiteral`.
- [O prazo do setTransferTimeout chega como TimeoutError](docs/learning/gotcha-prazo-do-qnetworkreply.md) — no Qt 6.10, não `OperationCanceledError`; tratar só o cancelamento diz "sem rede".
- [A sombra do KWin aparece através da barra translúcida](docs/learning/gotcha-sombra-do-kwin-atraves-da-barra-translucida.md) — zero por dentro da forma da janela; a lateral sai de uma linha fora do arco da camada deslocada.
- [T.AbstractButton não tira tamanho do conteúdo](docs/learning/gotcha-abstractbutton-sem-tamanho.md) — sem `implicitWidth`/`implicitHeight` nasce 0 × 0, sem aviso; os chips da Cápsula sumiram da 0.4 à 0.6.
- [Negrito de estado alarga o rótulo](docs/learning/gotcha-negrito-de-estado-alarga.md) — a pílula marcada crescia 3–4 px e empurrava as vizinhas; o `ToggleLabel` reserva a largura do negrito.
- [O `media-record-symbolic` do Breeze é colorido](docs/learning/gotcha-icone-media-record-colorido.md) — só o shader o tinge, e por software saía vermelho; o `PageGlyph` desenha o disco.
- [Medir contraste de texto numa imagem](docs/learning/gotcha-medir-contraste-em-imagem.md) — borda suavizada, franja de subpixel, cópias de brilho e piscar enganam; o `tst_contraste.qml` contorna os quatro.
- [O rodapé do T.Dialog encosta na borda](docs/learning/gotcha-dialogo-rodape-e-foto-de-popup.md) — o `footer` fica fora do `padding`; foto de popup espera o `opened`, não um tempo fixo.
- [Ícone do app no Plasma](docs/learning/gotcha-icone-do-app-no-plasma.md) — `currentColor` sem `current-color-scheme` sai preto; a janela manda o ícone dela ao KWin; teste isola o `XDG_DATA_HOME`.
- [No zsh, `$var` não vira várias palavras](docs/learning/gotcha-zsh-nao-separa-palavras.md) — `set -- $spec` e `$CMD args` passam uma string só; use `${=var}` ou um array.
- [No laboratório, o estado de um controle composto se simula no filho](docs/learning/gotcha-laboratorio-de-controle-composto.md) — hover no meio do segmentado pega a opção marcada; foco na raiz não acende anel.
- [O grabImage, por software em escala 2, guarda só um quarto](docs/learning/gotcha-grabimage-por-software-em-escala-2.md) — corta a janela dobrada pelas medidas lógicas, sem aviso; foto de laboratório passa pelo `tools/design/captura.js`.
- [A versão pode sair do main enquanto o branch está em revisão](docs/learning/gotcha-versao-publicada-durante-a-revisao.md) — confira `gh release list` antes do PR e do merge; a do branch vira a próxima menor, e a publicada fica intacta nos conflitos.
- [O LLM que gera dados de treino copia os exemplos das regras](docs/learning/gotcha-gerador-de-dados-copia-o-prompt.md) — telefone e data dos exemplos repetidos, "09h15", "17h00"; sorteie de novo o que foi copiado e recuse o que o rótulo não decide.
- [Treinar o Gemma 4 E2B numa RTX 3060 de 12 GB](docs/learning/gotcha-treinar-gemma4-e2b-numa-3060.md) — PLE na CPU, várias falas por sequência com o prompt uma vez, K/V compartilhado só na resposta; pico de 8 GiB.
- [LoRA mesclado num modelo QAT perde o ajuste em Q4_0](docs/learning/gotcha-lora-mesclado-em-modelo-qat.md) — o arredondamento devolve os pesos à grade; o `mescla_q4_0.py` grava o ajuste no Q4_0 oficial com arredondamento estocástico; o Ollama 0.40 recusa ADAPTER.
- [Os dados de treino precisam do tamanho e do equilíbrio do uso real](docs/learning/gotcha-equilibrio-dos-dados-de-treino.md) — fala de 36 palavras contra 9 nos casos, sinal mais assunto que comando; a validação não acusa. Rode o `equilibrio.py`.
- [O moc perde a classe com aspa ímpar numa string crua](docs/learning/gotcha-moc-perde-a-classe-com-aspa-impar.md) — `.moc` vazio sem erro, "undefined reference to vtable" no linker; corpos fora da classe.
- [Páginas de modelo no Hugging Face](docs/learning/gotcha-paginas-do-hugging-face.md) — selo sem link empilha; SHA-256 em tabela estoura; `> [!NOTE]` vira destaque; `no` vira `false` no PyYAML; capture a página publicada.
- [A licença se confere no modelo original](docs/learning/gotcha-licenca-se-confere-no-modelo-original.md) — o Whisper Turbo é MIT; a conversão dizia apache-2.0 e o surr copiou até a 0.5.
- [O combo editável do Qt troca o texto pelo item da lista](docs/learning/gotcha-combo-editavel-troca-o-texto.md) — ao carregar e a cada troca de lista o `editText` vira o item atual; Transcrição e Pós-processamento (0.8.1) usam campo + lista separados.
- [No zsh, `path` é o PATH](docs/learning/gotcha-zsh-variavel-path.md) — `for path in …` apaga o PATH e todo comando vira "command not found"; use outro nome.

## Decisões de arquitetura

- [Quem derruba a sessão do portal é um caminho só](docs/learning/decision-um-dono-para-derrubar-a-sessao.md) — derrubar tem um dono; reabrir passa pela guarda `active || opening`.
- [O estado da cápsula cruza para o QML como inteiro](docs/learning/decision-estado-da-capsula-como-inteiro.md) — valor novo só no fim do enum; o check `qml-enum` confere.
- [O veredito de "pronto" é o `rc` do `verificar.sh`](docs/learning/decision-veredito-e-o-rc-do-verificar.md) — só entra check que a máquina decide e que se sabe deixar vermelho.
- [Congelamento do projeto](docs/learning/decision-projeto-congelado.md) — sem auditoria espontânea; mudar só com pedido explícito do Daniel ou defeito real.
- [Motor local: transcribe.cpp em processo separado, com Vulkan](docs/learning/decision-motor-local.md) — crash do driver mata só o filho; sair devolve a VRAM; auto = GPU dedicada.
- [Pacote para Kubuntu](docs/learning/decision-pacote-kubuntu.md) — CPU portátil, módulos de execução e o init que recolhe o motor órfão no teste em contêiner.
- [O servidor Whisper próprio não tem endereço padrão](docs/learning/decision-sem-endereco-padrao-do-servidor-proprio.md) — repositório público; padrão vazio até o usuário digitar.
- [O som de início silencia o comecinho da gravação](docs/learning/decision-som-de-inicio-silencia-o-comeco.md) — 380 ms de guarda, medidos com o microfone virtual.
- [Serviços montados num lugar só](docs/learning/decision-servicos-montados-num-lugar-so.md) — daemon, janela e CLI pelo mesmo código; chave lida na hora.
- [Caixa de várias linhas cresce com o texto](docs/learning/decision-caixas-de-texto-crescem.md) — altura fixa escondia o fim da lista; `GrowingTextArea` cresce e a página segue o cursor.
- [O prompt padrão é o "Ditado natural"](docs/learning/decision-prompt-ditado-natural.md) — autocorreção, listas, comandos falados; Vocabulário, palavras e Substituições vão ao LLM; 53/53 no Haiku 5.5.
- [A janela de configurações tem visual próprio](docs/learning/decision-janela-com-visual-proprio.md) — paleta em Brand.js e controles sobre QtQuick.Templates; sem FormCard; a roda rola a página.
- [A janela de configurações não tem a moldura do sistema](docs/learning/decision-janela-sem-moldura.md) — o QML arrasta e redimensiona pelo compositor; sombra do KWindowShadow; cantos por máscara só com GPU.
- [A cápsula tem estilos, e o daemon e a janela desenham a mesma](docs/learning/decision-capsula-com-estilos.md) — CapsuleView traduz, o estilo só desenha; janela com folga de 24 px e margem descontada.
- [LLM local sem raciocínio, com temperatura 0 e modelo sugerido](docs/learning/decision-modelo-local-do-pos-processamento.md) — perfis Ollama e llama.cpp; a página sugere surr-ditado:e2b, gemma4:12b (GPU) e nemotron-3.5-bolt (CPU), sem virar padrão.
- [A cápsula segue o tema do Plasma](docs/learning/decision-capsula-segue-o-tema.md) — `Capsule/theme` (auto, light, dark) relida a cada gravação; versões clara e escura desenhadas; tons de estado da janela, menos o pronto na cápsula turquesa e o âmbar de forma do aviso no claro.
- [A cápsula desenha em cada tamanho](docs/learning/decision-capsula-desenha-em-cada-tamanho.md) — `unit` e `px()`, nunca `scale`: no Grande, barras 3, 4, 4, 4 e passos 7, 7, 7, 8 → 4 e 8.
- [O ícone do app é a marca, na grade de cada tamanho](docs/learning/decision-icone-do-app-e-a-marca.md) — quadrado violeta com o microfone branco, um SVG por tamanho pelo `icone.py`; o check `icone` compara.
- [O ajuste fino não usa nenhum texto do Claude](docs/learning/decision-ajuste-fino-sem-dados-do-claude.md) — a Política de Uso proíbe destilar o Claude; dados do gemma4:12b e de um programa que desfaz a escrita; a chave só mede o Haiku.
- [O modelo ajustado se escolhe por regra escrita antes](docs/learning/decision-escolha-do-modelo-ajustado.md) — 1 ou 2 casos vão e voltam entre pontos; regra no diário antes de medir, teste cego uma vez, só no escolhido.
- [A Transcrição tem Local e Nuvem, e a Nuvem é um catálogo](docs/learning/decision-nuvem-com-catalogo.md) — provedor é entrada no `transcription.json`, dois formatos em código; chave emprestada só no endereço oficial.
- [A atualização pelo próprio surr é uma transação com um ajudante root](docs/learning/decision-atualizacao-pelo-proprio-surr.md) — manifesto assinado, ajudante pelo pkexec que confere de novo, supervisor que só confirma com a nova de pé, volta automática e diário com recuperação no boot.
- [Os modelos vêm de cópias na conta do projeto no Hugging Face](docs/learning/decision-copias-dos-modelos-no-hugging-face.md) — mesmo arquivo e mesmo SHA-256, origem em `origin`; página completa em português em cada uma; o modelo do surr se instala por um botão.

## Abordagens que NÃO funcionaram

- [O `prompt` do Whisper sozinho não fixa a grafia de uma sigla](docs/learning/failed-prompt-do-whisper-nao-fixa-sigla.md) — imita estilo, não obedece lista; a garantia fica depois da transcrição.
- [Desligar o raciocínio do qwen3 pelo Ollama](docs/learning/failed-desligar-raciocinio-do-qwen3-no-ollama.md) — o qwen3 de 2025 pensa sempre pela `/v1`; `reasoning_effort` none o põe no texto, fechado por `</think>`, que o surr remove.
- [Especulação por n-gramas no ditado longo, na CPU](docs/learning/failed-especulacao-por-ngramas-na-cpu.md) — 72 s viraram 112 e 155 s; a pontuação da resposta quebra as sequências que repetem a fala.

## Notas de performance

- [Quanto o modo Local leva](docs/learning/performance-transcricao-local-e-arquivos.md) — clipe de 10 s e arquivo de 5 min, por modelo, na GPU e na CPU.
- [Qual LLM local usar no pós-processamento](docs/learning/performance-llm-local-no-pos-processamento.md) — 21 modelos: gemma4:12b 52/53 em 0,9 s na GPU; nemotron-3.5-bolt 49/53 em 2,4 s na CPU; Haiku 5.5 (nuvem) 53/53 em 0,6 s; E2B ajustado 52/53 em 1 s na CPU. Dados em `tools/bancada-llm/`.

## Referências externas

- [Provedores de transcrição na nuvem](docs/learning/reference-provedores-de-transcricao.md) — quem transcreve por API, o caminho e os campos de cada um (gpt-transcribe, xAI, Deepgram, ElevenLabs…), modelos e desligamentos; fontes de 2026-12-03.

## Como o Daniel quer o trabalho

- [Como o Daniel quer que se trabalhe no surr](docs/learning/feedback-como-o-daniel-quer-o-trabalho.md) — acrescentar sem remover, dizer o óbvio, só parar com tudo entregue e publicado.
