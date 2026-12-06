---
name: Quem derruba a sessão do portal tem de ser um caminho só
description: dois detectores da mesma falha se atropelavam; derrubar tem um dono só, reabrir passa pela mesma guarda active||opening.
type: project
category: decision
date: 2026-08-31
---
<!-- Migrado do LEARNING.md antigo em 2026-11-30 (plano 0.2, F1.4), com o texto original preservado abaixo. -->

### 2026-08-31 — Quem derruba a sessão do portal tem de ser um caminho só

**Categoria:** Decisões de arquitetura

**Problema/Contexto:** Há dois detectores para a morte da sessão de colagem: o
vigia do portal (reiniciou → refaz) e o `EisInjector::disconnected` (o descritor
morreu → refaz, com espera de 2 s, 4 s, 8 s e teto de três tentativas). Enquanto
o vigia desistia sozinho — o `open()` dele voltava cedo porque `active` ficava
preso em true na sessão morta —, os dois nunca se encontravam. Ao consertar isso
(o vigia passou a fechar antes de reabrir), eles começaram a se atropelar: o
vigia refazia a sessão em 1,5 s, a tentativa do EIS acordava em 2 s e **fechava
a sessão boa** para abrir outra, e cada derrubada alimentava a tentativa
seguinte. Um reinício do portal virou quatro sessões em 14 s, terminando em

```
surr.inject: EIS caiu 3 vezes; desistindo da colagem automática
```

— notificação de erro na cara do usuário, com a colagem voltando a funcionar no
segundo seguinte.

**Solução ou insight:** O `close()` saiu da tentativa adiada e foi para o
instante da desconexão, que é onde a informação existe: o descritor morreu, logo
a sessão morreu. A parte adiada virou só `open()`, e a guarda `active || opening`
decide — se outro caminho já refez, o pedido vira o silêncio que deve ser.
A regra: **derrubar tem um dono só; reabrir pode ter vários, desde que todos
passem pela mesma guarda.**

**Por que importa:** É o preço de ter dois detectores para a mesma falha, e o
conflito não aparece nem no caminho feliz nem no de erro — só reiniciando o
portal com o daemon vivo e **contando as sessões** no log. Dois consertos
corretos, cada um defensável sozinho, produziram um defeito novo; e ele se
manifesta como erro visível ao usuário justamente quando tudo, no fundo,
funcionou.
