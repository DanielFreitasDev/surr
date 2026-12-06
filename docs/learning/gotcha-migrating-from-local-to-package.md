---
name: Migrar do surr compilado em ~/.local para o .deb, pelo terminal
description: a migração do README sem a bandeja (parar a unidade, apt, renomear dois arquivos, copiar o .desktop para o autostart, daemon-reload) manteve atalho, carteira e sessão de colagem sem diálogo; um cmake --install em ~/.local depois disso cria duas versões.
type: project
category: gotcha
date: 2026-12-02
---
A migração do README ("Já uso o Surr compilado em `~/.local`") também se faz
pelo terminal, sem a bandeja. O daemon novo herda atalho, carteira e sessão
de colagem sem pedir nada. Depois dela, atualize só pelo `.deb`.

**Problema/Contexto:** em 2026-12-02 o daemon desta máquina passou do surr
0.2.0 compilado em `~/.local` para o pacote 0.5.0. Não há método D-Bus para
sair. A caixa "Iniciar com a sessão" só copia o `.desktop` instalado para
`~/.config/autostart/` (`Settings::setAutostart`), e o systemd gera a
unidade `app-br.com.cepify.Surr@autostart.service` a partir dessa cópia.

**Como aplicar:** com o daemon ocioso (`surr --status`):

```bash
systemctl --user stop app-br.com.cepify.Surr@autostart.service
sudo apt install ./surr_<versão>-1_amd64.deb
mv ~/.local/bin/surr ~/.local/bin/surr.anterior
mv ~/.local/share/applications/br.com.cepify.Surr.desktop{,.anterior}
cp /usr/share/applications/br.com.cepify.Surr.desktop ~/.config/autostart/
systemctl --user daemon-reload   # a unidade passa a ExecStart=:/usr/bin/surr
systemctl --user start app-br.com.cepify.Surr@autostart.service
```

O resto da instalação antiga (motor, ícone, notifyrc, VAD, clipe, metainfo)
não atrapalha. O motor é procurado ao lado do executável e depois no libexec
instalado, nunca no `PATH` (`EnginePaths.h`). De v0.2.0 a v0.5.0, só o
metainfo mudou em `data/`. Depois da migração, um `cmake --install` em
`~/.local` volta a valer no terminal e no menu, mas o autostart continua no
`/usr/bin/surr`: são duas versões ao mesmo tempo.

Para conferir o pacote instalado sem tocar no daemon, use
`tools/e2e/dictation.sh --bin /usr/bin/surr --keep`. A sonda do histórico não
vai no pacote, então o texto final se lê com
`XDG_DATA_HOME=<temporário>/data build-dev/bin/surr-probe-history --last-text`.

**Evidência:** o daemon novo registrou `surr 0.5.0 pronto`, `carteira
aberta`, `atalho registrado; gatilho: "Pause"`, `sessão RemoteDesktop
iniciada` e `EIS conectado`. A sessão de colagem começou 1,9 s depois da
partida, sem diálogo de permissão. A linha `qt.qpa.services: Failed to
register with host portal … Connection already associated` aparece em toda
partida desde a 0.2.0. É o Qt tentando registrar o app-id depois de o
`main.cpp` já tê-lo feito, e não muda nada. O ditado de ponta a ponta com o
binário instalado transcreveu no Vulkan da RTX 3060 e refinou pelo Ollama.
