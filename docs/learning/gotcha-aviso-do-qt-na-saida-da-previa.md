---
name: O disconnect nulo no fim do --preview é o Qt destruindo a janela tarde demais
description: "QObject::disconnect: Unexpected nullptr parameter" no fim do surr --preview vem do ~QQuickWindow, depois de o aplicativo se desmontar; inofensivo. A origem de um aviso do Qt aparece com %{backtrace}.
type: project
category: gotcha
date: 2026-12-01
---
O aviso `QObject::disconnect: Unexpected nullptr parameter` que fecha o
`surr --preview` não é defeito da cápsula. É o Qt destruindo a janela dela
depois de o aplicativo já ter se desmontado.

**Problema/Contexto:** ao atualizar a instalação para a 0.4.0, o
`surr --preview` instalado mostrou a cápsula pelos 11,5 s de sempre, saiu com
código 0 e deixou na saída de erro uma linha da categoria
`qt.core.qobject.connect`. O `OverlayController` não chama `disconnect`, e o
journal do daemon não tem a linha desde 2026-11-25 (da 0.2.1 à 0.4.0).

**Causa:** o rastro de chamadas é `QQuickWindow::~QQuickWindow` ←
`QQuickView::~QQuickView` ← surr ← `QObjectPrivate::deleteChildren` ←
`QObject::~QObject` ← fim do `main`. Na prévia, o `OverlayController` é filho
do `app`, e os filhos só são apagados no `~QObject`, a última etapa da
destruição do `QApplication`, quando o `QCoreApplication` já se desmontou (o
`qApp` já é nulo). É aí que o `~QQuickWindow` emite o aviso.

O daemon tem o mesmo dono (o `ApplicationController` é filho do `app`), mas
não há tratamento de SIGTERM em `src/`: o `systemctl stop` encerra o processo
sem rodar destrutores, e a parada não deixa nenhuma linha do surr no journal.
Sair pela bandeja, que passa pelos destrutores, não foi testado.

**Como aplicar:** ignore esse aviso na saída do `--preview`. Para descobrir
quem emite qualquer aviso do Qt, mesmo no build Release, rode com
`QT_MESSAGE_PATTERN='[%{category}] %{message} || %{backtrace depth=14 separator=" <- "}'`.
As funções do Qt aparecem com nome; as do surr, como `?surr?`. Com
`QT_QPA_PLATFORM=offscreen` a prévia roda sem mostrar nada na tela. Destruir o
controlador antes do `app` calaria o aviso. Isso não foi feito porque não há
defeito de uso (`decision-projeto-congelado.md`).

Também vistos no journal, vindos do processo da janela de configurações, sem
efeito no uso (a janela aplicou as configurações) e não rastreados:
`Failed to open VDPAU backend libvdpau_nvidia.so` na abertura e
`queue … destroyed while proxies still attached` logo depois do OK.

**Evidência:** `QT_QPA_PLATFORM=offscreen QT_MESSAGE_PATTERN=… build/bin/surr --preview`
saiu com rc 0 e esse rastro; `grep` sem `disconnect` no `OverlayController.cpp`
e sem tratamento de sinal em `src/`; journal da unidade
`app-br.com.cepify.Surr@autostart.service` sem a linha (2026-12-01).
