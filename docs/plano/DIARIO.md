# Diário da execução do plano 0.2

Releia isto (com a §3 do plano e a fase em andamento) depois de qualquer resumo
de contexto.

## Estado

- **Plano 0.2 concluído (2026-12-01 05:20 UTC):** todas as caixinhas `[x]`; 0.2.0 instalada, `main` e tag
  `v0.2.0` enviados, release publicada. Projeto congelado de novo na 0.2.0.
- Reinícios do daemon real: **2 de 4** (F0.5, 2026-11-30 22:58, saudável em 2 s; F12.3, 2026-12-01 02:07,
  instalação da 0.2.0, saudável em 3 s)

## Alterações vivas na máquina

| Desde | O quê | Como desfazer |
|---|---|---|
| ~~2026-11-30 22:57~~ | ~~`systemd-inhibit --what=sleep` por 12 h~~ | **encerrado 2026-12-01 02:12** (F12.5) |
| 2026-12-01 02:07 | 0.2.0 instalada em `~/.local` (daemon em uso) | é o entregável; volta: `tools/plano/reverter.sh` |
| ~~2026-12-01 02:15~~ | ~~F12.4: `surrrc` alterado durante as rodadas~~ | **encerrada 02:10 (UTC 05:10)**: restaurado, SHA igual, `diff` limpo |

- 2026-12-01 00:53: removidos `~/.local/share/surr/history.sqlite3` (+ `-wal`, `-shm`) e
  `recordings/` vazios, criados pela `surr-probe-history` rodada sem XDG isolado (0 registros,
  0 gravações, conferido antes). A sonda agora não cria banco. Os modelos em `models/` ficam (F4).

## Fatos medidos que divergem do plano ou o completam

- O binário instalado em `~/.local/bin/surr` (0.1.0, de 18/10) é **anterior** ao
  HEAD `43eb8d3`: não tem o `TextReplacer` (zero ocorrências de `replacements`
  no binário). O backup guarda exatamente o que estava instalado.
- O serviço em uso pelo Daniel é o **Whisper próprio** (`provider=cepify`), com
  `terminalPaste=true` e um microfone USB escolhido. A F12.4 (iii) usa esse
  serviço.
- Linha de base do `verificar.sh` no `main` intocado: 12/12, `rc=0`.

## Regras dos guias que mudam o que o projeto fazia (F1.1)

- **CONTEXT:** `AGENTS.md` passa a ser a entrada comum e obrigatória; o
  `CLAUDE.md` vira ponte (`@AGENTS.md`, `@LEARNING.md`); o `LEARNING.md` vira
  índice com menos de 200 linhas e um tópico por arquivo em `docs/learning/`,
  com cabeçalho (`name`, `description`, `type`, `category`, `date`).
- **COMMITS:** Conventional Commits em pt-BR (antes: "Área: frase"); sem rodapé de
  atribuição a IA (prevalece sobre o lembrete automático do Claude Code); nunca
  `git add -A` às cegas.
- **ENGENHARIA:** §8 prazo em toda chamada de rede e processo externo; §7 SQL
  parametrizado, `CHECK`/`NOT NULL`, datas em UTC; §10 estados carregando, vazio,
  erro e sucesso em toda página; §14 teste de regressão primeiro, nunca afrouxar
  teste; §15 injeção de prompt é o risco nº 1, saída do LLM é dado não confiável,
  avaliação com conjunto fixo de casos; §18 revisão do diff antes de entregar.
- **ORQUESTRAÇÃO:** `model` e `effort` explícitos; escrita num fio só; no máximo 10
  subagentes na tarefa sem "ok"; nunca Fable.
- **COMUNICAÇÃO:** relatório em pt-BR didático: o que mudou, por quê, como foi
  validado; explicar termo técnico na primeira vez.

## Decisões

- **Ordem das fases:** F3/F4 antes da F2, porque o motor é o risco maior e o build longo roda em
  segundo plano enquanto o resto é escrito. A F2 é feita antes das páginas das outras fases.
- **VAD em motor próprio, sempre CPU** (`VadAnalyzer`): quem usa só a Groq não paga a inicialização do
  Vulkan; o processo é pequeno e sai depois de 10 min ocioso.
