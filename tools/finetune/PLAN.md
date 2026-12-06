# Ajuste fino de um LLM pequeno para o pós-processamento (plano e diário)

Pedido do Daniel (2026-12-02): um modelo pequeno, rápido e que rode na CPU,
com o pós-processamento tão bom quanto o do Claude Haiku 5.5 (53/53 no
`tools/eval/dictation.json`). Se preciso, ajuste fino na RTX 3060 da máquina
dele. O gemma4:12b (52/53) ocupa ~8 GB de vídeo, e é isso que ele quer evitar.

## Restrições

- **Nenhum texto do Claude entra no treino.** A Política de Uso da Anthropic
  (em vigor desde 12/11/2026) proíbe "use outputs to train an AI model
  (e.g. model distillation) without prior authorization". Vale para o Haiku pela
  API e para o próprio Claude Code. O Claude escreve os programas e avalia; os
  dados vêm de modelos abertos locais (Gemma 4, Apache 2.0) e de transformações
  por programa. A chave da Anthropic serve só para medir o Haiku como referência.
- **Os casos de avaliação nunca entram no treino:** `dictation.json` (53),
  `post-processing.json` (26), `dictation-dev.json` (50, pode guiar ajustes) e
  `dictation-test.json` (50, só para a medição final; ninguém ajusta dados
  olhando para ele). O gerador recusa amostras parecidas com qualquer caso.
- O surr em uso não muda: o modelo novo entra pelo Ollama, com o prompt e o
  caminho de sempre (`surr-probe-llm`). Treinar exige tirar o gemma4:12b da
  placa; enquanto isso, um ditado dele pode sair mais lento.
- Pesos, dados completos e ambiente ficam fora do git, em
  `~/.local/share/surr-finetune/` (venv, hf, dados, saídas). No git ficam
  os programas, o plano, os casos de avaliação e as medições.

## Fases

1. **Base e ferramentas.** Gemma 4 E2B (Apache 2.0, 39/53 sem ajuste, 1,1 s
   na CPU; atenção com janela deslizante, então o cache do prompt funciona no
   Ollama). Ponto de partida: `google/gemma-4-E2B-it-qat-q4_0-unquantized`, o
   checkpoint QAT, para quantizar em Q4_0 sem perder o ganho do QAT. Python 3.12
   (uv), torch 2.15+cu132, transformers 5.25, peft 0.22. llama.cpp b12923
   (conversão e quantização).
2. **Avaliação rápida em Python** (`avalia.py`): mesmo formato de chat, mesmas
   regras da sonda (`must_contain`, `must_not_contain`, exato, idioma, guarda
   de tamanho 0,3 a 3,0). A medida oficial continua sendo o `surr-probe-llm`
   pelo Ollama.
3. **Dados** (`generate_texts.py`, `speech.py`, `assemble.py`):
   - A: o gemma4:12b escreve textos limpos já no formato de saída do prompt;
     o programa os transforma na fala crua (números e datas por extenso,
     pontuação falada ou perdida, minúsculas, hesitações, gagueira,
     autocorreções inseridas, homófonos, termos do Vocabulário errados). O
     rótulo é exato por construção.
   - B: para os outros prompts de fábrica (clean, formal, bullets, short,
     english), o gemma4:12b rotula as falas de A, com filtro automático.
4. **Treino** (`train.py`): LoRA em bf16, laço próprio; a tabela de embeddings
   por camada (PLE, ~2,3 B parâmetros) fica na CPU; perda só nas respostas;
   várias falas por sequência com o prompt uma vez só (o prompt tem ~2.300
   tokens e dominaria o custo).
5. **Exportação**: mesclar o LoRA, GGUF (Q4_0 e Q8_0), `ollama create` com o
   Modelfile do gemma4:e2b.
6. **Medição**: `surr-probe-llm` nos quatro conjuntos, GPU e CPU (latência,
   RAM pelo RSS), ditado longo; Haiku 5.5 nos conjuntos novos para comparar.
7. **Entrega**: documentação (README desta pasta, ACHADOS, `docs/learning/`),
   commit, push; sugestão do modelo na página só se ele vencer.

## Diário

- 2026-12-02 08:30 — pedido recebido; chave da Anthropic guardada em
  `$XDG_RUNTIME_DIR/surr-ajuste/chave` (tmpfs, 0600, fora do git).
