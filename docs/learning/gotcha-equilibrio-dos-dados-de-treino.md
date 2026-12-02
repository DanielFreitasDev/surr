---
name: Os dados de treino precisam do tamanho e do equilíbrio do uso real
description: no ajuste fino do E2B, a fala do treino tinha mediana de 36 palavras contra 9 nos casos, e "ponto de exclamação" aparecia mais como palavra que como comando; a perda de validação não acusa nenhum dos dois. Corrigir no r3 resolveu o caso visado sem mudar o total. Confira com o equilibrio.py.
type: project
category: gotcha
date: 2026-12-02
---
Antes de treinar, conte o tamanho da fala e, para cada comando falado,
quantos exemplos o convertem e quantos o mantêm como palavra
(`tools/ajuste-fino/equilibrio.py <pasta do conjunto>`). A perda de validação
não mostra nenhum dos dois desequilíbrios, porque é medida sobre dados com o
mesmo desequilíbrio.

**Problema/Contexto:** dois desequilíbrios apareceram nas rodadas do ajuste
fino do Gemma 4 E2B (`tools/ajuste-fino/`, ACHADOS §21).

1. **O tamanho da fala.** O gerador escreve textos de várias frases. No r2, a
   fala tinha mediana de 36 palavras e só 5,6% dos exemplos tinham até 12.
   Os 103 casos de `ditado.json` e `ditado-dev.json`, como a maioria dos
   ditados de um push-to-talk, têm mediana de 9, e 84 deles têm até 12.
2. **O fenômeno que compete com um comando.** Para ensinar que "tem ponto de
   interrogação demais nesse texto" não leva "?" (`dev-cmd-assunto`), o
   gerador passou a escrever textos que falam de pontuação. Com 4 falas por
   texto, o r2 ficou com "ponto de exclamação" como palavra em 162 exemplos e
   como comando (vira "!") em só 73. No passo 40 do r2, o "ponto de
   exclamação" ditado no fim do `dev-longo` virou ponto final.

**O que o r3 mudou, e o que mediu:** `monta.py --curtos 4000` (frases
avulsas, mediana de 11 palavras), 2 falas por texto que fala de pontuação e
"!" ditado acrescentado no modo comandos. A mediana da fala caiu para 25
palavras, com 10,8% até 12. O "ponto de exclamação" passou a 521 comandos contra 123
palavras, e o `dev-longo` passou já no passo 40. O total não mudou: o r3
gravado no Q4_0 fez 52/53 e 48/50, contra 52/53 e 49/50 do r2. Com menos
textos sobre pontuação, "ponto de interrogação" como palavra caiu de 133 para
91 exemplos, e o `dev-cmd-assunto` falhou no passo 80 e no r3 gravado.

**Por que importa:** os sinais são fracos. Entre um ponto e outro do mesmo
treino, 1 ou 2 casos vão e voltam, e o r2 acertou parênteses em todo ponto
com 70 comandos contra 119 palavras. A contagem é barata e mostra o
desequilíbrio antes de gastar 80 minutos de placa. O que ela não prova é que
corrigi-lo melhora o total.

**Como aplicar:** rode o `equilibrio.py` depois do `monta.py`. Fenômeno novo
entra com poucas falas por texto, e o comando que ele imita ganha exemplos.
Não persiga um caso que vai e volta entre pontos: os 103 casos não separam
esse efeito do ruído.

**Evidência:** `tools/ajuste-fino/PLANO.md`, diário de 12h40 a 15h00;
`tools/ajuste-fino/out/r2*-cpu-*.txt`, `r3*-cpu-*.txt` e `r3p*-cpu-*.txt`;
contagens do `equilibrio.py` sobre `dados/r2/treino.jsonl` e
`dados/r3/treino.jsonl` (fora do git, em `~/.local/share/surr-ajuste-fino/`).
