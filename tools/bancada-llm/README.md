# Bancada do LLM do pós-processamento

Scripts e dados brutos da campanha que escolheu os modelos sugeridos na página
Pós-processamento: 21 modelos locais, na GPU e na CPU, pelo Ollama e pelo
llama.cpp (2026-12-01), mais o Claude Haiku 5.5 na nuvem para comparar
(2026-12-02) e o Gemma 4 E2B ajustado para o surr
([`tools/ajuste-fino/`](../ajuste-fino/README.md), medido pelo `final.sh` de
lá com os scripts daqui, em 2026-12-02). Tudo passa pelo caminho do surr (`surr-probe-llm`: perfil,
prompt Ditado natural, limpeza do raciocínio, guarda de tamanho). Como o
daemon, a sonda manda ao modelo a grafia fixa e as Substituições de cada
caso, e avalia a resposta dele. Fica de fora só a troca direta, que o daemon
faz antes e depois do LLM (ACHADOS §19).

- **Conclusões e tabelas:** [ACHADOS §19](../../docs/ACHADOS-DO-AMBIENTE.md)
  e [o tópico de desempenho](../../docs/learning/performance-llm-local-no-pos-processamento.md).
- **Máquina e versões** (hardware, sistema, driver, Ollama, llama.cpp):
  [ACHADOS §20](../../docs/ACHADOS-DO-AMBIENTE.md).
- **Casos:** [`tools/eval/ditado.json`](../eval/ditado.json) (53) e
  [`tools/eval/pos-processamento.json`](../eval/pos-processamento.json) (26).

## Resultados (`out/`)

Cada configuração tem um rótulo: `<hardware>-<servidor>[-ajuste]-<modelo>`.

| Parte do rótulo | Significado |
|---|---|
| `gpu-`, `cpu-` | RTX 3060, ou um segundo Ollama sem GPU (porta 11435) |
| `o40` | Ollama 0.40.19; `ollama033`, o 0.33.2; `lcpp`, o llama.cpp b12909 |
| `t0` | `temperature: 0` e `presence_penalty: 0` injetados (hoje são o padrão do perfil) |
| `max12` | só os 12 primeiros casos (latência na CPU) |
| `ctx8192` | contexto de 8192 no servidor |
| `pos-` | o conjunto de 26 casos |
| `nuvem-` | modelo de nuvem (`nuvem.sh`) |
| `longo-`, `frio-` | ditado de ~5 min; primeiro ditado na CPU com o modelo fora da memória |
| `surr-ditado-e2b` | o Gemma 4 E2B ajustado (`surr-ditado:e2b` no Ollama), pelo `tools/ajuste-fino/final.sh` |

| Arquivo | Conteúdo |
|---|---|
| `<rótulo>.r<N>.txt` | a rodada N pela sonda: cada caso, aprovado ou não, tempo e resposta |
| `<rótulo>.cold.txt` | a chamada fria, o `ollama ps` e a memória da GPU logo depois |
| `<rótulo>.jsonl` | cada pedido e resposta pelo proxy: tokens, motivo de parada, tempo, texto |
| `longo-*.txt`, `frio-*.txt` | os testes de ditado longo e de carga fria |
| `memoria.txt` | memória de vídeo e RAM real (RSS) de cada modelo |
| `ollama-0123-*.txt` | o HTTP 400 do Ollama 0.12.3 e o surr depois da correção |
| `*.log` | logs dos servidores de teste (Ollama e `llama-server`); o do segundo Ollama na medição do E2B ajustado é o `ollama-cpu-surr-ditado-e2b.log` |

Nos resultados, `tools/bancada-llm`, `<repo>` e `~/` substituem os caminhos da
máquina, e `GPU-<id>` substitui o identificador da placa. As linhas
`Couldn't start kwalletd` nos resultados de nuvem são esperadas: o KWallet
fica fora de alcance de propósito (ver `nuvem.sh`).

Resumo de uma ou mais rodadas, na raiz do repositório:

