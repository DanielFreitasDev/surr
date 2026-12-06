---
name: O prompt do Whisper sozinho não fixa a grafia de uma sigla
description: o prompt imita estilo, não obedece lista: "GETRAN" no prompt piorou para GTRAN; a garantia fica no pós-processamento.
type: project
category: failed
date: 2026-11-04
---
<!-- Migrado do LEARNING.md antigo em 2026-11-30 (plano 0.2, F1.4), com o texto original preservado abaixo. -->

### 2026-11-04 — O `prompt` do Whisper sozinho não fixa a grafia de uma sigla

**Categoria:** Abordagens que NÃO funcionaram

**Problema/Contexto:** Para fazer "GETRAN" sair certo, a primeira tentativa
foi mandar o Vocabulário cru como `prompt` na Groq. Medido com a voz real do
usuário (tabela completa em `docs/ENVIRONMENT-FINDINGS.md` §16): sem prompt
saiu `Getran`; com prompt `GETRAN` saiu **`GTRAN`**, pior que sem nada.
`GETRAN.` acertou, `Vocabulário: GETRAN` deu `G-TRAN`, e uma lista de três
termos variou entre `G-TRAN`, `Getran.` e `GETRAN.`.

**Solução ou insight:** O `prompt` funciona como "texto anterior" para o
modelo: ele imita o estilo, não obedece a uma lista. Detalhes como o ponto
final mudam o resultado, e não há como saber de antemão qual formato serve
para cada palavra. Fica como empurrão (com o ponto final, que foi o que
acertou), e a garantia mora no `TextReplacer`, depois da transcrição.

**Por que importa:** "Ponha no prompt" é a resposta padrão para vocabulário
no Whisper, e com uma palavra sozinha ela chega a piorar. Antes de confiar no
prompt para outro termo, meça com a sonda: a coluna `texto` mostra o que o
modelo fez, a `corrigido` mostra o que vai ser colado.
