---
name: LoRA mesclado num modelo QAT e requantizado em Q4_0 perde o ajuste; o Ollama 0.40 não aceita adaptador
description: os pesos do checkpoint QAT estão na grade do Q4_0 e o arredondamento os devolve ao lugar; o adaptador separado (llama-server --lora) conserva tudo, mas o Ollama 0.40.19 recusa ADAPTER; gravar o ajuste no Q4_0 oficial com arredondamento estocástico (mescla_q4_0.py) ou mesclar em grade K preserva quase tudo.
type: project
category: gotcha
date: 2026-12-02
---
O ajuste fino do Gemma 4 E2B partiu do checkpoint QAT do Google
(`gemma-4-E2B-it-qat-q4_0-unquantized`). Os pesos dele já estão exatamente na
grade do Q4_0: cada bloco de 32 é `(q - 8) × d`. O LoRA soma a cada peso uma
diferença menor que meio passo `d`; mesclar e quantizar de novo em Q4_0
arredonda cada peso de volta ao mesmo `q`, e o ajuste some.

Medido com o adaptador do treino curto (13 passos), na CPU, pelo
`surr-probe-llm` (`tools/ajuste-fino/out/`):

| como o ajuste chega ao modelo | tamanho | ditado.json | ditado-dev.json | mediana no dev |
|---|---|---|---|---|
| sem ajuste (nosso Q4_0, controle) | 3,3 GB | 39/53 | 29/50 | 1,14 s |
| mesclado e requantizado em Q4_0 (`llama-quantize`) | 3,3 GB | 39/53 | 34/50 | 1,09 s |
| Q4_0 oficial + Δ arredondado (`mescla_q4_0.py --modo arredonda`) | 3,3 GB | 38/53 | 30/50 | 1,10 s |
| **Q4_0 oficial + Δ estocástico** (`mescla_q4_0.py`) | 3,3 GB | 46/53 | 44/50 | 1,02 s |
| mesclado em Q4_K_M | 3,4 GB | 46/53 | 42/50 | 1,19 s |
| mesclado em Q5_K_M | 3,6 GB | 46/53 | 43/50 | 1,24 s |
| mesclado em Q6_K | 3,8 GB | 47/53 | 44/50 | 1,33 s |
| mesclado em Q8_0 | 4,9 GB | 47/53 | 44/50 | 1,60 s |
| adaptador em tempo de execução sobre o Q4_0 oficial | 3,3 GB + 105 MB | 47/53 | 45/50 | 1,22 s |

Contagem da bancada (`compara.py`, igual ao `tools/bancada-llm/analyze.py`):
quando o modelo falha e o surr entrega o original, só conta como acerto no
caso vazio. Com o adaptador do r1 no passo 40, o estocástico e o adaptador em
tempo de execução acertaram e erraram exatamente os mesmos casos (51/53 e
48/50), com 2,45% dos pesos mudando de passo. No r1 final (2,96% dos pesos),
o mesmo, exceto um caso (`termos-getran`) que só o estocástico acertou: 51/53,
47/50 e 26/26 contra 50/53, 47/50 e 26/26. Importado no Ollama 0.40.19 com
`num_gpu 0` (`ollama_cria.sh`, `CPU=1`), o GGUF estocástico carregou no runner
`llamacpp` (3,6 GB no `ollama ps`, contexto 8192 pelo Modelfile) e acertou e
errou os mesmos casos que no `llama-server`.

O mesclado em Q4_0 mudou a resposta em só 5 dos 53 casos do ditado. As
latências foram medidas com a CPU dividida com o treino na GPU: servem para
comparar as linhas entre si, não como número absoluto.

**O adaptador separado é o melhor no llama.cpp** (`llama-server --lora`,
`convert_lora_to_gguf.py`, 105 MB em f16): mantém o Q4_0 do QAT intacto e
custa ~7% de tempo. **Mas o Ollama 0.40.19 não aceita adaptador**: o
`ollama create` com `ADAPTER` responde "Error: LoRA adapters are no longer
supported". Pelo Ollama, o ajuste precisa vir mesclado no GGUF.

**Por que outra grade funciona:** quando o peso original não está em cima
da grade (Q8_0, Q6_K, Q5_K, Q4_K), a posição dele dentro do intervalo de
arredondamento é quase aleatória, e somar Δ muda o arredondamento com
probabilidade |Δ|/d. Na média, o ajuste sobrevive. Em cima da grade, a
probabilidade é zero.

**O mesmo efeito, sem sair do Q4_0:** o `mescla_q4_0.py` copia o GGUF
oficial e só mexe nos q, mantendo as escalas d do QAT. Cada peso sobe ou
desce um passo com probabilidade igual à fração de Δ/d (arredondamento
estocástico): na média recebe exatamente Δ. O resultado tem o tamanho, os
tipos e a velocidade do oficial, e o Ollama o aceita. No adaptador curto,
0,95% dos pesos mudaram de passo. O mesmo programa com arredondamento comum
reproduz a perda (38/53, 30/50), o que confirma a explicação.

Os pesos do checkpoint do Hugging Face são `(q - 8) × d` arredondados para
bf16 (5,016 d em vez de 5 d): só 52% batem bit a bit com o GGUF oficial, e
mesmo assim estão na grade para efeito de arredondamento.

**Como aplicar:** antes de concluir que um ajuste fino "não pegou", meça o
adaptador em tempo de execução. Para um modelo QAT, nunca mescle e
requantize no mesmo formato do QAT. Pelo Ollama, use o `mescla_q4_0.py` (ou
uma grade K) e meça contra o adaptador em tempo de execução.

**Evidência:** `tools/ajuste-fino/out/{base-nosso-q4,fumaca-*}-cpu-*.txt`,
`tools/ajuste-fino/out/{r1p40,r1}-{lora,q4qat}-cpu-*.txt`, `r1-ollama-cpu-*.txt`;
`tools/ajuste-fino/mescla_q4_0.py`;
`tools/ajuste-fino/exporta.py`; `tools/ajuste-fino/PLANO.md`, diário de
2026-12-02 10:00.
