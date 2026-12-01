---
name: Behavior em propriedade readonly derruba o componente inteiro
description: "Invalid property assignment … read-only" em tempo de execução; o tipo vira "unavailable" em quem o usa, e o qmllint não acusa.
type: project
category: gotcha
date: 2026-12-01
---
`Behavior on x` exige que `x` seja gravável. Numa propriedade `readonly`, o QML
recusa ao carregar — e quem paga é toda página que usa o componente.

**Problema/Contexto:** o puxador do `SliderControl` tinha
`readonly property real size: …` e `Behavior on size { … }`. O `qmllint -W 0`
passou limpo; o `surr-snapshot` acusou
`SliderControl.qml:68:9: Invalid property assignment: "size" is a read-only
property` e, nas páginas, `Type SliderControl unavailable`: Vocabulário e Áudio
sem o controle.

**Por que importa:** o lint não pega, e o sintoma aparece longe da causa (na
página, como tipo indisponível). Sem o check `qml` (instantâneos sem aviso), a
página sairia quebrada.

**Como aplicar:** propriedade animada por `Behavior` é `property`, nunca
`readonly property`. Componente novo só se dá por pronto depois do
`surr-snapshot` sem aviso, não só do lint.

**Evidência:** `surr-snapshot --exemplos` falhou com os 4 avisos acima em
2026-12-01; passou depois de trocar para `property real knobSize`. Reprodução
mínima no `qmltestrunner` (Qt 6.10.2): `readonly property real size` + `Behavior
on size` → `compile()` falha com a mesma mensagem; `property real size` (o mesmo
nome, gravável) + `Behavior` carrega e anima — o problema é o `readonly`, não o
nome.