- **`--instance` sempre sem portal** e sem bandeja/notificações: um teste nunca pode abrir diálogo nem
  aparecer na área de trabalho do Daniel.
- **Busca do histórico com FTS5** (o SQLite do Qt 6.10 tem `ENABLE_FTS5`): sem acento e sem caixa,
  melhor que `LIKE` para português; o plano B (`LIKE`) não foi preciso.
- **Cancelar download apaga o `.part`**; queda de rede o mantém para retomar.
- **`--accelerator` é argumento de partida do motor**, porque a máscara de backends da transcribe.cpp é
  fixada no primeiro registro. Trocar de acelerador sobe outro processo.
- **Commit `bdeeca5` não compila sozinho** (a sonda usa `Settings::localModel`, que entrou no commit
  seguinte `85db033`). Já estava enviado; não reescrevo histórico. Daqui em diante, conferir a ordem.

- **Sem `fallbacks` do lado da Anthropic:** o modelo é escolha do usuário e, se o LLM recusar ou
  falhar, o surr já cola o texto original e avisa. Um segundo modelo escolhido pelo servidor mudaria o
  custo e o comportamento sem o usuário ver.
- **Prompts editados e chaves de LLM gravam na hora**, fora do rascunho (Aplicar/OK): são, como as
  chaves de transcrição, coisas com botão "Salvar" próprio; o resto da página segue o rascunho.
- **Serviços montados num lugar só** (`Services::makeTranscriber`, `Services::postProcessConfig`):
  daemon, janela e linha de comando montam igual, e a chave é lida do KWallet na hora.
- **Avaliação no Ollama com `--esfriar`:** a GPU passou de 78 °C várias vezes com o qwen3:4b (o
  emulador Android e o whisper-turbo-api do Daniel dividem a placa). Pausar a sonda não esfria nada —
  quem gera é o Ollama —, então a sonda espera a placa voltar a 65 °C antes de cada caso.

- **Groq sem chave nesta máquina:** a avaliação F8.7 rodou só no Ollama; a Groq e os outros provedores com
  chave ficam no servidor simulado e numa caixinha de "Só eu julgo" (regra do próprio item).
- **qwen3:4b no Ollama 0.33 não desliga o raciocínio pela API compatível com OpenAI** (medido:
  `think:false` ignorado; `reasoning_effort:"none"` põe o raciocínio no `content`, sem marcas). Não há como
  tirar isso do lado do surr sem um dialeto nativo do Ollama; o prazo e a queda para o original cobrem.
- **Sons:** a guarda silencia a captura até 380 ms depois do som de início (130 ms de som + 250 ms de
  latências). Medido com o microfone virtual, o pior caso.

- **Revisão da 0.2, o que fica como está:** (1) palavras personalizadas que só mudam a caixa de uma palavra
  comum ("ia" → "IA") — sem dicionário não dá para distinguir; quem cadastra sigla que é palavra comum usa a
  Substituição exata; (2) folga de +200 caracteres na validação do LLM — existe para os prompts que
  expandem; a defesa contra injeção é o prompt (11/11 na avaliação).

## Pendências

- Commits `a561975`, `31788db`, `925ac1d` não compilam testes novos sozinhos (o CMake entrou no commit
  seguinte); o código de cada um compila. Já enviados; registro e sigo com mais cuidado.
- Instância de teste: `--instance` força `--no-portal` (decisão conservadora; ver Decisões).
- **Para a 0.3 (achados de baixa gravidade da revisão, F12.1):** número de geração nos callbacks do
  `LocalProvider` e do `ModelDownloader`; reentrância no timeout do `EngineClient`; apagar modelo durante a
  verificação; arquivo corrompido re-somado a cada `refresh`; `importFile` com download ativo; `fsync` antes
  do `rename`; gravar o bruto se o daemon encerra durante o refinamento; parcial na falha de um pedaço de
  arquivo; não aplicar configuração no meio de um ditado; nome do WAV por instância; guarda por `runId` na
  falha atrasada da transcrição.
- `surr --status` às vezes imprime `QThreadStorage … destroyed before end of thread` ao sair (cosmético).
