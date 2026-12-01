---
name: O estado da cápsula atravessa a fronteira QML↔C++ como inteiro cru
description: OverlayController::State cruza para o QML como int; valor novo só no fim do enum, conferido pelo check qml-enum.
type: project
category: decision
date: 2026-08-31
updated: 2026-12-01
---
<!-- Migrado do LEARNING.md antigo em 2026-11-30 (plano 0.2, F1.4), com o texto original preservado abaixo. -->

### 2026-08-31 — O estado da cápsula atravessa a fronteira QML↔C++ como inteiro cru

**Categoria:** Decisões de arquitetura

**Problema/Contexto:** `OverlayController` empurra o estado para o QML com
`rootObject()->setProperty("state", static_cast<int>(state))`, e
`src/qml/Overlay.qml` declara `property int state: 0` com a tabela do
mapeamento num comentário (`0 Hidden · 1 Preparing · 2 Recording · 3
Transcribing · 4 Success · 5 Error`). Não há `Q_ENUM` registrado no contexto
QML, nem objeto de contexto: a `QQuickView` da cápsula é criada em C++ sem
`setContextProperty`, de propósito, para manter mínima a interface entre as
camadas.

**Solução ou insight:** É acoplamento deliberado, e a compensação é que
`OverlayController::State` e o `Overlay.qml` **mudam sempre juntos**.
Reordenar ou inserir um valor no meio do enum não gera erro de compilação nem
aviso de runtime — a cápsula simplesmente mostra o estado errado, e o
`--preview` é a forma rápida de conferir:

```bash
surr --preview     # percorre preparando → gravando → transcrevendo → pronto
```

Valor novo entra **no fim** do enum, nunca no meio.

**Por que importa:** É a única fronteira do projeto sem verificação do
compilador — em todo o resto, a separação das camadas é imposta pelo linker
(`surr_core` não linka `Qt6::DBus`, então um include errado vira erro de
compilação). Saber onde a rede de proteção termina é o que decide onde olhar
quando a cápsula "fica esquisita" sem nenhum log de erro.

*Atualização:* essa fronteira deixou de ser não verificada. O check `qml-enum`
do `verificar.sh` compara nome, ordem e índice dos dois lados e exige que o
`Overlay.qml` trate todos os estados.

*Atualização (2026-12-01, 0.4):* a tabela e a tradução do inteiro mudaram para
`src/qml/capsules/CapsuleView.qml`. O `Overlay.qml` virou só a raiz da janela
(`CapsuleView {}`), e os estilos da cápsula leem a fase (`phase`), nunca o
inteiro. O check `qml-enum` lê o `CapsuleView.qml` e reprova estilo que compare
o inteiro cru. Provado vermelho em três defeitos plantados: estilo com
`s.state === 2`, estado sem nenhum tratamento e tabela fora de ordem.
