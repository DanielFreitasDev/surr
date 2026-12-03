---
name: QVERIFY dentro de função auxiliar só sai dela
description: a falha num QVERIFY/QCOMPARE de uma função auxiliar do teste não encerra o caso; um laço que esperava o efeito girou sem fim e o log encheu o /tmp (tmpfs de 7,7 GB) com 7,4 GB.
type: project
category: gotcha
date: 2026-12-03
---
No QtTest, `QVERIFY`, `QCOMPARE` e `QTRY_*` falham com um `return` na função
em que estão. Numa função auxiliar (`runUntilInstalled()`), o caso de teste
segue em frente, num estado que não é o que ele supõe.

**Problema/Contexto:** na prova de vermelho do `updatesupervisor` (plano 0.9),
um defeito plantado fez falhar uma conferência dentro de uma auxiliar. O caso
continuou num `while (!acoes.contains("write rollback")) answerHealth({});`,
cada volta imprimiu uma falha, e em 120 s (até o `timeout`) o log tinha
7,4 GB. Ele estava no rascunho da sessão, que mora no `/tmp`, um tmpfs de
7,7 GB nesta máquina: a memória do sistema acabou junto com o espaço.

**Por que importa:** o sintoma aparece longe da causa ("disco cheio"), e só
nas provas de vermelho, quando a auxiliar falha de propósito.

**Como aplicar:**
- Depois de cada auxiliar, saia do caso se ela falhou: `if
  (QTest::currentTestFailed()) return;`. O `tests/UpdateSupervisorTest.cpp`
  faz isso com a macro `SURR_STEP(chamada)`.
- Laço que espera um efeito tem limite de voltas e confere o efeito depois.
- Prova de vermelho de teste novo roda com teto de arquivo, num subshell:
  `(ulimit -f 20480; QT_QPA_PLATFORM=offscreen timeout 120 build-dev/bin/teste > log 2>&1)`.
  Na suíte inteira, não: o `mediadecode` e o `modelspage` criam arquivos
  grandes de propósito e morrem com `SIGXFSZ`.

**Evidência:** `updatesupervisor-vermelho.log` com 7.400.271.872 bytes e o
`/tmp` em 100 % (2026-12-03). Com o `SURR_STEP`, o mesmo defeito deu um log de
6,9 KB e 13 falhas limpas.