- 2026-12-02 — cláusula de destilação conferida na página da Política de Uso;
  plano refeito sem dados do Claude. Pesquisa de bases: Gemma 4 E2B/E4B
  (Apache 2.0), Qwen3.5-2B (híbrido, relê o prompt na CPU), LFM3-1.7B (licença
  própria). Ambiente pronto; E2B QAT baixado; llama.cpp b12923 baixado
  (SHA-256 conferido) e fonte clonada para o `convert_hf_to_gguf.py`.
- 2026-12-02 08:50 — `check_prompts.py`: o `surr_common.py` monta pedidos
  idênticos aos da sonda (179 pedidos, 0 diferentes). Conjuntos novos
  `dictation-dev.json` e `dictation-test.json` (50 casos cada, mais difíceis).
  Haiku 5.5: dev 47/50, teste 46/50 (~650 ms).
- 2026-12-02 09:00 — Ollama com `OLLAMA_NUM_PARALLEL=4` (override em
  `/etc/systemd/system/ollama.service.d/`, original salvo em
  `$XDG_RUNTIME_DIR/surr-ajuste/`): **temporário, desfazer no fim**. O gerador
  usa 3 vagas e deixa 1 para o ditado do Daniel.
- 2026-12-02 09:10 — bases na CPU pelo llama.cpp b12923 (`measure_gguf.sh`):
  Gemma 4 E2B QAT 40/53 e 29/50 (1,2 s e 1,4 s); S5-nano (Qwen3.5-4B pt-BR)
  45/53 e 41/50, mas 5,3 s e 4,3 s: fora do objetivo de velocidade. O
  Microsoft Aion 2.3B ficou de fora: o GGUF dele usa a arquitetura "aion", que
  o llama.cpp b12923 e o Ollama não carregam.
- 2026-12-02 09:30 — `speech.py` revisado nos textos reais: o gerador copia
  exemplos das regras (o telefone (11) 98765-4321 em 2,4% dos textos, a data
  22/10/2026), escreve hora com zero ("09h15"), às vezes lista numerada numa
  linha só e "X, quer dizer, Y" ambíguo entre explicação e autocorreção. O
  telefone e a data são sorteados de novo, a hora perde o zero e os dois
  últimos casos são recusados. Hesitação "é" só entre vírgulas (sem elas,
  "a parede é dele" vira verbo e o rótulo erra).
- 2026-12-02 09:35 — `train.py --conferir`: perda de cada exemplo dentro da
  sequência empacotada igual à do pedido isolado (médias 0,0981/0,0944,
  0,1068/0,1075, 0,0463/0,0422, 0,0814/0,0814, 0,2705/0,2689; diferença do
  tamanho do arredondamento em bf16). Treino curto: LoRA r=32 (52,3 M
  parâmetros), 845 tokens/s, pico de 7,9 GiB com sequências de 6.144 tokens.
- 2026-12-02 09:40 — treino curto (1.213 exemplos, 13 passos): validação
  0,184 → 0,044. Exportação: o `export.py` mescla o LoRA, converte com o
  `convert_hf_to_gguf.py` da b12923 e quantiza com os tipos do GGUF oficial
  (Q4_0 nas camadas, Q6_K nas duas tabelas de embedding; sobra só a projeção
  do PLE em BF16, 26 MiB, que o `llama-quantize` não toca). Controle: o
  modelo original pelo nosso caminho acerta 41/53, o GGUF oficial 40/53; a
  conversão não perde qualidade.
