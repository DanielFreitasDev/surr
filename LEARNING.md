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

## Pegadinhas de ambiente, dependências e bibliotecas

- [Reinício do portal vira `org.kde.konsole`](docs/learning/gotcha-portal-reiniciado-vira-konsole.md) — surr lançado do terminal perde o app-id quando o portal reinicia; teste pela unidade do autostart.
- [Sair do processo descarta a mensagem D-Bus assíncrona](docs/learning/gotcha-dbus-assincrono-morre-na-saida.md) — espere o `QDBusPendingCallWatcher`; `Qt.quit()` não fecha `QQuickView`.
- [Filho de `ScrollView` usa `availableWidth`](docs/learning/gotcha-scrollview-availablewidth.md) — com a largura da janela, a barra de rolagem cobre a margem direita.
- [O teste `settings` não roda sem display](docs/learning/gotcha-teste-settings-exige-display.md) — linkar `Qt6::Gui` muda o `QTEST_MAIN`; sem sessão, `QT_QPA_PLATFORM=offscreen`.
- [`appstreamtest` valida o metainfo INSTALADO](docs/learning/gotcha-appstreamtest-valida-o-instalado.md) — sem instalar, passa sem validar; valide o fonte com `appstreamcli`.
- [O separador de dígitos do C++ quebra varredores](docs/learning/gotcha-separador-de-digitos-quebra-varredor.md) — `90'000` engana um varredor ingênuo; teste todo check nos dois sentidos.
- [`PIPESTATUS` é do bash; no zsh o veredito some](docs/learning/gotcha-pipestatus-no-zsh.md) — nunca canalize o `verificar.sh`; redirecione e leia o `$?`.
- [Mover a pasta do projeto inutiliza o `build/`](docs/learning/gotcha-mover-pasta-inutiliza-build.md) — o `CMakeCache` guarda caminhos absolutos; apague e reconfigure.
- [Capturas para o README](docs/learning/gotcha-capturas-para-o-readme.md) — cápsula pelo `--preview` recortado, janela pelo `spectacle -a`, SVG conferido no inkscape.

## Decisões de arquitetura

- [Quem derruba a sessão do portal é um caminho só](docs/learning/decision-um-dono-para-derrubar-a-sessao.md) — derrubar tem um dono; reabrir passa pela guarda `active || opening`.
- [O estado da cápsula cruza para o QML como inteiro](docs/learning/decision-estado-da-capsula-como-inteiro.md) — valor novo só no fim do enum; o check `qml-enum` confere.
- [O veredito de "pronto" é o `rc` do `verificar.sh`](docs/learning/decision-veredito-e-o-rc-do-verificar.md) — só entra check que a máquina decide e que se sabe deixar vermelho.
- [Congelamento do projeto](docs/learning/decision-projeto-congelado.md) — sem auditoria espontânea; mudar só com pedido explícito do Daniel ou defeito real.
- [Motor local: transcribe.cpp em processo separado, com Vulkan](docs/learning/decision-motor-local.md) — crash do driver mata só o filho; sair devolve a VRAM; auto = GPU dedicada.
- [O servidor Whisper próprio não tem endereço padrão](docs/learning/decision-sem-endereco-padrao-do-servidor-proprio.md) — repositório público; padrão vazio até o usuário digitar.

## Abordagens que NÃO funcionaram

- [O `prompt` do Whisper sozinho não fixa a grafia de uma sigla](docs/learning/failed-prompt-do-whisper-nao-fixa-sigla.md) — imita estilo, não obedece lista; a garantia fica depois da transcrição.

## Notas de performance

_(vazio)_

## Referências externas

_(vazio)_

## Como o Daniel quer o trabalho

- [Como o Daniel quer que se trabalhe no surr](docs/learning/feedback-como-o-daniel-quer-o-trabalho.md) — acrescentar sem remover, dizer o óbvio, só parar com tudo entregue e publicado.
