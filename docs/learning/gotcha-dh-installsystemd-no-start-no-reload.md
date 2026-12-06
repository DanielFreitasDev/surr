---
name: O dh_installsystemd --no-start não recarrega o systemd
description: com --no-start, o postinst gerado não tem daemon-reload, e o systemd do Ubuntu 26.04 não tem gatilho do dpkg para /usr/lib/systemd/system; a unidade trocada numa atualização fica velha na memória do systemd até o boot ("changed on disk"). O debian/surr.postinst recarrega.
type: project
category: gotcha
date: 2026-12-03
updated: 2026-12-04
---
Unidade do systemd instalada com `dh_installsystemd --no-start` precisa de um
`systemctl --system daemon-reload` explícito no postinst, depois do
`#DEBHELPER#`.

**Problema/Contexto:** a unidade `surr-atualizacao-recuperar.service` não
pode rodar na instalação (o postinst da versão nova dispararia uma
recuperação em paralelo com o ajudante que está instalando), por isso o
`debian/rules` usa `--no-start`. Com ele, o debhelper (compat 13) gera no
postinst só o `deb-systemd-helper enable`/`update-state`, sem
`daemon-reload`; o reload vem junto do trecho de início, que o `--no-start`
tira. E o `systemd.triggers` do Ubuntu 26.04 só se interessa por
`catalog`, `binfmt.d` e `sysctl.d`, não por `/usr/lib/systemd/system`.

**Por que importa:** depois de instalar a 0.9.0 por cima da 0.8.99 de
teste, o `systemctl show -p NeedDaemonReload surr-atualizacao-recuperar.service`
dava `yes`, e o `preinst` da atualização seguinte (o
`deb-systemd-invoke stop`) avisava na tela "changed on disk. Run 'systemctl
daemon-reload'". A recuperação em si não sofria: ela só roda no boot, quando
o systemd lê as unidades do disco.

**Como aplicar:** o `debian/surr.postinst` recarrega no `configure`, só com
o systemd rodando e fora de `DPKG_ROOT`. O teste de instalação do pacote
confere o postinst instalado, e o check `atualizacao` confere o fonte
(defeito plantado no `red_checks.sh`). Para ver os trechos que o debhelper
gerou: `dpkg-deb -e <pacote>.deb <pasta>`.

**Evidência:** `dpkg-deb -e` da 0.9.0 (postinst só com o
`deb-systemd-helper`), `/var/lib/dpkg/info/systemd.triggers` e o aviso do
`apt install` da 0.9.0, em 2026-12-03. Corrigido na 0.9.1: na atualização
0.9.0 → 0.9.1 pelo próprio surr, em 2026-12-04, o log do sistema mostra o
`Reloading...` do `systemctl` do postinst, e o `NeedDaemonReload` passou de
`yes` a `no`.
