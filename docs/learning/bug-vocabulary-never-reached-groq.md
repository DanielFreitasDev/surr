---
name: "GETRAN" saía G-Tran/GTRAN: o Vocabulário não chegava à Groq
description: o Vocabulário só ia como hotwords ao servidor próprio; na Groq vai como prompt com ponto final, e o TextReplacer garante a grafia.
type: project
category: bug
date: 2026-11-04
---
<!-- Migrado do LEARNING.md antigo em 2026-11-30 (plano 0.2, F1.4), com o texto original preservado abaixo. -->

### 2026-11-04 — "GETRAN" saía G-Tran/GTRAN: o Vocabulário não chegava à Groq

**Categoria:** Bugs e soluções

**Problema/Contexto:** O usuário dita o nome do projeto "GETRAN" e recebe
`G-Tran`, `gtran`, `GTRAN` ou `G-TRAN`. O campo **Vocabulário** existia para
isso, mas só aparecia com o Whisper próprio e só virava `hotwords`, campo
exclusivo daquele servidor. Com a Groq nada era enviado: o
`Options::prompt` existia no `OpenAiCompatibleProvider`, e ninguém o
preenchia.

**Solução ou insight:** Duas camadas.

- Na Groq, o Vocabulário vai como `prompt`, **com ponto final acrescentado**
  (o motivo está na entrada de *Abordagens que NÃO funcionaram*).
- **Substituições** (`TextReplacer`, em `surr_core`): uma regra por linha,
  `G-Tran, GTRAN, Getran = GETRAN`, palavra inteira, sem diferenciar
  maiúsculas, aplicada no `finished` do provider, antes da máquina de estados.
  É o que garante o resultado nos dois serviços. Ela é lida do `Settings` a
  cada ciclo, sem cópia guardada, então o `reloadSettings` basta e o
  `applyLiveSettings()` não precisa saber dela.

A sonda `surr-probe-transcribe <wav> groq "<vocabulário>"` imprime `texto`
(o que a API devolveu) e `corrigido` (depois das regras do `surrrc`). É o
jeito de medir os dois sem precisar ditar.

**Por que importa:** Campo que só funciona num dos serviços, sem aviso
nenhum no outro, é o mesmo padrão de falha silenciosa do resto do projeto: a
configuração existe, o usuário a preenche, e nada acontece.
