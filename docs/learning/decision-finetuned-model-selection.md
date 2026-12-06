---
name: O modelo ajustado se escolhe por uma regra escrita antes, e o teste cego se mede uma vez
description: entre pontos e rodadas do ajuste fino do E2B, 1 ou 2 casos vão e voltam e a perda de validação não acompanha os acertos; o escolhido saiu de uma regra registrada antes de ver o r3, e o dictation-test.json foi medido uma vez, só nele.
type: project
category: decision
date: 2026-12-02
---
Escolher entre pontos de um treino pelo melhor número nos casos de avaliação
é, em boa parte, escolher ruído. O escolhido sai de uma regra escrita antes
de ver os números, e o conjunto cego só é medido uma vez, no escolhido. É
isso que deixa o número publicado honesto.

**Problema/Contexto:** no ajuste fino do Gemma 4 E2B (`tools/finetune/`),
houve três rodadas, com um ponto salvo a cada 40 passos. Medido como
adaptador, o r2 deu 52/53 e 49/50 nos passos 40 e 80, e 52/53 e 50/50 do 120
em diante. O r3 deu 51/53, 52/53, 52/53 e 52/53 nos passos 40, 80 e 120 e no
fim, com 48 a 50 no dev. Gravar o
ajuste no Q4_0 com arredondamento estocástico (`merge_q4_0.py`) muda mais 0 a
2 casos. A perda de validação também não guia: no r1, ela caiu de 0,0186 no
passo 40 para 0,0093 no fim, e o adaptador foi de 51/53 e 48/50 para 50/53 e
47/50. Entre rodadas ela nem se compara, porque cada uma tem o seu conjunto
de validação.

**Decisão** (diário de 2026-12-02 13:45, antes do fim do r3):

- o candidato é o GGUF que vai para o Ollama (o Q4_0 do `merge_q4_0.py`),
  não o adaptador;
- ganha a maior soma de `dictation.json` + `dictation-dev.json` (103 casos);
- no empate, decide o `post-processing.json` (26 casos), e depois o final
  da rodada mais nova;
- a semente da mescla não se escolhe pelos casos;
- só o escolhido é medido no `dictation-test.json`, uma vez, e o número sai
  como veio.

**Resultado:** venceu o r2 (52 + 49 = 101, contra 52 + 48 = 100 do r3). No
teste cego, pelo `llama-server` na CPU, o r2 acertou 45 de 50. O Haiku 5.5
acertou 46 e o gemma4:12b na GPU, 45. Cada um erra casos diferentes.

**Por que importa:** o `dictation-dev.json` guiou os dados das rodadas, então os
números dele e do `dictation.json` puxam para cima. O `dictation-test.json` é o
único número sem esse viés, e deixa de ser cego no momento em que se escolhe
por ele.

**Como aplicar:** numa rodada nova, escreva a regra no diário antes de medir.
Para comparar com este resultado, meça o novo candidato no teste uma vez.
Se o teste passar a guiar decisões, crie outro conjunto cego. Uma diferença de
1 ou 2 casos entre candidatos não é sinal.

**Evidência:** `tools/finetune/PLAN.md` (13:45, a regra; 15:00, a
escolha e o teste); `tools/finetune/out/r2-q4qat-cpu-*.txt`,
`r3-q4qat-cpu-*.txt`, `r2-q4qat-cpu-ditado-teste.txt`; ACHADOS §21.
