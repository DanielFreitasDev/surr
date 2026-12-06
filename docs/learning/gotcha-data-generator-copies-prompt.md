---
name: O LLM que gera dados de treino copia os exemplos das regras
description: o gemma4:12b repetia o telefone e a data dos exemplos do pedido, escrevia "09h15" e "17h00", lista numerada numa linha e "X, quer dizer, Y" ambíguo, e nunca falava de pontuação sem pedido; sorteia-se de novo o valor copiado, normaliza-se a hora e recusa-se o que o rótulo não decide.
type: project
category: gotcha
date: 2026-12-02
---
Pedir a um LLM textos "no formato do Ditado natural" com exemplos de cada
regra faz o modelo devolver os próprios exemplos. Nos primeiros ~880 textos
do `generate_texts.py`, o gemma4:12b usou o telefone (11) 98765-4321 do pedido
em 2,4% deles e a data 22/10/2026 em vários. Um modelo treinado nisso
aprenderia que todo telefone é aquele.

Outros desvios medidos nos mesmos textos:

- hora com zero à esquerda ("09h15"), quando o prompt pede "9h15";
- hora cheia com zeros ("17h00", em ~1,5% dos textos), quando a regra 7 pede
  "17h". Passou despercebido até o r1 escrever "às 17h00" no fim do ditado
  longo: 66 das 5.601 saídas do treino tinham o formato errado;
- lista numerada na mesma linha ("1. x 2. y"), que a fala não sabe desfazer
  (14 recusas no gerador);
- "X, quer dizer, Y" e "X, ou melhor, Y" no texto limpo, que tanto podem ser
  explicação quanto autocorreção. O rótulo fica ambíguo.

**Solução:** o `speech.py` sorteia de novo todo telefone e a data copiada
antes de criar a fala, tira o zero da hora ("09h15" → "9h15", "17h00" →
"17h") e recusa os dois últimos casos.
O `generate_texts.py` recusa a lista numa linha só, a lista sem frase de
abertura e valores fora do formato.

**Armadilha vizinha, da hesitação:** o "é" de hesitação inserido sem
vírgulas vira verbo ("a parede é dele") e o rótulo, que o apaga, ensina a
apagar um verbo de verdade. Ele só entra entre vírgulas e nunca ao lado de
outro "é".

**O que o gerador não escreve sozinho também falta:** nos 1.429 textos do
r1, "vírgula" apareceu como assunto 14 vezes, "dois pontos" 8, e "ponto de
interrogação", "aspas" e "parênteses", nenhuma. O modelo treinado pôs "?" no
fim de "tem ponto de interrogação demais nesse texto" (`dev-cmd-assunto`). O
fenômeno precisa estar escrito na lista do `generate_texts.py`.

**Como aplicar:** depois de gerar um lote, conte os valores repetidos
(telefones, datas, nomes) e confira cada formato da regra contra as saídas
(`grep` por `h00`, `09h`, `R$` sem espaço) antes de treinar. Todo exemplo dado no pedido ao
gerador aparece na saída; ou ele é sorteado de novo depois, ou sai do pedido.

**Evidência:** `tools/finetune/PLAN.md`, diário de 2026-12-02 09:30;
`tools/finetune/speech.py` (`_sorteia_valores`, recusas no início de
`fala()`, `_muletas`).
