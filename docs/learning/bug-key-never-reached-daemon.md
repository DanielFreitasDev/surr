---
name: A chave salva na janela não chegava ao daemon, e o "Testar conexão" dizia OK
description: o daemon guardava a chave em cópia; o reloadSettings agora relê o KWallet (applySecrets) e salvar a chave avisa o daemon.
type: project
category: bug
date: 2026-09-01
---
<!-- Migrado do LEARNING.md antigo em 2026-11-30 (plano 0.2, F1.4), com o texto original preservado abaixo. -->

### 2026-09-01 — A chave salva na janela não chegava ao daemon, e o "Testar conexão" dizia OK

**Categoria:** Bugs e soluções

**Problema/Contexto:** Trocado o serviço para *Whisper próprio* e salva a chave,
o botão *Testar conexão* respondeu **"Conexão OK"** — e o ditado seguinte falhou
com *"A chave de Whisper próprio não está configurada."*

Três carimbos de tempo fecham o caso sozinhos:

```
daemon subiu ......  2026-08-31 17:50:12   ps -o lstart= -p 3027
surrrc gravado ....  2026-09-01 08:27:13   provider=cepify; o log traz "configurações recarregadas"
carteira gravada ..  2026-09-01 08:27:40   a chave, 27 s DEPOIS do reload
```

O daemon lê as chaves **uma vez**, no `readyChanged` do `SecretStore`, e as
entrega aos providers — que as guardam em cópia. O `reloadSettings` relia o
`surrrc` e reescolhia o provider ativo (por isso a bandeja já dizia "Serviço:
Whisper próprio"), mas nunca voltava à carteira. O `CepifyProvider` do daemon
seguia com a string vazia lida na véspera, e `isConfigured()` é
`hasApiKey() && endpoint.isValid()`.

O "Conexão OK" não mentia: o teste roda no processo `--settings`, que acabara de
gravar a chave e a relê na hora. Os dois processos discordavam, e cada um estava
certo sobre si mesmo.

Havia um segundo buraco no mesmo caminho: a chave fica **fora** do rascunho
(tem botão próprio), e `apply()`/`applyAndClose()` começam com
`if (!isDirty()) return;`. Quem salvasse só a chave e clicasse OK não dispararia
`reloadSettings` nenhum — nem com o lado do daemon já consertado.

**Solução ou insight:** Um conserto de cada lado, espelhando o que já se fez com
a configuração:

- `ApplicationController::applySecrets()`, irmã da `applyLiveSettings()`, junta
  num lugar só o que empurra as chaves para os providers; o `reloadSettings`
  chama-a antes do `selectActiveProvider()`, que é quem recalcula a bandeja.
- Salvar ou apagar uma chave na janela agora avisa o daemon, pelo fecho comum
  `secretChanged()`. Ali a janela continua aberta, então disparar e esquecer
  basta — é o OK que precisa esperar o watcher (ver *Sair do processo descarta a
  mensagem D-Bus assíncrona*).
- `SecretStore::refresh()`: no KWallet não faz nada, porque cada `read()` já é
  uma ida ao kwalletd; quem precisava era o refúgio em disco (`secrets.json`),
  lido uma vez só no `open()` — e quem grava as chaves é outro processo. Sem
  ele, o conserto valeria só para quem tem KWallet.

Depois: daemon reiniciado pela unidade do autostart, bandeja com "Pronto" e
"Serviço: Whisper próprio" — com a chave faltando, `selectActiveProvider()` poria
"Configuração pendente" —, e `surr-probe-transcribe <wav> cepify` voltando
**HTTP 200** do servidor real, com a chave lida da carteira.

Observação medida de lado, deixada como está por causa do congelamento: o
`cycleAborted` põe a bandeja em `Idle` incondicionalmente. Foi por isso que ela
dizia "Pronto" mesmo sem chave — o primeiro ditado com erro apagou o
"Configuração pendente" que o `selectActiveProvider()` tinha acabado de pôr.

**Por que importa:** O defeito é, de novo, *uma cópia em memória que ninguém
avisou* — e o `CLAUDE.md` já trazia a regra: "valor novo que alguma peça guarde
em cópia entra no `applyLiveSettings()`". Só que ela foi escrita pensando em
configuração, e a chave não é configuração: mora em outro armazém, tem outro
botão, e escapou justamente da regra que existia para pegá-la. **A lista de
"quem guarda cópia" é por cópia, não por arquivo** — se o valor atravessa os dois
processos, tanto faz se ele veio do `surrrc` ou do KWallet.

E o diagnóstico tinha um agravante: o teste verde. **Um teste que roda no
processo errado não mede o que o usuário vai usar, mede o processo que o
executa.** Vale para o *Testar conexão* e para qualquer botão de autodiagnóstico
numa arquitetura de dois processos.
