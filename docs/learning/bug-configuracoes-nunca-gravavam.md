---
name: A janela de configurações nunca gravava nada no disco
description: sem botão de salvar, nada chegava ao surrrc; o modelo OK/Aplicar/Cancelar com rascunho e reloadSettings nasceu daqui.
type: project
category: bug
date: 2026-08-31
---
<!-- Migrado do LEARNING.md antigo em 2026-11-30 (plano 0.2, F1.4), com o texto original preservado abaixo. -->

### 2026-08-31 — A janela de configurações nunca gravava nada no disco

**Categoria:** Bugs e soluções

**Problema/Contexto:** A tela não tinha botão de salvar, o que sugeria
"aplica na hora". Não aplicava nunca. Nada do que fosse mudado ali chegava ao
`surrrc` — e o sintoma mais claro é que, depois de meses de uso,
`~/.config/surrrc` **não existia**.

Três coisas empilhadas:

1. `SettingsBackend::save()` existia, era `Q_INVOKABLE`, e **nenhum lugar do
   QML o chamava** (`grep -o "backend\.[A-Za-z_]*"` listava 25 chamadas; `save`
   não estava entre elas).
2. Sobraria o `KConfig` sincronizar no destrutor, mas `main.cpp` fazia
   `new surr::SettingsWindow` sem pai e nunca deletava — nenhum destrutor
   rodava.
3. E mesmo que gravasse, o daemon não veria: ele tem o `KConfig` dele, lido na
   partida, e não havia `reparseConfiguration` nem `KConfigWatcher` no projeto.
   Pior, o `shutdown()` dele chamava `save()` com a cópia velha em memória —
   despejaria o valor antigo por cima do novo.

Medido com o binário real, num `XDG_CONFIG_HOME` limpo e uma sonda temporária
que mudava um valor pelo caminho completo (QML → backend → `Settings` →
`KConfig`) e saía como se a janela fosse fechada:

```
qml: SONDA: minimumHoldMs agora e 999 - saindo
>>> surrrc NAO EXISTE — a alteracao SE PERDEU
```

**Solução ou insight:** Modelo OK/Aplicar/Cancelar, como os apps do Plasma.
O `SettingsBackend` ganhou um rascunho (`Draft draft` + `Draft stored`): o QML
escreve no rascunho e só o Aplicar empurra para o `Settings`, chama `save()`
(que é o `sync()` — sem ele o `writeEntry` fica só em memória) e avisa o daemon
por D-Bus em `/Control.reloadSettings`, que faz `reparseConfiguration` e
repassa os valores às peças. O `save()` do `shutdown()` saiu.

Duas decisões que parecem detalhe e não são:

- **"Sujo" é comparação (`draft != stored`), nunca uma marca de "mexeu".**
  É o que faz o botão Aplicar *apagar sozinho* quando o valor volta ao
  original. Sem isso ele deixa de servir para o que o usuário realmente usa:
  esbarrar num controle e enxergar que esbarrou.
- **O Aplicar empurra só os campos que mudaram.** `setAutostart` escreve (ou
  apaga) o `.desktop` do autostart; reescrever esse arquivo por causa de outra
  opção da mesma tela seria efeito colateral gratuito.

As chaves de API ficam fora do rascunho de propósito: têm botão próprio, vão
para o KWallet na hora, e o Cancelar não as desfaz.

**Por que importa:** O bug era invisível pelos dois lados. Pela interface,
"não tem botão de salvar" se lê como "salva sozinho". Pelo código, existe um
`save()` com cara de que alguém o chama. E o teste que pegaria isso não é ler o
código: é abrir, mudar, fechar e **olhar o arquivo**. Vale a regra: onde não
houver botão de salvar, verifique o disco, não a intenção do código.
