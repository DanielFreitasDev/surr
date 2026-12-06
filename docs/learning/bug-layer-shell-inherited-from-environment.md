---
name: A janela de configurações herdava o layer-shell pelo ambiente, não pelo código
description: useLayerShell() é uma variável de ambiente que o QProcess repassa ao filho; o --settings faz qunsetenv.
type: project
category: bug
date: 2026-08-31
---
<!-- Migrado do LEARNING.md antigo em 2026-11-30 (plano 0.2, F1.4), com o texto original preservado abaixo. -->

### 2026-08-31 — A janela de configurações herdava o layer-shell pelo ambiente, não pelo código

**Categoria:** Bugs e soluções

**Problema/Contexto:** Aberta pela bandeja, a janela de configurações vinha em
tela cheia, sem borda e sem os botões de fechar/minimizar/maximizar. O código
parecia correto e continha a defesa explícita: `main.cpp` decide o modo antes
de criar o `QApplication` e só chama `LayerShellQt::Shell::useLayerShell()`
quando **não** é `--settings`; `ApplicationController::openSettings()` ainda
lança um processo separado, com o comentário dizendo exatamente por quê. Nada
disso adiantava.

A causa é que `useLayerShell()` **não é uma chamada de API** — é um
`qputenv("QT_WAYLAND_SHELL_INTEGRATION", "layer-shell")`:

```
$ strings /usr/lib/x86_64-linux-gnu/libLayerShellQtInterface.so.6 | grep SHELL_INTEGRATION
QT_WAYLAND_SHELL_INTEGRATION
```

Ou seja, ela muda o **ambiente do daemon**, e o `QProcess::startDetached`
repassa esse ambiente ao filho. O processo de configurações pulava a chamada e
mesmo assim nascia com a variável posta:

```
$ tr '\0' '\n' < /proc/$(pgrep -x surr | tail -1)/environ | grep SHELL_INTEGRATION
QT_WAYLAND_SHELL_INTEGRATION=layer-shell
```

Rodar `surr --settings` direto do terminal **não reproduz** — ali a variável
não existe. Por isso o defeito só aparece no caminho real de uso.

**Solução ou insight:** `qunsetenv("QT_WAYLAND_SHELL_INTEGRATION")` no
`main.cpp`, no modo `--settings`, antes do `QApplication`. Fica fora do
`#ifdef SURR_HAS_LAYERSHELL` de propósito: a variável pode chegar pelo
ambiente mesmo num build sem LayerShellQt. Corrigir no lado que **recebe**
cobre todos os caminhos de lançamento; corrigir só no `startDetached` cobriria
um.

Verificação — o veredito é o protocolo Wayland, não a aparência:

```bash
env QT_WAYLAND_SHELL_INTEGRATION=layer-shell WAYLAND_DEBUG=1 \
    timeout 6 surr --settings 2>&1 |
  grep -oE 'zwlr_layer_surface_v1|xdg_toplevel' | sort | uniq -c
```

Antes: 9 × `zwlr_layer_surface_v1`. Depois: zero — só `xdg_toplevel`, que é
janela normal decorada. Cuidado ao ler: `zwlr_layer_shell_v1` continua
aparecendo 2 vezes porque é o `wl_registry.global` anunciando o protocolo;
quem denuncia a superfície criada é `zwlr_layer_surface_v1`.

Nota de lado: o compilador avisa que `useLayerShell()` está **deprecado desde
o LayerShellQt 6.6** — *"Calling useLayerShell is not needed since Qt 6.5"*.
Deixar de chamá-la eliminaria a variável de ambiente na origem, mas isso muda
como a cápsula obtém a superfície dela e não foi testado ponta a ponta.

**Por que importa:** É o modo de falha que nenhuma leitura de código pega. A
separação em dois processos existe justamente para isolar o layer-shell, o
comentário no `openSettings()` explica isso corretamente, e ainda assim o
isolamento vazava — porque o mecanismo real da biblioteca é ambiente herdado,
não estado de processo. Regra geral para este projeto: **antes de confiar que
um `QProcess` isola alguma coisa, verifique se a biblioteca não trabalha por
variável de ambiente** — `execve` copia o ambiente do pai, e nenhuma barreira
de código intercepta isso. E `/proc/<pid>/environ` mostra o ambiente do
`exec`, então ele nunca reflete um `qunsetenv` posterior: para conferir a
correção é preciso olhar o efeito (o protocolo), não a variável.
