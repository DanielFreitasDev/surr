---
name: A cápsula só aparece depois de o KWin dizer qual é a tela ativa
description: o show() espera a resposta de activeOutputName por D-Bus; sem barramento de sessão a cápsula nunca aparece. Instantâneo usa grabWindow, que não precisa do show.
type: project
category: gotcha
date: 2026-12-01
---
Teste da cápsula **na tela** precisa do barramento de sessão. Teste que só
fotografa não precisa.

**Problema/Contexto:** para conferir o "Ver na tela", rodei `surr --preview`
num Xvfb com `DBUS_SESSION_BUS_ADDRESS` apontando para um socket inexistente,
o isolamento usual dos testes. A cápsula nunca apareceu: nenhuma janela
mapeada e a tela preta.

**Causa:** o `showOnActiveScreen()` pergunta ao KWin a saída ativa
(`activeOutputName`) e só chama `show()` quando a resposta chega. Sem
barramento, a chamada nem é criada, e o `QDBusPendingCallWatcher` nunca avisa o
fim. Com o barramento da sessão, sem KWin que conheça as telas do Xvfb, o
código cai na tela principal e mostra. O `surr-snapshot` não sofre disso,
porque o `grabWindow()` renderiza a cena sem a janela estar visível.

**Também visto:** com o LayerShellQt compilado, `Window::get()` devolve objeto
também no X11 ("is not a wayland window"). O ramo de posicionamento do X11, no
`placeOn()`, nunca roda, e no Xvfb a janela nasce no canto de cima à esquerda.
É anterior à 0.4 e não afeta o Plasma no Wayland.

**Como aplicar:** para ver a cápsula de verdade num Xvfb, rode com o
barramento da sessão; a pergunta ao KWin é só leitura. Para testar a lógica, use
`grabWindow()` ou propriedades, como o `OverlayAppearanceTest`.

**Evidência:** `xwininfo -root -tree` sem a janela da cápsula com o barramento
falso, e a cápsula na foto com o da sessão (2026-12-01).
