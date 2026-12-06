---
name: Sair do processo descarta a mensagem D-Bus assíncrona
description: NoBlock/asyncCall só enfileiram; sair logo depois perde a mensagem. Espere o QDBusPendingCallWatcher; Qt.quit() não fecha QQuickView.
type: project
category: gotcha
date: 2026-08-31
---
<!-- Migrado do LEARNING.md antigo em 2026-11-30 (plano 0.2, F1.4), com o texto original preservado abaixo. -->

### 2026-08-31 — Sair do processo descarta a mensagem D-Bus assíncrona

**Categoria:** Pegadinhas de ambiente, dependências ou bibliotecas

**Problema/Contexto:** Ao ligar o Aplicar/OK das configurações ao
`reloadSettings` do daemon, o botão OK gravava o arquivo e **o daemon não
recebia nada**. O código era o mesmo padrão do `configureShortcut`, que
funciona:

```cpp
QDBusConnection::sessionBus().call(message, QDBus::NoBlock);
```

A diferença não estava na chamada, e sim no que vinha depois: o OK encerra o
processo em seguida. `NoBlock` (e o `asyncCall`) só enfileiram a mensagem; quem
a escreve no socket é a volta ao event loop. Saindo na mesma linha, ela morre
com o processo. O `configureShortcut` nunca sofreu disso porque a janela
continua aberta.

Medido, com o daemon logando cada reload: botão Aplicar (janela segue aberta) →
o daemon vê o valor novo; botão OK (`apply()` + saída imediata) → nenhum reload
no log, mas o `surrrc` gravado. Grave só metade, e o sintoma vira "às vezes
pega, às vezes não".

**Solução ou insight:** Quando a saída vem logo depois, use `asyncCall` e espere
o `QDBusPendingCallWatcher` antes de sair — não é event loop aninhado, é o loop
normal continuando a girar até o sinal chegar. Com um `QTimer::singleShot` de
rede, para a janela não ficar presa se nada voltar.

No caminho oposto, quando a janela **fica** aberta, o disparo e esquecer basta.

Junto veio outra: `Qt.quit()` no QML **não fecha** uma `QQuickView`. Ele emite
`QQmlEngine::quit`, e a ligação com o `QCoreApplication` só é automática no
`QQmlApplicationEngine`. Com a `QQuickView` é preciso conectar à mão:

```cpp
connect(m_view->engine(), &QQmlEngine::quit, qApp, &QCoreApplication::quit);
```

**Por que importa:** As duas falham em silêncio e do mesmo jeito — o clique
"funciona", nada aparece no log, e o efeito simplesmente não acontece. E as
duas só se manifestam no botão que fecha a janela, que é justamente o caminho
que ninguém testa por último.
