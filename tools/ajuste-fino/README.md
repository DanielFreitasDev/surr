# Ajuste fino de um LLM pequeno para o pós-processamento

Programas, dados de avaliação, medições e o passo a passo do ajuste fino do
Gemma 4 E2B para o prompt "Ditado natural" do surr (2026-12-02). O diário,
com cada decisão anotada na hora, está em [PLANO.md](PLANO.md). As medições
brutas estão na [§21 dos achados](../../docs/ACHADOS-DO-AMBIENTE.md).

## Resultado em resumo

O Gemma 4 E2B ajustado (`surr-ditado:e2b` no Ollama) acerta o mesmo número
de casos que o gemma4:12b no teste cego, e um a menos que o Claude Haiku
5.5. Ele ocupa um quinto da memória de vídeo do 12b, responde a um ditado
curto em ~1 s só no processador e carrega a frio dentro do prazo do surr.

| Modelo | ditado (53) | dev (50) | teste cego (50) | outros prompts (26) | ditado curto | ~5 min de fala | memória |
|---|---|---|---|---|---|---|---|
| **E2B ajustado, placa de vídeo** | 52 | 49 | 45 | 26 | 0,17 s | 7,7 s | 1,6 GiB de vídeo |
| **E2B ajustado, só processador** | 52 | 49¹ | 45¹ | 26 | 1,0 s | 67 s | 3,5 GiB de RAM |
| gemma4:12b-it-qat, placa de vídeo | 52 | 45 | 45 | 26 | 0,9 s | ~28 s | 7,6 GiB de vídeo |
| nemotron-3.5-bolt:e4b, só processador | 49 | - | - | 25 | 2,4 s | - | 8,1 GiB de RAM |
| Claude Haiku 5.5 (nuvem) | 53 | 47 | 46 | 26 | 0,6 s | 5,7 s | - |
| Gemma 4 E2B sem ajuste, processador | 38 | 29 | - | 23² | 0,9 s | 69 s | - |

