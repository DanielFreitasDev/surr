---
name: O teste settings não roda sem display; os outros rodam
description: linkar surr_platform puxa Qt6::Gui e o QTEST_MAIN cria QGuiApplication; sem sessão gráfica, use QT_QPA_PLATFORM=offscreen.
type: project
category: gotcha
date: 2026-08-31
---
<!-- Migrado do LEARNING.md antigo em 2026-11-30 (plano 0.2, F1.4), com o texto original preservado abaixo. -->

### 2026-08-31 — O teste `settings` não roda sem display; os outros rodam

**Categoria:** Pegadinhas de ambiente, dependências ou bibliotecas

**Problema/Contexto:** O `README.md` e o `src/CMakeLists.txt` afirmam que a
suíte do ctest é headless. Isso vale para os seis testes que linkam só
`surr_core`, mas **não** para `settings`, que linka `surr_platform`. Sem
display de verdade ele aborta antes do primeiro caso:

```
$ env -u DISPLAY -u WAYLAND_DISPLAY XDG_RUNTIME_DIR=/tmp/vazio ./build/bin/settings
This application failed to start because no Qt platform plugin could be initialized.
```

O mesmo comando em `./build/bin/statemachine` passa os 16 casos. A causa é o
`QTEST_MAIN`, que escolhe a classe de aplicação pelas macros de compilação:
`surr_platform` linka `Qt6::Gui` como PUBLIC, o CMake propaga `-DQT_GUI_LIB`
para o objeto do teste, e o `QTEST_MAIN` instancia um `QGuiApplication` em vez
de `QCoreApplication`.

Numa sessão Plasma normal isso passa despercebido: mesmo com `DISPLAY` e
`WAYLAND_DISPLAY` apagados, o plugin wayland acha o socket sozinho pelo
`XDG_RUNTIME_DIR`. Só um ambiente de verdade sem sessão gráfica expõe a falha.

**Solução ou insight:** Em máquina sem sessão gráfica (CI, contêiner, sessão
SSH), rode com `QT_QPA_PLATFORM=offscreen` — verificado, passa os 6 casos:

```bash
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
```

A regra geral: **um teste é headless até linkar algo que puxe `Qt6::Gui`.**
Teste novo que precise ser headless de verdade tem de ficar em `surr_core`.

**Por que importa:** Botar a suíte em CI sem isso dá uma falha que não
reproduz na máquina de ninguém. E é o primeiro sinal de que a fronteira das
camadas vazou: se um teste começou a precisar de `surr_platform`, vale
perguntar se a lógica testada não deveria estar em `surr_core`.