```bash
python3 -I tools/bancada-llm/analyze.py tools/bancada-llm/out tools/eval/ditado.json gpu-o40-t0-gemma4-12b
```

## Scripts

Os caminhos saem da pasta do próprio script; rode da raiz do repositório,
com o `build-dev` compilado (`cmake --build build-dev`).

| Script | Para quê |
|---|---|
| `run.sh` | uma configuração: proxy na frente do servidor, chamada fria e N rodadas |
| `batch.sh`, `fase-*.sh` | as fases da campanha, com seus logs (`*.log`) |
| `proxy.py` | proxy HTTP que injeta campos no corpo e registra cada pedido no `.jsonl` |
| `analyze.py` | resumo por configuração: aprovados, faixa, quedas, médias, p50, p90 e cada regra |
| `nuvem.sh` | um modelo de nuvem; a chave vem de `SURR_BANCADA_CHAVE` e não fica no disco |
| `longo.sh` + `ditado-longo.txt` | ditado longo (824 palavras, ~5 min de fala) |
| `frio-cpu.sh` | primeiro ditado na CPU com o modelo fora da memória |
| `memoria.sh`, `vram.sh` | RAM real e memória de vídeo por modelo |
| `think_probe.py`, `think_probe2.py` | quem "pensa" por padrão, direto na `/v1` |
| `ollama-cpu.sh`, `ollama-ctx.sh`, `ollama-velho.sh`, `ollama-0123.sh` | Ollamas extras em outras portas (só CPU, contexto 8192, 0.33.2, 0.12.3), sem mexer no serviço |
| `llama.sh`, `baixa_llamacpp.py` | `llama-server` com o mesmo GGUF do Ollama; os binários oficiais são baixados com o SHA-256 conferido |
| `pull.sh`, `blob.py` | baixar os candidatos; achar o GGUF de um modelo do Ollama |

Exemplos:

```bash
# um modelo local, 2 rodadas, no serviço do Ollama
tools/bancada-llm/run.sh gpu-o40-gemma4-12b ollama http://127.0.0.1:11434 gemma4:12b-it-qat '{}' tools/eval/ditado.json 2

# um modelo de nuvem: 3 rodadas dos 53 casos, 2 dos 26 e o ditado longo.
# A chave entra sem eco e sem ir ao histórico do shell.
read -rs SURR_BANCADA_CHAVE; export SURR_BANCADA_CHAVE
tools/bancada-llm/nuvem.sh nuvem-haiku-5-5 anthropic claude-haiku-5-5 3 2
```

## Para repetir

Na máquina das medições, depois da campanha, ficaram no Ollama só os três
modelos sugeridos (`gemma4:12b-it-qat`, `nemotron-3.5-bolt:e4b` e
`gemma4:e4b-it-qat`). Os outros 18 voltam com `pull.sh <modelo>…`; os nomes
estão nas tabelas da ACHADOS §19. Os binários do llama.cpp e do Ollama 0.12.3
também foram apagados:

- `llama.sh` procura `$LLAMACPP/<cuda|vulkan|cpu>/llama-b*/llama-server` (padrão
  `tools/bancada-llm/llamacpp/`) e, na CUDA, o `cudart-*` da mesma release.
  `baixa_llamacpp.py b12909 <pasta> <arquivos da release>` baixa e confere o
  SHA-256 que o GitHub publica.
- `ollama-0123.sh` pede `OLLAMA_0123=<pasta>` com o Ollama 0.12.3 extraído
  (`ollama-linux-amd64.tgz` da release v0.12.3).
- `ollama-velho.sh` usa a cópia do 0.33.2 guardada em `/opt/ollama-0.33.2`.

As instâncias extras e os binários ficam fora do git (`.gitignore`).

Depois da mudança para esta pasta, em 2026-12-02, foram executados de novo
`run.sh`, `longo.sh`, `nuvem.sh` e `analyze.py`. Os outros scripts só
tiveram os caminhos trocados.