- 2026-12-02 09:45 — `speech.py`: autocorreção com dois valores trocados na
  frase repetida ("oito gigas e dois núcleos, quer dizer, dezesseis gigas e
  quatro núcleos") e recomeço elíptico ("vou abrir o chamado pra infra, na
  verdade, vou abrir pra segurança"); telefone colado ("85998124567"); a
  gagueira não repete palavra de ênfase ("muito, muito" fica no texto).
- 2026-12-02 09:55 — **o LoRA mesclado em Q4_0 se perde.** O treino curto
  deu 41/53 mesclado e requantizado em Q4_0 (igual ao modelo sem ajuste), 48/53
  mesclado em Q8_0 e 48/53 como adaptador em tempo de execução sobre o Q4_0
  oficial (`llama-server --lora`); em dev, 34/50, 44/50 e 45/50 (sem ajuste,
  29/50). Os pesos do QAT estão na grade do Q4_0, e o arredondamento os
  devolve ao lugar. Nos outros prompts (`post-processing.json`), 25/26 com o
  adaptador, 24/26 sem ajuste.
- 2026-12-02 10:00 — o Ollama 0.40.19 recusa `ADAPTER` ("LoRA adapters are no
  longer supported"). Pelo Ollama, o ajuste precisa vir mesclado; em teste,
  mesclar e quantizar em Q4_K_M, Q5_K_M e Q6_K. Treino r1: 1.429 textos × 4
  falas = 5.601 exemplos + 287 rótulos B, 2 épocas (112 passos).
- 2026-12-02 10:00 — incidente: editar o `measure_gguf.sh` enquanto ele rodava
  fez o bash ler o arquivo novo pela metade e sobrescrever a saída do dev do
  `fumaca-q4` com um erro. Medição refeita. Script em execução não se edita.
- 2026-12-02 10:15 — mesclas do adaptador curto, na CPU (ditado / dev /
  mediana do dev): adaptador em tempo de execução 48/53, 45/50, 1,22 s;
  Q4_K_M 47/53, 42/50, 1,19 s; Q5_K_M 47/53, 43/50; Q6_K 47/53, 44/50,
  1,33 s; Q8_0 48/53, 44/50, 1,60 s. `merge_q4_0.py` (Q4_0 oficial, escalas
  do QAT, arredondamento estocástico) 46/53, 44/50, 1,02 s; o mesmo com
  arredondamento comum, 40/53: a teoria da grade confirmada. Latências com a
  CPU dividida com o treino; servem para comparar entre si.
- 2026-12-02 10:19 — a conexão com o Claude Code caiu; o treino r1 (lançado
  com `nohup` num subshell) continuou, a medição em segundo plano do próprio
  Claude Code morreu. Cadeias longas passam a ir sempre por `nohup`.
- 2026-12-02 10:35 — **regra de contagem corrigida**: a sonda marca ✔ quando
  o modelo falha e o surr entrega o original; a bancada só conta isso como
  acerto no caso vazio. O `compare.py` passou a seguir a mesma regra, e os
  números acima deste ponto, contados do jeito antigo, mudam 0 a 2 casos
  (o controle vai a 39/53; o adaptador curto, a 47/53). Tabela recontada em
  `docs/learning/gotcha-lora-merged-into-qat-model.md`.
- 2026-12-02 10:35 — r1, passo 40 (validação 0,0186): adaptador em tempo de
  execução 51/53, 48/50 (Haiku 5.5: 47/50), 26/26; o Q4_0 estocástico
  acertou e errou os mesmos casos no ditado e no dev. Falhas: `cmd-linha`
  ("nova linha" estava em 1 de 5.601 exemplos), `termos-getran` ("g tran"),
  `dev-termos-vocabulario` (marca que soa como palavra comum) e
  `dev-cmd-assunto` ("?" no fim). `speech.py`: modo comandos mais frequente em
  texto com parágrafos, metade das linhas em branco vira "nova linha",
  quebra ditada entre frases, e `marca_parecida` ("a Carol da Orbitta").
- 2026-12-02 10:45 — gerador: "ponto de interrogação", "ponto de exclamação",
  "aspas" e "parênteses" como assunto (nenhum dos 1.429 textos tinha). O
  `assemble.py --longos` junta textos limpos em ditados de 300 a 750 palavras: o
  r1 só viu falas de até 235 palavras, e o ditado de ~5 min tem 824.
- 2026-12-02 10:56 — r1 terminou (55 min, validação 0,0093). Contagem
  estrita, CPU: adaptador em tempo de execução 50/53, 47/50, 26/26; Q4_0
  estocástico 51/53, 47/50, 26/26; passo 80, 50/53 e 48/50. O passo 40 (51/53,
  48/50) segue o melhor: a validação caiu, os casos não melhoraram. As
  diferenças entre pontos são de 1 caso que vai e volta (`homofono-mas`,
  `dev-auto-acao`, `dev-cmd-assunto`).
- 2026-12-02 11:07 — gemma4:12b-it-qat pelo Ollama na GPU: dev 45/50, teste
  45/50 (Haiku 5.5: 47/50 e 46/50). O E2B ajustado já passa o 12b no dev.
- 2026-12-02 11:14 — ditado longo (824 palavras) na CPU, quente: r1 Q4_0
  estocástico 72 s, adaptador 78 s, E2B sem ajuste 69 s; os três chegam ao
  fim. Passa do prazo padrão de 30 s do surr (`PostProcess/timeoutSeconds`):
  na CPU, ditado longo pede prazo maior. O gemma4:12b na GPU levou 27,9 s.
- 2026-12-02 11:25 — `speech.py` para o r2: cada ocorrência de um termo do
  Vocabulário sai errada de um jeito ("getran 21 e o g tran 160"); a ação ou
  palavra da mesma classe vem primeiro na autocorreção em 40% das vezes (no r1,
  52% eram de número e só 34 trocavam ação com "quer dizer"); "mas" vira
  "mais" mais vezes (65 → ~270 exemplos); marca parecida também em "o contrato
  da Orbitta" (0,8% → 3,4% dos exemplos). O `train.py` avisa quantos
  exemplos não couberam no `--max-len`.
- 2026-12-02 11:27 — decodificação especulativa por n-gramas no ditado
  longo, CPU: sem ela 72,8 s; `ngram-simple` 155 s (n=4) e 112 s (n=2);
  `ngram-mod` 72,7 s. Texto idêntico nos quatro. Não serve na CPU
  (`docs/learning/failed-ngram-speculation-on-cpu.md`).
- 2026-12-02 11:30 — o r1 escreveu "às 17h00" no ditado longo: ~1,5% dos
  textos do gerador têm hora cheia com zeros (66 saídas do treino). O
  `speech.py` normaliza para "17h" (regra 7). Pelo Ollama 0.40.19, só CPU
  (`CPU=1 ollama_create.sh`, contexto 8192 no Modelfile), o r1 carregou
  (3,6 GB) e acertou os mesmos casos do `llama-server`: 51/53, 47/50, 26/26.
- 2026-12-02 11:35 — cadeia do r2 na fila: com 3.200 textos (ou às 12:05)
  para o gerador e o rotulador, tira o gemma4:12b da placa, monta
  (`--variantes 4 --longos 250`), treina 1 época com pontos a cada 40 passos,
  devolve o gemma4:12b e avalia.
- 2026-12-02 12:00 — r2 começou: 3.212 textos × 4 falas + 242 ditados longos
  + 1.314 rótulos B = 13.864 exemplos (959 mil tokens de resposta, 3 vezes o
  r1), 1 época, 165 passos; nenhum exemplo passou do `--max-len`. O gerador e o
  rotulador pararam; o override do Ollama voltou ao original (sem
  `OLLAMA_NUM_PARALLEL=4`, conferido com `cmp`), com o serviço reiniciado sem
  modelo carregado.
- 2026-12-02 12:40 — r2, adaptador na CPU: passo 40 com 52/53 e 49/50, passo 80
  com 52/53 e 49/50. Passaram `cmd-linha`, `termos-getran`, `dev-cmd-assunto`
  e `dev-termos-vocabulario`. Vão e voltam entre os pontos: `homofono-mas`
  ("Eu tentei mais não consegui", errado nos dois), `dev-auto-acao` e
  `dev-longo` ("ponto de exclamação" virou ponto final no passo 40).
- 2026-12-02 12:45 — duas causas nos dados. (1) O assunto "ponto de
  exclamação" (fenômeno novo do gerador) deixou mais exemplos com a expressão
  como palavra (160) que como comando (73). (2) Os casos de avaliação, como os
  ditados de verdade, têm mediana de 9 palavras; o treino, 36, com só 5,6% até
  12 palavras. r3: `assemble.py --curtos 4000` (uma frase avulsa, a mais curta de
  três sorteadas: mediana de 11 palavras), texto que fala de pontuação rende 2
  falas, no modo comandos uma frase curta ganha "!" ditado (521 comandos contra
  119 palavras), 20 pares de ação a mais na autocorreção. 17.669 exemplos; o r3
  começa quando o r2 liberar a placa. O r2 fica de reserva.
- 2026-12-02 13:42 — r2 avaliado (pontos 40 a 160 e final): 52/53 em todos;
  dev 49/50 nos passos 40 e 80, 50/50 do 120 em diante; final 26/26. Gravado no
  Q4_0 estocástico: 52/53, 49/50, 26/26 (`dev-auto-acao` voltou a falhar).
  `homofono-mas` falha em todo ponto do r2.
- 2026-12-02 13:45 — **regra da escolha, escrita antes de ver o r3:** o
  candidato é o GGUF que vai para o Ollama (Q4_0 estocástico), não o
  adaptador. Ganha quem somar mais acertos em ditado + dev (103 casos);
  empate, o `pos-processamento` (26); empate, o final da rodada mais nova. Só
  o escolhido é medido no `dictation-test.json`, uma vez, e o número é
  publicado como sair. A semente da mescla não se escolhe pelos casos.
- 2026-12-02 13:55 — r3, passo 40 (validação 0,0244), adaptador na CPU: 51/53 e
  49/50. Passou `dev-longo` (o "!" ditado voltou). Erraram `termos-getran`
  ("GTAN 160") e `dev-cmd-parenteses-aspas` (o "abre parênteses" ficou
  escrito). Contagem: no r3, "abre parênteses" vira "(" em 72 exemplos e
  "parênteses" fica como palavra em 73. O r2 tinha 70 contra 119 e acertou em
  todo ponto, então a contagem sozinha não explica a falha.
- 2026-12-02 14:06 — r3, passo 80 (validação 0,0158): 52/53 e 48/50. Passou
  `homofono-mas` ("Eu tentei, mas não consegui."). Erraram `termos-getran`,
  `dev-auto-acao` e `dev-cmd-assunto` ("?" no fim de novo).
- 2026-12-02 14:25 — r3, passo 120 (validação 0,0131): 52/53 e 50/50, os
  mesmos números do r2 no passo 120.
- 2026-12-02 14:58 — r3 terminou (87,9 min; validação 0,0105 no passo 160 e
  0,0098 no fim). Adaptador: 52/53, 50/50, 26/26.
  Gravado no Q4_0 estocástico (3,56% dos pesos mudaram de passo): 52/53,
  48/50, 26/26, com `dev-auto-acao` ("Causa o pedido, quer dizer, só pausa o
  pedido.") e `dev-cmd-assunto` ("Tem ponto de interrogação demais nesse
  texto?"). A perda de validação do r3 não se compara com a do r2: cada
  rodada tem o seu conjunto de validação, e o do r3 inclui frases curtas.
- 2026-12-02 15:00 — **escolha pela regra das 13:45: o r2** (52 + 49 = 101,
  contra 52 + 48 = 100 do r3). Teste cego no r2 gravado no Q4_0, CPU,
  `llama-server`, medido uma vez: **45/50** (Haiku 5.5: 46/50; gemma4:12b na
  GPU: 45/50). Falhas: `tst-auto-frase-nova` (não desfez a correção que já
  vinha pontuada), `tst-mantem-nao` (apagou o "não," da resposta),
  `tst-homofono-por-que` ("porque"), `tst-longo` (manteve "gateway, ou
  melhor, no proxy"; os três modelos erram este caso) e `tst-cmd-nova-linha`.
  Neste o modelo apagou a linha do meio ("Olá, Rita.\nAbraço."), e a guarda de
  tamanho do surr entregou o original. Dois dos cinco erros apagam conteúdo;
  os do Haiku e do 12b são de formato ou de correção.
- 2026-12-02 15:01 — o `final.sh` recebeu o GGUF com caminho relativo e
  mudou de pasta antes de usá-lo: a criação no Ollama falhou, e o resto mediu
  um modelo inexistente (todo pedido voltou "model not found"). As saídas
  foram apagadas. Agora o caminho se resolve antes da troca de pasta, e uma
  falha na criação para o script.
- 2026-12-02 15:03 — medição final (`final.sh`, Ollama 0.40.19, sem treino
  nem outra medição; um processo de vídeo de fundo usava ~0,4 núcleo).
  GPU: 52/53 nas 2 rodadas, mediana 0,17 s, primeira chamada 3,5 s; 26/26;
  dev 49/50 e teste 45/50, com as mesmas falhas do `llama-server` caso a
  caso; ditado longo 7,7 s (824 → 800 palavras, até o fim); +1.675 MiB de
  vídeo (o gemma4:12b ocupa 7,6 GiB). CPU (segundo Ollama, 6 threads): 52/53
  nas 2 rodadas, mediana 1,02 s, p90 1,55 s; 26/26 com mediana 1,9 s (cada
  caso troca o prompt); ditado longo 67 s; RSS de 3.629 MiB; primeiro
  ditado com o modelo fora da memória 12,9 s, dentro do prazo de 30 s, e os
  seguintes 1,2 a 1,3 s. O log do segundo Ollama foi para
  `ollama-cpu-surr-ditado-e2b.log`; o `ollama-cpu.log` da campanha voltou ao
  original.
- 2026-12-02 15:15 — `balance.py`: conta o tamanho da fala e, para cada
  comando falado, quantos exemplos o convertem e quantos falam do sinal como
  palavra. Recontado com ele: no r2, "ponto de exclamação" ficou como
  palavra em 162 exemplos (não 160) e "ponto de interrogação", em 133; no
  r3, "ponto de exclamação" ficou em 521 comandos contra 123 palavras (não 119).
  O r1 tinha 5.601 exemplos no total (5.314 do ditado + 287 rótulos B), e não
  5.601 mais 287, como diz a entrada das 10:00. "Nova linha" ditada: 1 exemplo
  no r1, 336 no r2 e 386 no r3.
