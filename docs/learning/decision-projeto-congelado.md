---
name: O projeto congelado — auditoria nova só com pedido explícito ou defeito real de uso
description: regra de congelamento: sem auditoria espontânea; mudar só com pedido explícito do Daniel ou defeito real de uso.
type: project
category: decision
date: 2026-08-31
updated: 2026-12-01
---
<!-- Migrado do LEARNING.md antigo em 2026-11-30 (plano 0.2, F1.4), com o texto original preservado abaixo. -->

**Atualização em 2026-11-30:** o Daniel **descongelou** o projeto com um pedido
explícito, registrado em `docs/plano/PEDIDO.md` e executado pelo
`docs/plano/PLANO.md` (versão 0.2). A regra abaixo continua valendo para tudo o
que não estiver nesse pedido: nenhuma sessão abre auditoria por conta própria.
Ao fim do plano o projeto é congelado de novo, na 0.2.0 (o `ACEITACAO.md` traz a
linha em vigor).

**Atualização em 2026-12-01:** **congelado de novo, na versão 0.2.0**, com o
`./verificar.sh` em 20 checks verdes e a 0.2.0 instalada e funcionando. A regra
abaixo volta a valer inteira; o que ficou para depois está no
`docs/plano/RELATORIO.md` e nas pendências do `docs/plano/DIARIO.md`.

### 2026-08-31 — O projeto está CONGELADO: auditoria nova só com defeito real de uso

**Categoria:** Decisões de arquitetura

**Problema/Contexto:** O `ACEITACAO.md` termina com a linha

```
CONGELADO em 27d27aa — 2026-08-31. Só mexer com pedido explícito meu ou defeito
real de uso.
```

Ela foi escrita depois de uma rodada de verificação em ambiente limpo (sem
`DISPLAY`, sem `WAYLAND_DISPLAY`, sem variáveis de proxy) em que o
`./verificar.sh` saiu 0 nos 12 checks e nenhum P0 foi reproduzido — e depois de
o ditado ponta a ponta já estar marcado em "Só eu julgo".

**Solução ou insight:** Sessão nova neste repositório **não abre auditoria por
conta própria.** Nada de "analise e veja se está tudo certo" espontâneo, nada de
varrer o código atrás de melhoria. O que vale:

- pedido explícito do Daniel — aí faça só o que ele pediu;
- defeito real observado no uso — aí o defeito é o ponto de partida, não uma
  varredura;
- mudança de código de verdade — aí rode o `./verificar.sh` **inteiro** e cole a
  saída, sem canalizar o script — no zsh o `PIPESTATUS` não existe e o
  veredito some (ver a entrada dele em *Pegadinhas*).

Descongelar é decisão do Daniel, e apagar a linha do `ACEITACAO.md` faz parte
dela.

**Por que importa:** Este é o passo que fecha o loop de revisão sem fim (o
protocolo de verificação da época, que não existe mais como arquivo, existia
para matá-lo). A partir daqui, cada rodada extra
de revisão mexe em código que hoje passa: o risco de regressão ficou **maior**
que o de defeito remanescente. Uma sessão limpa não tem como saber disso lendo o
código — o código parece tão auditável quanto no primeiro dia. Por isso a nota
mora aqui, que entra no contexto sozinho, e não só no `ACEITACAO.md`, que alguém
precisa lembrar de abrir.
