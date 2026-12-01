# Relatório da execução do plano 0.2

Daniel, o surr 0.2.0 está pronto, instalado no seu computador, funcionando e
publicado: <https://github.com/DanielFreitasDev/surr/releases/tag/v0.2.0>.
Nada do que a 0.1.0 fazia foi removido. O daemon que roda na sua sessão já é a
0.2.0 e subiu sem nenhum diálogo.

## O que mudou

**Transcrição local.** O serviço **Local** roda o modelo neste computador, sem
internet. Ele usa a [transcribe.cpp](https://github.com/handy-computer/transcribe.cpp),
a mesma biblioteca do Handy, num processo separado (`surr-engine`). Os arquivos
são os mesmos do Handy:

- Whisper Large v3 Turbo Q8_0, o padrão;
- Parakeet Ultra, Parakeet TDT v3, Qwen3-ASR e Whisper Large v3.

A página **Modelos locais** baixa o modelo, confere o SHA-256, retoma o download
de onde parou e testa com um clipe. Medido na sua RTX 3060: o Turbo transcreve
10 s de fala em 0,34 s.

**O Parakeet, que você citou.** Ele entrou, e é o melhor no processador. No
Parakeet Ultra o erro médio em pt-BR ficou em 12,95% (Turbo: 13,51%). Na CPU ele
leva 0,66 s para 10 s de fala, contra 10,3 s do Turbo. Por isso o catálogo o
recomenda para quem não tem placa de vídeo.

**Filtro de silêncio (VAD).** Antes de chamar qualquer serviço, o Silero VAD
confere se houve fala. Gravação sem fala não é enviada nem vira o "Obrigado por
assistir" que o Whisper inventa. Ele vem ligado; se falhar, o áudio segue
inteiro, como antes.

**Histórico com as gravações.** Dá para buscar sem acento, favoritar, ouvir,
copiar de novo, comparar o texto bruto com o final, retranscrever com outro
serviço, refinar, exportar e apagar.

**Transcrição de arquivo.** Pela janela (arrastar e soltar) ou por
`surr --transcribe arquivo.mp3 --output legenda.srt`. Aceita mp3, m4a, ogg,
opus, flac, wav e o áudio de mp4, mkv e webm. Um arquivo de 5 min leva 6,9 s na
GPU.

**Palavras personalizadas.** Você cadastra "GETRAN" e o que *soar* parecido
("G-Tran", "Gê Tran") vira GETRAN. Num conjunto fixo de 67 casos, acertou 40 de
42 trocas e não trocou nenhuma das 25 frases que não podiam mudar.

**Pós-processamento por LLM.** É opcional e começa desligado. Funciona com:

- Anthropic, OpenAI, OpenRouter, Groq, Moonshot, Z.ai, DeepSeek, Gemini,
  Mistral, xAI, Cerebras e Together;
- os locais: Ollama, LM Studio, llama.cpp, vLLM e Jan;
- dois personalizados, um compatível com a OpenAI e um no formato da Anthropic.

Se o LLM falhar, demorar ou devolver algo estranho, o surr cola o texto
original e avisa.

**O que mais o Handy tinha de bom:**

- controle por linha de comando (`--start`, `--stop`, `--toggle`, `--cancel`,
  `--status`);
- modos de tecla "alternar" e "híbrido";
- atalhos opcionais de refinar e cancelar;
- pré-carga do modelo enquanto a tecla está apertada e descarregamento depois
  de 5 min parado;
- sons de início, fim e erro;
- remoção de hesitações;
- um gancho para um programa seu;
- espaço ao final do texto;
- uma bandeja mais rica.

**Janela nova.** Tem navegação lateral no visual das Configurações do Plasma e
funciona nos temas claro e escuro.

**Os guias aplicados.** O `AGENTS.md` virou a entrada comum, o `CLAUDE.md` virou
ponte e o `LEARNING.md` virou índice, com 35 tópicos em `docs/learning/`. Os
commits seguem o padrão do guia.

## Onde o surr faz melhor que o Handy

- **O motor mora em processo separado.** Se o driver de vídeo travar, só ele
  cai. O surr repete aquele ditado no processador e avisa. Sair do processo
  também devolve a memória de vídeo inteira (medido).
- **Um servidor local não passa pelo proxy.** O Handy teve esse defeito.
- **Nenhuma falha vira texto colado, e nenhuma transcrição se perde.** O texto
  vai para o histórico antes da colagem.
- **O download é retomável** e só é usado depois de conferido.

## O que mudou de padrão

- **O histórico vem ligado e guarda a gravação de cada ditado.** Antes, o áudio
  era apagado logo após o envio. Fica só no seu computador
  (`~/.local/share/surr/`, permissão só sua): textos por 365 dias, gravações
  por 30 dias e até 1 GB. Para pausar, use a bandeja → **Pausar o histórico**.
  Para desligar ou apagar, use **Configurações → Histórico**.
- **O filtro de silêncio vem ligado.**
- Todo o resto começa desligado ou sem efeito. Seu serviço continua o servidor
  Whisper próprio e o atalho continua o Pause.

## Como foi validado

- **O juiz.** O `./verificar.sh` passou de 12 para **20 checks**, todos verdes,
  em 316 s. Cada um dos 8 checks novos foi visto **vermelho** com o defeito
  plantado numa cópia temporária do repositório (tabela em `EVIDENCIAS.md`,
  F11.1).
- **A suíte.** São 26 testes, entre eles um motor falso que trava, cai e
  responde lixo, o motor de verdade com clipes do FLEURS e um servidor de LLM
  simulado.
- **Ditados de ponta a ponta sem você.** Uma instância de teste isolada, com um
  microfone virtual, "falou" clipes do FLEURS: erro de palavras 0% com o modelo
  local.
- **No daemon instalado, quatro rodadas.** Local na GPU, Local na CPU, o seu
  servidor Whisper com o VAD ligado e o seu servidor com refinamento pelo Ollama.
  Todas deram certo e ficaram no histórico.
- **Revisão independente.** Quatro revisores de contexto limpo (Sonnet e Opus;
  nenhum Fable) leram o código novo. Dois defeitos graves foram achados e
  corrigidos, cada um com teste que falhava antes:
  - cancelar durante o "Refinando…" acabava colando o texto;
  - o motor às vezes respondia "ocupado" a um pedido encadeado.

  Destino de cada achado: `EVIDENCIAS.md`, F12.1.
- Todas as provas, com comando e saída: `docs/plano/EVIDENCIAS.md`.

## Decisões que tomei por você

- **O motor local roda num processo separado**, com Vulkan, e não CUDA. Não há
  CUDA no sistema, e o Vulkan foi o mais rápido nas medições.
- **O VAD roda sempre na CPU**, num motor próprio. Quem usa só a nuvem não paga
  a inicialização da placa de vídeo.
- **O Anthropic começa no `claude-opus-5-5`**, que é o que a orientação oficial
  manda; a tela deixa trocar. Não usei os `fallbacks` do servidor, porque um
  modelo trocado por trás mudaria o custo sem você ver.
- **Prompts editados e chaves de LLM gravam na hora**, como as chaves de
  transcrição. O resto da janela continua com Aplicar/OK.
- **O som de início silencia os primeiros 380 ms da gravação.** Medido: sem
  isso, o som saía na caixa e entrava no microfone. Os sons começam desligados.
- **Ficaram como estão, depois da revisão:**
  - uma palavra comum cadastrada como sigla (por exemplo "IA") troca a caixa
    também em "eu ia falar". Para esses casos, use a Substituição exata;
  - a folga de tamanho que deixa um prompt de "tópicos" crescer. A defesa
    contra injeção é o próprio prompt, que barrou 11 de 11 tentativas na
    avaliação.
- **Apaguei os 4 registros de teste do daemon real**, com as gravações, depois
  da prova. Assim o seu histórico começa vazio.

## O que ficou pendente

- **Pós-processamento com chave de verdade.** Não há chave de LLM paga nesta
  máquina, nem da Groq. Por isso esses provedores foram provados só contra um
  servidor simulado. A caixinha está em "Só eu julgo".
- **As caixinhas novas de "Só eu julgo" são suas:**
  - ditar com o Local pela tecla Pause, com a sua voz;
  - reiniciar a máquina sem o diálogo voltar;
  - ligar um atalho opcional;
  - ouvir uma gravação;
  - transcrever um arquivo pela janela;
  - dizer se a janela ficou bonita;
  - conferir se as palavras personalizadas acertam os seus nomes.
- **Modelo local que "pensa" é lento no refinamento.** O `qwen3:4b` do Ollama
  leva de 20 a 50 s. O Ollama 0.33 não deixa desligar o raciocínio pela API
  compatível com OpenAI (testei três formas). Às vezes ele estoura o limite e o
  surr cola o original.
- **Achados de baixa gravidade da revisão** ficaram listados para a 0.3, nas
  pendências do `DIARIO.md`. Nenhum perde transcrição.
- **O cliente `surr --status`** às vezes imprime avisos do Qt ao sair
  (`QThreadStorage …`). A resposta está certa. É cosmético, fica para a 0.3.
- **A sua área de transferência** ficou com a frase de um clipe de teste ("O
  gabinete do governador afirmou que 19 dos feridos eram agentes policiais.").

## Como voltar para a 0.1.0, se precisar

```bash
cd ~/desenvolvimento/projetos/cpp/surr
tools/plano/reverter.sh            # para o daemon, devolve os arquivos da 0.1.0 e inicia
tools/plano/reverter.sh --com-surrrc   # idem, e devolve também o surrrc antigo
```

O backup está em `~/.local/share/surr-backup/0.1.0/`, conferido por SHA-256. Um
`surrrc` gravado pela 0.2 funciona na 0.1.0, que ignora as chaves novas.

## Números da execução

- **Daemon real:** 2 reinícios, de um orçamento de 4. Os dois foram saudáveis,
  em 2 e 3 s.
- **Subagentes:** 4, todos de revisão e só leitura.
- **Temperatura:** a GPU passou de 78 °C só durante as respostas do Ollama. A
  avaliação esperava a placa voltar a 65 °C antes de cada caso.

LEARNING: 12 tópicos novos e 1 atualizado em `docs/learning/` (índice no `LEARNING.md`, 35 tópicos); comandos da 0.2 no `AGENTS.md`.
