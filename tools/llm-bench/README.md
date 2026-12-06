# LLM post-processing bench

Scripts and raw data of the campaign that chose the models suggested on the
Post-processing page: 21 local models, on the GPU and on the CPU, through
Ollama and llama.cpp (2026-12-01), plus Claude Haiku 5.5 in the cloud for
comparison (2026-12-02) and the Gemma 4 E2B fine-tuned for surr
([`tools/finetune/`](../finetune/README.md), measured by the `final.sh` there
with the scripts here, on 2026-12-02). Everything goes through surr's own path
(`surr-probe-llm`: profile, Natural dictation prompt, reasoning cleanup, length
guard). Like the daemon, the probe sends the model the fixed spelling and the
Replacements of each case, and evaluates its answer. The only thing left out is
the direct replacement that the daemon applies before and after the LLM
(FINDINGS section 19).

- **Conclusions and tables:** [FINDINGS section 19](../../docs/ENVIRONMENT-FINDINGS.md)
  and [the performance topic](../../docs/learning/performance-local-llm-postprocessing.md).
- **Machine and versions** (hardware, system, driver, Ollama, llama.cpp):
  [FINDINGS section 20](../../docs/ENVIRONMENT-FINDINGS.md).
- **Cases:** [`tools/eval/dictation.json`](../eval/dictation.json) (53) and
  [`tools/eval/post-processing.json`](../eval/post-processing.json) (26).

## Results (`out/`)

Each configuration has a label: `<hardware>-<server>[-tuning]-<model>`. The
data files keep their original Portuguese prefixes (`longo-`, `frio-`,
`nuvem-`, `memoria`) and the Portuguese dictation texts.

| Label part | Meaning |
|---|---|
| `gpu-`, `cpu-` | RTX 3060, or a second Ollama without GPU (port 11435) |
| `o40` | Ollama 0.40.19; `ollama033`, 0.33.2; `lcpp`, llama.cpp b12909 |
| `t0` | `temperature: 0` and `presence_penalty: 0` injected (today these are the profile default) |
| `max12` | only the first 12 cases (CPU latency) |
| `ctx8192` | 8192 context on the server |
| `pos-` | the 26-case set |
| `nuvem-` | cloud model (`cloud.sh`) |
| `longo-`, `frio-` | ~5 min dictation; first dictation on the CPU with the model out of memory |
| `surr-ditado-e2b` | the fine-tuned Gemma 4 E2B (`surr-ditado:e2b` in Ollama), through `tools/finetune/final.sh` |

| File | Contents |
|---|---|
| `<label>.r<N>.txt` | round N through the probe: each case, passed or not, time and answer |
| `<label>.cold.txt` | the cold call, `ollama ps` and GPU memory right after |
| `<label>.jsonl` | each request and response through the proxy: tokens, stop reason, time, text |
| `longo-*.txt`, `frio-*.txt` | the long-dictation and cold-load tests |
| `memoria.txt` | video memory and real RAM (RSS) of each model |
| `ollama-0123-*.txt` | the HTTP 400 from Ollama 0.12.3 and surr after the fix |
| `*.log` | logs of the test servers (Ollama and `llama-server`); the one for the second Ollama in the fine-tuned E2B measurement is `ollama-cpu-surr-ditado-e2b.log` |

In the results, `tools/llm-bench`, `<repo>` and `~/` stand in for the machine's
paths, and `GPU-<id>` stands in for the card's identifier. The
`Couldn't start kwalletd` lines in the cloud results are expected: KWallet is
deliberately out of reach (see `cloud.sh`).

Summary of one or more rounds, from the repository root:

```bash
python3 -I tools/llm-bench/analyze.py tools/llm-bench/out tools/eval/dictation.json gpu-o40-t0-gemma4-12b
```

## Scripts

Paths are derived from the script's own folder; run from the repository root,
with `build-dev` built (`cmake --build build-dev`).

| Script | Purpose |
|---|---|
| `run.sh` | one configuration: proxy in front of the server, cold call and N rounds |
| `batch.sh`, `phase-*.sh` | the phases of the campaign, with their logs (`*.log`) |
| `proxy.py` | HTTP proxy that injects fields into the body and records each request in the `.jsonl` |
| `analyze.py` | per-configuration summary: passes, range, fallbacks, means, p50, p90 and each rule |
| `cloud.sh` | a cloud model; the key comes from `SURR_BANCADA_CHAVE` and never touches the disk |
| `long.sh` + `long-dictation.txt` | long dictation (824 words, ~5 min of speech) |
| `cold-cpu.sh` | first dictation on the CPU with the model out of memory |
| `memory.sh`, `vram.sh` | real RAM and video memory per model |
| `think_probe.py`, `think_probe2.py` | who "thinks" by default, straight on `/v1` |
| `ollama-cpu.sh`, `ollama-ctx.sh`, `ollama-old.sh`, `ollama-0123.sh` | extra Ollamas on other ports (CPU only, 8192 context, 0.33.2, 0.12.3), without touching the service |
| `llama.sh`, `download_llamacpp.py` | `llama-server` with the same GGUF as Ollama; the official binaries are downloaded with the SHA-256 checked |
| `pull.sh`, `blob.py` | pull the candidates; find the GGUF of an Ollama model |

Examples:

```bash
# a local model, 2 rounds, on the Ollama service
tools/llm-bench/run.sh gpu-o40-gemma4-12b ollama http://127.0.0.1:11434 gemma4:12b-it-qat '{}' tools/eval/dictation.json 2

# a cloud model: 3 rounds of the 53 cases, 2 of the 26 and the long dictation.
# The key goes in without echo and without reaching the shell history.
read -rs SURR_BANCADA_CHAVE; export SURR_BANCADA_CHAVE
tools/llm-bench/cloud.sh nuvem-haiku-5-5 anthropic claude-haiku-5-5 3 2
```

## To repeat it

On the measurement machine, after the campaign, only the three suggested
models (`gemma4:12b-it-qat`, `nemotron-3.5-bolt:e4b` and `gemma4:e4b-it-qat`)
were left in Ollama. The other 18 come back with `pull.sh <model>...`; their
names are in the FINDINGS section 19 tables. The llama.cpp and Ollama 0.12.3
binaries were also deleted:

- `llama.sh` looks for `$LLAMACPP/<cuda|vulkan|cpu>/llama-b*/llama-server`
  (default `tools/llm-bench/llamacpp/`) and, for CUDA, the `cudart-*` of the
  same release. `download_llamacpp.py b12909 <folder> <release files>`
  downloads and checks the SHA-256 that GitHub publishes.
- `ollama-0123.sh` needs `OLLAMA_0123=<folder>` with Ollama 0.12.3 extracted
  (`ollama-linux-amd64.tgz` from release v0.12.3).
- `ollama-old.sh` uses the 0.33.2 copy kept in `/opt/ollama-0.33.2`.

The extra instances and the binaries stay out of git (`.gitignore`).

After the move to this folder, on 2026-12-02, `run.sh`, `long.sh`, `cloud.sh`
and `analyze.py` were run again. The other scripts only had their paths
changed.
