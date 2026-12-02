---
name: O moc perde a classe quando uma string crua dentro dela tem aspa ímpar
description: R"(… " …)" no corpo de uma classe com Q_OBJECT faz o moc 6.10 gerar um .moc vazio, sem erro; o sintoma é "undefined reference to vtable" no linker.
type: project
category: gotcha
date: 2026-12-02
---
Uma string crua (`R"(…)"`) com número ímpar de aspas, escrita dentro do corpo
de uma classe com `Q_OBJECT`, faz o moc perder a classe inteira. Ele não dá
erro: só uma nota, e o `.moc` sai vazio.

**Problema/Contexto:** o teste `llmmodelinstaller` (plano 0.6) tinha os
corpos dos casos dentro da classe, com respostas JSON do Ollama falso em
strings cruas. O link falhou com `undefined reference to vtable for
LlmModelInstallerTest`, e o
`build-dev/tests/llmmodelinstaller_autogen/include/LlmModelInstallerTest.moc`
tinha 0 bytes. O moc é o 6.10.2 do Kubuntu 26.04.

**Por que importa:** o sintoma aponta para o lugar errado. O erro do linker
fala de vtable, o `cmake --build` passa pela nota do moc sem destaque, e a
string parece inocente.

**Como aplicar:** em classe com `Q_OBJECT` (testes inclusive), declare os
métodos na classe e defina os corpos fora dela, ou use strings comuns com
escape. Fora do corpo da classe, a mesma string crua não atrapalha. Linker
reclamando de vtable numa classe Qt: abra o `.moc` gerado antes de mexer no
CMake.

**Evidência:** reproduzido com `/usr/lib/qt6/libexec/moc` 6.10.2 em
arquivos mínimos (2026-12-02). Uma aspa solta (`R"(uma " aspa solta)"`)
dentro da classe deu 0 bytes e `note: No relevant classes found. No output
generated.`. Duas aspas em par, uma chave sem par, várias linhas ou a mesma
string numa função definida fora da classe geraram o `.moc` normalmente.
Correção: `tests/LlmModelInstallerTest.cpp`, com os casos definidos fora da
classe.
