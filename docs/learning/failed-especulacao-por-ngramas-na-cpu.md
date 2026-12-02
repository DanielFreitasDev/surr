---
name: Decodificação especulativa por n-gramas não acelera o ditado longo na CPU
description: no llama-server b12923, ngram-simple deixou o ditado de 824 palavras 1,5 a 2 vezes mais lento na CPU (72 s → 112 s e 155 s) e o ngram-mod não mudou nada; a pontuação e as maiúsculas da resposta quebram as sequências que repetem a fala.
type: project
category: failed
date: 2026-12-02
---
**Ideia:** o pós-processamento reescreve a fala quase palavra por palavra, então
a resposta repete longos trechos da entrada. A decodificação especulativa por
n-gramas do llama.cpp procura os últimos tokens gerados no contexto e propõe os
seguintes de graça; com o rascunho aceito, o modelo confere vários tokens numa
passada só. No papel, encurtaria os ~70 s do ditado longo na CPU.

**Medição** (2026-12-02, Ryzen 5 4600G, 6 threads, llama-server b12923,
Gemma 4 E2B ajustado no r1, Q4_0, `tools/bancada-llm/ditado-longo.txt` com 824
palavras, modelo quente, `tools/ajuste-fino/longo_gguf.sh` com
`SERVIDOR="--spec-type …"`):

```
sem especulação                              72,8 s
ngram-simple, size-n 4, size-m 24           155,0 s
ngram-simple, size-n 2, size-m 16           111,5 s
ngram-mod (padrões)                          72,7 s
```

Os quatro textos saíram idênticos (temperatura 0), então a perda é só de
tempo.

**Por que não funcionou:** a fala chega sem pontuação e em minúsculas, e a
resposta põe vírgula, ponto e maiúscula a cada poucas palavras. Depois de cada
sinal, os últimos n tokens gerados não existem na entrada, e quando o rascunho
existe, ele erra logo no próximo sinal. Na CPU, conferir um lote de rascunho
custa quase o mesmo que gerar cada token, então o rascunho recusado é tempo
jogado fora. O `ngram-mod` com os padrões (mínimo de 48 tokens de rascunho)
quase nunca dispara.

**Aplicabilidade:** vale para a CPU e para este tipo de tarefa (reescrever
fala crua). Na GPU, onde conferir um lote é quase de graça, o resultado pode
ser outro, e não foi medido. Para o ditado longo na CPU, o que resolve é o
prazo do pós-processamento (`PostProcess/timeoutSeconds`), não a especulação.