Contagem estrita (ver [Como se testa](#como-se-testa)); tempo do ditado
curto é a mediana com o modelo carregado; RTX 3060 12 GB e Ryzen 5 4600G
(6 núcleos). ¹ Pelo `llama-server`, com o mesmo arquivo; pelo Ollama na
placa, os mesmos casos certos e errados. ² O mesmo checkpoint pelo nosso
conversor.

**Como ler esses números:**

- O `ditado-dev.json` e, em parte, o `ditado.json` guiaram os dados das
  rodadas, então os números deles puxam a favor do modelo ajustado.
- O **teste cego** é o único sem esse viés: ninguém olhou para ele antes da
  medição final, feita uma vez, só no modelo escolhido.
- Nele, o E2B ajustado faz 45 de 50, o gemma4:12b também 45 e o Haiku 5.5, 46.
  Cada um erra casos diferentes.
- Dois dos cinco erros do E2B ajustado apagam conteúdo: o "não" de uma
  resposta, e, num caso, a linha do meio, que a guarda de tamanho do surr
  pegou (colou o original).

**O que ele não resolve:** o ditado longo na CPU (5 min de fala em 67 s)
passa do prazo padrão de 30 s do pós-processamento; ver
[Como usar no surr](#como-usar-no-surr).

## A ideia em uma frase

Um modelo aberto grande (gemma4:12b, Apache 2.0) escreve textos limpos já no
formato que o prompt pede; um programa (`fala.py`) desfaz a escrita e produz a
fala crua correspondente, com números por extenso, pontuação falada ou
perdida, hesitações, autocorreções e termos escritos errado; o par
(fala, texto limpo) ensina o modelo pequeno. O rótulo é exato por construção,
porque a fala nasce do texto limpo, e não o contrário.

**Nenhum texto do Claude entra no treino.** A Política de Uso da Anthropic
proíbe usar saídas do Claude para treinar outro modelo sem autorização. O
Claude escreveu os programas e avaliou; os textos vêm do Gemma 4 e as
transformações, de regras escritas em código. A chave da Anthropic serviu só
para medir o Haiku 5.5 como referência
([decisão](../../docs/learning/decision-ajuste-fino-sem-dados-do-claude.md)).

## Termos usados aqui

- **Ajuste fino com LoRA:** em vez de mexer nos bilhões de pesos do
  modelo, treina-se um par de matrizes pequenas ao lado de cada matriz escolhida (aqui,
  52,3 milhões de parâmetros, posto 32). O resultado é um "adaptador" de 105 MB.
- **QAT** (treino ciente da quantização): o Google treinou este checkpoint já
  pensando no formato **Q4_0**, que guarda cada peso em 4 bits (um número de
  0 a 15 vezes uma escala por bloco de 32 pesos), para que ele perca pouco
  nesse formato.
- **GGUF:** o formato de arquivo do llama.cpp e do Ollama.
- **Ponto (checkpoint):** o adaptador salvo no meio do treino, a cada 40
  passos, para comparar.

## Peças

| arquivo | o que faz |
|---|---|
| `surr_comum.py` | o pedido que o surr manda ao LLM (prompts de fábrica, `systemPrompt`, `userMessage`) e o julgamento da sonda, em Python |
| `confere_prompts.py` | prova que o `surr_comum.py` monta pedidos idênticos aos do `surr-probe-llm` (servidor falso no formato OpenAI) |
| `gera_textos.py` | pede ao gemma4:12b (Ollama) textos limpos por categoria, tom, tamanho e fenômeno; recusa o que foge das regras de escrita |
| `fala.py` | transforma um texto limpo na fala crua; `venv/bin/python fala.py <textos.jsonl> 10` mostra exemplos |
| `rotula_b.py` | o gemma4:12b aplica os outros prompts de fábrica (clean, formal, bullets, short, english) a falas novas, com filtro |
| `monta.py` | junta tudo em `treino.jsonl` e `validacao.jsonl`, recusando o que se parece com qualquer caso de avaliação |
| `equilibrio.py` | confere, antes de treinar, o tamanho da fala contra o dos casos e, para cada comando falado, quantos exemplos o convertem e quantos falam do sinal como palavra |
| `treina.py` | LoRA no Gemma 4 E2B numa RTX 3060 (12 GB); `--conferir` prova o empacotamento |
| `exporta.py` | converte o adaptador para GGUF (`--lora` do llama.cpp) e, com `--mesclar`, mescla e quantiza com o conversor e o quantizador do llama.cpp (para comparar) |
| `mescla_q4_0.py` | grava o LoRA direto no Q4_0 oficial, com as escalas do QAT e arredondamento estocástico: o GGUF que vai para o Ollama, do tamanho e da velocidade do original |
| `mede_gguf.sh` | mede um GGUF pelo caminho do surr: `llama-server` + `surr-probe-llm` nos conjuntos de avaliação; `LORA=` aplica o adaptador em tempo de execução |
| `avalia_rodada.sh` | avalia um adaptador de uma vez: converte, mede o adaptador em tempo de execução, grava no Q4_0 (`mescla_q4_0.py`) e mede de novo |
| `longo_gguf.sh` | o ditado longo da bancada (824 palavras, ~5 min de fala) por um GGUF, quente; `SERVIDOR=` passa opções ao `llama-server` |
| `mede_ollama.sh` | mede um modelo do Ollama pelo caminho do surr (perfil ollama da sonda) |
| `ollama_cria.sh` | cria o modelo no Ollama a partir do GGUF, com o formato de chat do gemma4 e contexto 8192; `CPU=1` deixa o modelo só na CPU |
| `final.sh` | a medição final pelo método da bancada (`tools/bancada-llm`): Ollama na GPU e só na CPU, 2 rodadas, ditado longo, carga fria, memória de vídeo e RAM |
| `nuvem_eval.sh` | mede um modelo de nuvem (o Haiku 5.5, como referência) com a chave fora do repositório |
| `compara.py` | compara saídas do `surr-probe-llm` caso a caso (acertos pela regra estrita, mediana, o que mudou) |
| `out/` | saídas das medições (uma por modelo e conjunto) |
| `PLANO.md` | o plano e o diário de 2026-12-02, com cada número na hora em que saiu |

## Passo a passo

### 1. Ambiente (fora do git)

Tudo o que é grande fica em `~/.local/share/surr-ajuste-fino/`:

| pasta | o quê | tamanho em 2026-12-02 |
|---|---|---|
| `venv/` | Python 3.12 (uv), torch 2.15 com CUDA 13.2, transformers 5.25, peft 0.22, num2words | 5,8 GB |
| `hf/` | o checkpoint `google/gemma-4-E2B-it-qat-q4_0-unquantized` | 9,6 GB |
| `llamacpp/` | binários oficiais do llama.cpp b12923 (CPU e CUDA, SHA-256 conferido) e o fonte da mesma release (`convert_hf_to_gguf.py`) | 329 MB |
| `gguf/base/` | o GGUF Q4_0 oficial do Google (`gemma-4-E2B_q4_0-it.gguf`) e o S5-nano | 5,8 GB |
| `dados/` | `textos.jsonl` (3.212 textos), `rotulos_b.jsonl`, e `r2/`, `r3/` com `treino.jsonl` e `validacao.jsonl` | 36 MB |
| `runs/` | os adaptadores de cada rodada e de cada ponto | 2,8 GB |
| `gguf/r2/` | **o modelo escolhido**: `modelo-Q4_0-qat.gguf` (3,3 GB) e `lora-f16.gguf` (105 MB) | 3,3 GB |
| `logs/` | o log de cada etapa | 1,5 MB |

O treino precisa da placa inteira: tire o gemma4:12b do Ollama antes
(`ollama stop gemma4:12b-it-qat`). Um ditado nesse meio-tempo recarrega o
modelo e disputa a memória.

### 2. Textos limpos (`gera_textos.py`)

O gemma4:12b, pelo Ollama, escreve textos no formato de saída do "Ditado
natural". Cada lote sorteia categoria (pedido a um assistente de
programação, mensagem de trabalho ou pessoal, e-mail, anotação, lista,
agenda, finanças, relato de andamento, passo a passo, texto longo), tom,
tamanho, fenômenos (números, datas, listas, termos técnicos, pontuação como
assunto…) e um assunto que o próprio modelo listou antes. O programa
recusa o que foge das regras de escrita: lista numerada numa linha só, lista
sem frase de abertura e valores fora do formato. Rodou com
`--paralelo 3 --semente 1` e foi parado em 3.212 textos (o `--n` é só a
meta: o programa retoma de onde parou).

O gerador copia os exemplos do pedido (o mesmo telefone, a mesma data, "17h00"
no lugar de "17h"): o `fala.py` sorteia esses valores de novo
([pegadinha](../../docs/learning/gotcha-gerador-de-dados-copia-o-prompt.md)).

### 3. A fala crua (`fala.py`)

Desfaz a escrita seguindo as regras do prompt ao contrário. Números, horas,
datas, dinheiro e telefone voltam por extenso, ou ficam em algarismos como o
Whisper às vezes entrega. Listas viram enumeração falada. A pontuação some,
sai com erros ou vira comando ("vírgula", "nova linha"). Entram hesitações,
gagueira e recomeços, autocorreções ("três, quer dizer, quatro"), homófonos
("mais" no lugar de "mas") e termos do Vocabulário escritos errado ("g tran").
O que a fala perde de vez (aspas não ditadas, por exemplo) o texto limpo
também perde, para o rótulo nunca pedir adivinhação.

### 4. Os outros prompts (`rotula_b.py`)

Treinar só o "Ditado natural" ensinaria o modelo a ignorar o prompt de
sistema. O gemma4:12b aplica os outros prompts de fábrica (clean, formal,
bullets, short, english) a falas novas, e só fica o que passa num filtro
automático (guarda de tamanho, idioma, sem Markdown, sem preâmbulo, com as
palavras do texto). Rodou com `--n 2500 --paralelo 1`: 1.314 rótulos usados.

### 5. O conjunto de treino (`monta.py`)

Cada texto vira 4 falas diferentes (2, desde o r3, se o texto fala de
pontuação). Somam-se ditados longos (300 a 750 palavras, vários textos
juntos) e, no r3, ditados curtos de uma ou duas frases. **Nenhum exemplo parecido com um caso de
avaliação entra**: n-gramas de 5 caracteres, Jaccard ≥ 0,5 contra a entrada
de todo caso dos quatro conjuntos de `tools/eval/`. Saem `treino.jsonl` e
300 exemplos de validação.

Depois de montar, confira o equilíbrio com o `equilibrio.py`: a perda de
validação não acusa um conjunto desequilibrado
([pegadinha](../../docs/learning/gotcha-equilibrio-dos-dados-de-treino.md)).

### 6. O treino (`treina.py`)

LoRA em bf16 com laço próprio. Valores usados nas rodadas:

- posto 32, alfa 64, sem dropout;
- alvos: atenção (q, k, v, o), MLP (gate, up, down) e as duas peças do
  embedding por camada (`per_layer_input_gate`, `per_layer_projection`) de
  todas as camadas de texto;
- taxa de aprendizado 2e-4 com 15 passos de aquecimento;
- acumulação de 4 sequências empacotadas, de até 6.144 tokens cada;
- 1 época (2 no r1);
- validação e ponto salvo a cada 40 passos.

Leva ~810 tokens/s com pico de 8,0 GiB de vídeo: 80,5 min no r2 e 87,9 min
no r3. O `--conferir` prova que cada exemplo empacotado tem a mesma perda que
o pedido isolado. Como tudo cabe numa placa de 12 GB está na seção
[Como o treino cabe numa RTX 3060](#como-o-treino-cabe-numa-rtx-3060).

### 7. Do adaptador ao Ollama

1. `exporta.py --adaptador runs/r2/final --saida gguf/r2` converte o
   adaptador em `lora-f16.gguf`, que o `llama-server --lora` aplica em tempo
   de execução sobre o Q4_0 oficial. É a referência de qualidade.
2. `mescla_q4_0.py --adaptador runs/r2/final --saida gguf/r2/modelo-Q4_0-qat.gguf`
   grava o ajuste no Q4_0 oficial. **Por que não mesclar e quantizar de
   novo:** os pesos do QAT estão exatamente na grade do Q4_0, a mudança do
   LoRA é menor que meio degrau, e o arredondamento devolve cada peso ao lugar
   (o ajuste some: 39/53, igual ao modelo sem ajuste). O `mescla_q4_0.py`
   mantém as escalas do QAT e sobe ou desce um degrau com probabilidade igual
   à fração da mudança (arredondamento estocástico). Na média, cada peso
   recebe a mudança inteira. No r2, 3,40% dos pesos mudaram de degrau
   ([pegadinha](../../docs/learning/gotcha-lora-mesclado-em-modelo-qat.md)).
3. `ollama_cria.sh gguf/r2/modelo-Q4_0-qat.gguf surr-ditado:e2b` cria o modelo
   no Ollama: formato de chat do gemma4, temperatura 0 e contexto de 8192 no
   próprio modelo (a `/v1` ignora o `num_ctx` do pedido). O Ollama 0.40.19
   recusa adaptador separado (`ADAPTER`), por isso o passo 2.

### 8. Publicação no Hugging Face

Desde a 0.6, o modelo está em
[`Daniel178452/surr-ditado-e2b`](https://huggingface.co/Daniel178452/surr-ditado-e2b),
e o botão da página Pós-processamento baixa dali (`postProcessModels` no
catálogo, com a revisão, o tamanho e o SHA-256). A pasta publicada fica fora
do git, em `~/surr-modelos/surr-ditado-e2b/`:

| arquivo | de onde |
|---|---|
| `surr-ditado-e2b-Q4_0.gguf` | o `gguf/r2/modelo-Q4_0-qat.gguf`, por hard link (o mesmo arquivo) |
| `README.md` e `Modelfile` | [`publicacao/`](publicacao/), versionados aqui: a página do modelo e a receita do Ollama |
| `template`, `params`, `system` | `publicacao/`: a mesma receita para o `ollama run hf.co/…` e o botão "Use this model" do Hub |
| `NOTICE` | `publicacao/`: o aviso de modificação do Gemma 4 que a Apache 2.0 pede |
| `assets/` | `publicacao/assets/`: as imagens da página |
| `LICENSE` | o texto da Apache 2.0 |
| `SHA256SUMS` | `sha256sum surr-ditado-e2b-Q4_0.gguf` |

**As imagens** saem do `publicacao/desenha.py` (faixa, gráfico de resultados
e diagrama, em SVG, com o exemplo real de `publicacao/exemplo.json`) e de uma
captura do surr: `surr-snapshot --tema escuro --exemplos --sem-aviso
--atalho Pause --paginas pos --tamanho 1000x1500`, dentro de `unshare -rn`
(sem rede, a seção mostra o botão "Baixar e instalar", não "Instalado") e de
`xvfb-run` com `QT_QPA_PLATFORM=xcb`, recortada nos 1000×1075 de cima, com
cantos e sombra pelo ImageMagick. A coluna da página do Hub tem ~600 px: o
gráfico e o diagrama são desenhados com 880 de largura, em pé.

**A receita do Hub** (`template`, `params`, `system`) é o formato do Gemma 4
em Go, a temperatura 0, o contexto de 8192 e o prompt Ditado natural. O
`template` reproduz o que o `RENDERER gemma4` do Ollama 0.40.19 monta para
mensagens de texto (`model/renderers/gemma4.go`: sem pensamento, o
`emptyBlockOnNothink` só vale para o `gemma4-large`), e o executor do
llama-server tira o `<bos>` inicial, porque o tokenizador do Gemma 4 já o
põe. O `system` é o `kNaturalDictation` do `PromptLibrary.cpp`, sem quebra de
linha no fim. A prova é o `publicacao/confere-ollama.sh`: num Ollama isolado,
só no processador, cria o modelo pelo `Modelfile` e pelos três arquivos
(ou pelo `ollama pull hf.co/…`, com `--hf`), roda os 129 casos de ditado,
dev e outros prompts em cada um e compara as respostas e os tokens de cada
pedido. Em 2026-12-02: iguais nos 129, e a receita rodada duas vezes também
(controle).

Para publicar de novo (um commit com o que mudou na pasta):

```sh
P=~/.local/share/surr-ajuste-fino/venv/bin/python
$P -I -c 'import sys; from huggingface_hub import HfApi; a = HfApi(); a.create_repo(sys.argv[1], exist_ok=True); print(a.upload_folder(repo_id=sys.argv[1], folder_path=sys.argv[2], commit_message=sys.argv[3]))' \
  Daniel178452/surr-ditado-e2b ~/surr-modelos/surr-ditado-e2b "Atualiza a página do modelo"
```

Antes de publicar uma página nova, valide os metadados no Hub
(`ModelCard(texto).validate()`) e, depois, olhe a página publicada numa
captura ([pegadinha](../../docs/learning/gotcha-paginas-do-hugging-face.md)).
A revisão nova vai para o catálogo (o `revision` da entrada
`surr-ditado-e2b`), e a etiqueta `surr-<versão>` do repositório marca a que
cada versão do surr baixa.

## Como se testa

### Os conjuntos

Ficam em `tools/eval/`, cada caso com a fala crua, o Vocabulário e as
Substituições do caso, e o que a resposta precisa conter, não pode conter ou
tem de ser exatamente:

| conjunto | casos | para quê |
|---|---|---|
| `ditado.json` | 53 | o da tabela do README e da bancada; serviu para achar falhas no r1 |
| `ditado-dev.json` | 50 | guia os ajustes dos dados; pode ser olhado à vontade |
| `ditado-teste.json` | 50 | **cego**: só para a medição final, uma vez, no modelo escolhido |
| `pos-processamento.json` | 26 | os outros prompts de fábrica (clean, formal, bullets, short, english) |

O dev e o teste foram escritos pelo Claude em 2026-12-02, mais difíceis que
o `ditado.json`. Servem só para medir: o `monta.py` recusa qualquer exemplo
de treino parecido com eles.

### O caminho da medição

Toda medição passa pelo `surr-probe-llm`, a sonda do surr. Ela monta o mesmo
pedido que o daemon manda (prompt de sistema com o Vocabulário e as
Substituições de cada caso), limpa a resposta do mesmo jeito e aplica a mesma
guarda de tamanho: resposta vazia, menor que 0,3 ou maior que 3 vezes a
entrada faz o surr colar o original. O `confere_prompts.py` provou que a cópia
em Python (`surr_comum.py`), usada no treino, monta pedidos idênticos: 179
pedidos, nenhum diferente. Um pedido por vez, como o surr faz.

- `mede_gguf.sh cpu <arquivo.gguf> <rótulo> <conjuntos…>` sobe um
  `llama-server` b12923 (6 threads, contexto 8192) e mede; `LORA=` aplica o
  adaptador por cima. O pico de RAM sai no fim.
- `avalia_rodada.sh runs/r2/final r2` mede o adaptador e o Q4_0 gravado nos
  conjuntos de sempre (o teste fica de fora); `SO_LORA=1` mede só o
  adaptador, para comparar pontos.
- `mede_ollama.sh <modelo> <rótulo> <conjuntos…>` mede um modelo do Ollama.
- `final.sh <modelo-Q4_0-qat.gguf>` repete o método da bancada
  (`tools/bancada-llm`) no modelo escolhido.
- `nuvem_eval.sh` mede o Haiku 5.5 com a chave lida de um arquivo fora do
  repositório.
- `python3 -I compara.py <saídas…>` põe as saídas lado a lado.

### A contagem

Um caso conta como certo quando a **resposta do próprio modelo** passa. Se o
modelo falha e o surr cola o original, a sonda marca ✔ quando o original
passa. Isso só conta como acerto no caso vazio, em que devolver vazio é o
certo. É a mesma regra do `analyze.py` da bancada. A mediana de tempo não
inclui o primeiro pedido, que lê o prompt de sistema inteiro.

### A escolha do modelo e o teste cego

Entre pontos de um mesmo treino, 1 ou 2 casos vão e voltam. Gravar no Q4_0
muda mais 0 a 2, e a perda de validação não acompanha os acertos. Por isso, a
regra foi escrita no diário antes de ver o r3:

- ganha o GGUF que vai para o Ollama com a maior soma de ditado + dev;
- no empate, decide o `pos-processamento.json`, e depois a rodada mais nova;
- só o escolhido é medido no teste cego, uma vez
  ([decisão](../../docs/learning/decision-escolha-do-modelo-ajustado.md)).

## As rodadas

| rodada | dados | treino | gravado no Q4_0: ditado / dev / outros prompts |
|---|---|---|---|
| curta | 1.213 exemplos | 13 passos | 46 / 44 / - |
| r1 | 1.429 textos × 4 falas (5.314 depois das recusas e da validação) + 287 rótulos B = 5.601 | 2 épocas, 112 passos, 55 min | 51 / 47 / 26 |
| **r2** | 3.212 textos × 4 falas e 242 longos (12.550 depois das recusas e da validação) + 1.314 rótulos B = 13.864 | 1 época, 165 passos, 80,5 min | **52 / 49 / 26** |
| r3 | o r2 + 3.937 curtos e o "!" ditado (16.355 do ditado) + 1.314 rótulos B = 17.669 | 1 época, 181 passos, 87,9 min | 52 / 48 / 26 |

- **r1 → r2:** a tabela de falhas do r1 virou mudança nos dados:
  - "nova linha" ditada foi de 1 exemplo para 336 (`equilibrio.py`);
  - cada ocorrência de um termo do Vocabulário sai errada de um jeito;
  - a autocorreção de ação ("cancela, quer dizer, pausa") aparece mais;
  - "mas" ouvido como "mais" foi de 65 para ~270 exemplos;
  - entraram marca parecida e pontuação como assunto;
  - "17h00" foi normalizado.
- **r2 → r3:** a fala do treino tinha mediana de 36 palavras e a dos casos, 9;
  e o "ponto de exclamação" aparecia mais como palavra que como comando. O r3
  corrigiu os dois. Resolveu o caso visado, mas não mudou o total.

Os detalhes de cada rodada, com as falhas caso a caso, estão no
[PLANO.md](PLANO.md) e na §21 dos achados.

## Resultado

O escolhido é o **r2 gravado no Q4_0** (`gguf/r2/modelo-Q4_0-qat.gguf`,
`surr-ditado:e2b` no Ollama): 101 de 103 em ditado + dev, contra 100 do r3.

- **Teste cego:** 45/50, igual pelo `llama-server` na CPU e pelo Ollama na
  GPU, caso a caso. O Haiku 5.5 faz 46 e o gemma4:12b, 45. Os cinco erros:
  - `tst-auto-frase-nova`: não desfez a correção que já vinha pontuada
    ("Quero pagar no cartão. Na verdade, quero pagar no pix.");
  - `tst-mantem-nao`: apagou o "não," de "você aceita um café? não, pra mim
    já deu";
  - `tst-homofono-por-que`: escreveu "porque" no lugar de "por que";
  - `tst-longo`: manteve "gateway, ou melhor, no proxy"; os três modelos erram
    este caso;
  - `tst-cmd-nova-linha`: devolveu "Olá, Rita.\nAbraço.", sem a linha do
    meio. A guarda de tamanho do surr colou o original.
- **Pelo método da bancada** (`final.sh`, Ollama 0.40.19):

  | onde | ditado (2 rodadas) | outros prompts | tempo do ditado curto (mediana, p90) | primeira chamada |
  |---|---|---|---|---|
  | na placa | 52/53 nas duas | 26/26 | 0,17 s e 0,22 s | 3,5 s |
  | só no processador | 52/53 nas duas | 26/26 | 1,02 s e 1,55 s | 14,6 s |

  O caso que falha é sempre o `homofono-mas` ("Eu tentei mais não
  consegui"), que o E2B sem ajuste também erra.
- **Ditado de ~5 min** (824 palavras): 7,7 s na placa e 67 s no processador,
  com o texto até o fim nos dois.
- **Memória:** +1,6 GiB de vídeo, contra 7,6 GiB do gemma4:12b; só no
  processador, 3,5 GiB de RAM, contra 8,1 GiB do nemotron-3.5-bolt. Os
  gemma4 oficiais do Ollama trazem também os codificadores de imagem e áudio;
  este GGUF é só texto.
- **Carga a frio no processador:** o primeiro ditado com o modelo fora da
  memória levou 12,9 s, dentro do prazo de 30 s do surr, e os seguintes
  1,2 a 1,3 s. O nemotron-3.5-bolt leva 51 s e cola o original.

## Como usar no surr

Desde a 0.6, o surr instala o modelo sozinho: **Configurações →
Pós-processamento → Ollama (local) → Modelo treinado para o surr → Baixar e
instalar no Ollama** ([passo 8](#8-publicação-no-hugging-face)). Para baixar
à mão, a [página do modelo](https://huggingface.co/Daniel178452/surr-ditado-e2b)
tem o GGUF e o `Modelfile`. Até a 0.5 o modelo não era distribuído: o arquivo
tem 3,3 GB e só existia na máquina onde foi treinado.

Para recriar, siga [Como reproduzir](#como-reproduzir). Com o GGUF em mãos:

```sh
tools/ajuste-fino/ollama_cria.sh ~/.local/share/surr-ajuste-fino/gguf/r2/modelo-Q4_0-qat.gguf surr-ditado:e2b
# só no processador, mesmo com placa de vídeo:
CPU=1 tools/ajuste-fino/ollama_cria.sh ~/.local/share/surr-ajuste-fino/gguf/r2/modelo-Q4_0-qat.gguf surr-ditado:e2b-cpu
```

Em **Configurações → Pós-processamento**, escolha **Ollama (local)**, digite
`surr-ditado:e2b` e use **Testar**. Ele foi treinado para o prompt
**Ditado natural** e para os outros prompts de fábrica. Um prompt escrito por
você não foi medido.

- **Só no processador**, deixe o modelo sempre carregado
  (`OLLAMA_KEEP_ALIVE=-1`, como no README principal). A carga a frio cabe nos
  30 s, mas atrasa o primeiro ditado.
- **Ditado longo no processador:** 5 min de fala levam 67 s. Pela proporção,
  até uns 2 minutos cabem nos 30 s padrão; não foi medido. Para ditados mais
  longos, aumente o prazo em **Pós-processamento** (120 s cobre os 5 min).
- Para voltar, digite o modelo anterior (por exemplo `gemma4:12b-it-qat`).
  Para tirar o ajustado do Ollama: `ollama rm surr-ditado:e2b`.

## Limitações e o que não funcionou

- **Apaga conteúdo às vezes:** dois dos cinco erros no teste cego tiram texto
  (um "não", uma linha). A guarda de tamanho só pega a perda grande.
- **`homofono-mas`** ("eu tentei mais não consegui") falha no r2 inteiro e no
  modelo sem ajuste; "Eu tentei mais, não consegui" também é gramatical.
- **Mesclar o LoRA e requantizar em Q4_0** apaga o ajuste. Mesclado em
  Q4_K_M a Q8_0, o adaptador curto empatou ou perdeu até 2 casos no dev para
  o `mescla_q4_0.py`, em arquivos maiores; o Q8_0 levou 1,60 s por ditado,
  contra 1,02 s.
- **Adaptador separado no Ollama 0.40.19:** recusado.
- **Decodificação especulativa por n-gramas** deixou o ditado longo 1,5 a 2
  vezes mais lento na CPU
  ([abordagem que falhou](../../docs/learning/failed-especulacao-por-ngramas-na-cpu.md)).
- **Outras bases pesquisadas** (2026-12-02):
  - S5-nano (Qwen3.5-4B em pt-BR): 45/53 e 41/50 sem ajuste, mas ~3 s por
    ditado na CPU;
  - Microsoft Aion 2.3B: o GGUF usa uma arquitetura que nem o llama.cpp
    b12923 nem o Ollama carregam;
  - Qwen3.5-2B: arquitetura híbrida, que relê o prompt a cada ditado na CPU;
  - LFM3-1.7B: licença própria;
  - Gemma 4 E4B: 47/53 sem ajuste e ~2 vezes o tempo do E2B, o segundo
    candidato se o E2B não bastasse.
- **Cada rodada custa ~1h30 de placa** e o modelo do dia a dia fica fora dela
  nesse tempo.

## Como reproduzir

Com o `build-dev` compilado (`cmake --build build-dev`, na raiz do
repositório) e o ambiente do passo 1, a partir da pasta de dados:

```sh
cd ~/.local/share/surr-ajuste-fino
R=~/desenvolvimento/projetos/cpp/surr/tools/ajuste-fino
E=~/desenvolvimento/projetos/cpp/surr/tools/eval
# dados (o gemma4:12b no Ollama; o r2 usou os 3.212 primeiros textos)
python3 -I $R/gera_textos.py --n 10000 --saida dados/textos.jsonl --paralelo 3 --semente 1
venv/bin/python $R/rotula_b.py --textos dados/textos.jsonl --saida dados/rotulos_b.jsonl --n 2500 --paralelo 1
venv/bin/python $R/monta.py --textos dados/textos.jsonl --rotulos-b dados/rotulos_b.jsonl \
    --saida dados/r2 --variantes 4 --longos 250 --semente 2
python3 -I $R/equilibrio.py dados/r2                         # tamanho e equilíbrio
# treino (tire o gemma4:12b da placa antes: ollama stop gemma4:12b-it-qat)
venv/bin/python $R/treina.py --dados dados/r2 --conferir      # a prova do empacotamento
venv/bin/python $R/treina.py --dados dados/r2 --saida runs/r2 --epocas 1 --val-cada 40 --salvar-cada 40 --semente 2
# avaliação: adaptador e Q4_0 gravado, na CPU (gguf/r2/lora-f16.gguf e modelo-Q4_0-qat.gguf)
$R/avalia_rodada.sh runs/r2/final r2
SO_LORA=1 $R/avalia_rodada.sh runs/r2/passo-40 r2p40 $E/ditado.json $E/ditado-dev.json
python3 -I $R/compara.py $R/out/r2-lora-cpu-ditado-dev.txt $R/out/r2-q4qat-cpu-ditado-dev.txt
# só no escolhido, uma vez: o teste cego
$R/mede_gguf.sh cpu gguf/r2/modelo-Q4_0-qat.gguf r2-q4qat-cpu $E/ditado-teste.json
# a medição final e o modelo no Ollama (surr-ditado:e2b)
$R/final.sh "$PWD/gguf/r2/modelo-Q4_0-qat.gguf"
```

O r3 usou o mesmo caminho com `--curtos 4000 --semente 3` no `monta.py` e
`--semente 3` no treino.

## Como o treino cabe numa RTX 3060

- A tabela de embeddings por camada do E2B (PLE, 2,35 B parâmetros, 4,7 GB
  em bf16) fica na CPU: é só consulta, e o resultado vai para a placa.
- Várias falas por sequência com o prompt de sistema uma vez só (o "Ditado
  natural" tem 2.274 tokens). Cada fala enxerga o prompt e a si mesma, nunca
  as vizinhas, inclusive na janela deslizante de 512, e as posições dela
  recomeçam logo depois do prompt: é exatamente um pedido isolado do surr.
  O `--conferir` mostra a perda de cada exemplo empacotado igual à do pedido
  isolado.
- As 20 camadas finais reaproveitam K/V das anteriores; nelas, só as posições
  que preveem um token da resposta são calculadas.
- Perda só na resposta, com a cabeça de saída (262.144 tokens) em pedaços.

Detalhes e medidas: [pegadinha do treino na 3060](../../docs/learning/gotcha-treinar-gemma4-e2b-numa-3060.md).
