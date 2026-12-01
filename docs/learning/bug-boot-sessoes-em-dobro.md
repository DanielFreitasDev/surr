---
name: No boot, o surr nasce antes do portal e monta as sessões em dobro
description: o vigia do portal confunde a estreia do serviço com reinício; no boot isso duplicava as sessões e a bandeja negava a colagem.
type: project
category: bug
date: 2026-08-31
---
<!-- Migrado do LEARNING.md antigo em 2026-11-30 (plano 0.2, F1.4), com o texto original preservado abaixo. -->

### 2026-08-31 — No boot, o surr nasce antes do portal e monta as sessões em dobro

**Categoria:** Bugs e soluções

**Problema/Contexto:** Depois de um boot limpo, o menu da bandeja oferecia
"Autorizar colagem automática…" — como se a permissão nunca tivesse sido dada —
embora o ditado funcionasse e o texto colasse. O log do boot:

```
surr.portal: o portal reiniciou; refazendo as sessões
surr.shortcut: falha ao conectar sinais do portal: Activated= false Deactivated= false
surr.shortcut: atalho registrado; gatilho: "Pause"
surr.shortcut: atalho registrado; gatilho: "Pause"
surr.portal: sessão RemoteDesktop iniciada; teclado= true clipboard= true
surr.portal: EIS conectado
surr.portal: sessão RemoteDesktop iniciada; teclado= true clipboard= true
surr.portal: RemoteDesktop: "O compositor recusou a conexão de entrada (EIS): Session is already connected"
surr.portal: sessão de colagem indisponível: ...
```

O `QDBusServiceWatcher` do portal está em `WatchForOwnerChange`, e essa vigília
dispara **também quando o serviço aparece pela primeira vez**. No boot é
exatamente o que acontece: o autostart sobe o surr antes do
xdg-desktop-portal (pid 3027 contra 3052, no mesmo segundo), e a estreia do
`org.freedesktop.portal.Desktop` chega indistinguível de um reinício. O surr
então refazia as sessões por cima das que estavam nascendo — duas de
GlobalShortcuts e duas de RemoteDesktop. O compositor aceita uma conexão EIS
por sessão, recusou a segunda com *"Session is already connected"*, e o
`fail()` dela derrubou `active` e o rótulo da bandeja, enquanto a primeira
seguia viva e colando.

Reproduz no terminal, sem reiniciar o PC, bastando pôr o portal para nascer
depois:

```bash
systemctl --user stop app-br.com.cepify.Surr@autostart.service
systemctl --user stop plasma-xdg-desktop-portal-kde.service xdg-desktop-portal.service
surr          # a primeira chamada de portal reativa o serviço, e a estreia dispara o vigia
```

**Solução ou insight:** Um conserto de cada lado.

- O vigia guarda se já viu o portal com dono (`portalSeen`). Estreia — `oldOwner`
  vazio e nunca visto antes — não é reinício e não refaz nada.
- `RemoteDesktopSession::open()` ganhou a marca `opening`. `active` não servia de
  guarda porque só vira true no fim da cadeia (CreateSession → SelectDevices →
  RequestClipboard → Start → ConnectToEIS), que no boot medido levou 6 s — e os
  dois pedidos cabiam folgados nessa janela.

De brinde caiu o aviso `falha ao conectar sinais do portal`: era o segundo
`bind()` reassinando os mesmos sinais, e o Qt devolve `false` para assinatura
duplicada. Assinatura de sinal é match rule por nome de serviço, sobrevive ao
reinício do portal, e portanto se faz uma vez só.

Depois da correção, no mesmo cenário: um `atalho registrado`, uma `sessão
RemoteDesktop iniciada`, um `EIS conectado`, zero `Session is already
connected`, e a bandeja passando a dizer "Reconfigurar colagem automática…".

*Confirmado em boot de verdade (2026-08-31 17:50).* A corrida se repetiu com a
mesma folga do diagnóstico — surr às 17:50:12.275, `xdg-desktop-portal` às
17:50:12.523, 248 ms depois — e mesmo assim o log trouxe um `atalho
registrado`, uma `sessão RemoteDesktop iniciada`, um `EIS conectado`, e zero
`o portal reiniciou`, `falha ao conectar sinais`, `Session is already
connected` ou `sessão de colagem indisponível`. O boot anterior, com o mesmo
ordenamento, tinha dois de cada. Ler o rótulo da bandeja sem clicar nela:

```bash
# o :1.NN do daemon sai do RegisteredStatusNotifierItems, casando o pid
gdbus call --session --dest :1.61 --object-path /MenuBar \
  --method com.canonical.dbusmenu.GetLayout -- 0 -1 "['label']"
```

Cuidado com um falso alarme no log deste caminho: duas linhas de
`qt.qpa.services: Failed to register with host portal ... "Could not register
app ID: Connection already associated with an application ID"`. É o Qt
tentando registrar o app-id **depois** do `Registry.Register` do `main.cpp` e
sendo recusado — ou seja, o aviso é a prova de que o nosso registro chegou
primeiro. Preocupante seria o contrário.

**Por que importa:** O sintoma mentia nos dois sentidos — a bandeja negava uma
permissão que estava lá e funcionando. E nada disso aparece rodando `surr` na
mão, porque aí o portal já está de pé: é defeito exclusivo do boot, que é
justamente o único caminho por onde o programa realmente sobe.
