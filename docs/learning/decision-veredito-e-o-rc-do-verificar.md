---
name: O veredito de "pronto" é o código de saída do verificar.sh
description: pronto é o verificar.sh sair 0; só entra check que a máquina decide sozinha e que se sabe deixar vermelho.
type: project
category: decision
date: 2026-08-31
---
<!-- Migrado do LEARNING.md antigo em 2026-11-30 (plano 0.2, F1.4), com o texto original preservado abaixo. -->

### 2026-08-31 — O veredito de "pronto" é o código de saída do `verificar.sh`

**Categoria:** Decisões de arquitetura

**Problema/Contexto:** "Analise e veja se está tudo certo" é ordem de busca, não
teste: sempre sobra alguma coisa, e cada sessão limpa reencontra o que a sessão
anterior já tinha considerado e aceito. Auditoria sem critério determinístico
não termina.

**Solução ou insight:** O contrato ficou em `ACEITACAO.md` e o juiz em
`./verificar.sh` — 12 checks, sai 0 só se todos passarem. As regras que
importam:

- **Só entra check que a máquina decide sozinha.** Nada de rede: um check que
  depende do proxy ou da Groq daria "FALHOU" sem o projeto ter defeito.
- **Cada check tem uma resposta para "o que eu quebraria para deixá-lo
  vermelho?"** Sem essa resposta, o check é decoração e sai da lista.
- **O que depende de humano vai para "Só eu julgo"** e é marcado **uma vez** —
  é a memória que a sessão limpa não tem. O ditado ponta a ponta mora ali:
  no Wayland não dá para simular a tecla Pause.
- **"NÃO faz parte" e "Limitações aceitas" são definitivos.** Nada listado
  neles volta a ser relatado como achado.

Três checks cobrem promessas que nenhum teste unitário alcançava: `sem-x11`
(o ferramental de X11 falha em silêncio e é o que uma sessão futura mais tende
a reintroduzir "para consertar a colagem"), `sem-bloqueio` (event loop aninhado
reordena `Activated`/`Deactivated` e quebra o push-to-talk) e `log-limpo`
(chave, token ou texto ditado num `qCDebug`).

**Por que importa:** Tira o veredito da opinião e põe num `rc`. "Pronto" deixa
de ser "ninguém acha mais nada", que é infalsificável, e passa a ser
"`./verificar.sh` sai 0". Sem isso, cada rodada de revisão mexe em código que
já funciona — e o risco de regressão passa a ser maior que o de defeito
remanescente. Protocolo completo: o próprio `ACEITACAO.md` e, na versão 0.2,
`docs/plano/PLANO.md` com `docs/plano/AUDITORIA.md`.

*Correção em 2026-11-30:* a versão original apontava para
`~/desenvolvimento/documentacao/PROMPT_DE_VERIFICACAO.md`, que não existe mais.
