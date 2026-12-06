#!/bin/bash
# CPU: segundo Ollama sem GPU (porta 11435), com a configuração do produto (temperatura 0).
# 12 primeiros casos de cada (latência); a qualidade de cada modelo vem da GPU.
B=$(cd "$(dirname "$0")" && pwd)
"$B/ollama-cpu.sh" > /dev/null || exit 1
U=http://127.0.0.1:11435
T0='{"reasoning_effort":"none","temperature":0,"presence_penalty":0}'
MAX=12 $B/batch.sh cpu-o40-t0-max12 ollama $U "$T0" tools/eval/dictation.json 1 \
  nemotron3.5bolt-e4b=nemotron-3.5-bolt:e4b qwen3.5-4b=qwen3.5:4b-q4_K_M qwen3.5-4b-mtp=qwen3.5:4b-mtp-q4_K_M \
  gemma4-e4b=gemma4:e4b-it-qat ornith1.5-9b=ornith-1.5:9b ministral3-8b=ministral-3:8b \
  gemma4-12b=gemma4:12b-it-qat gemma4-e2b=gemma4:e2b-it-qat
kill "$(cat "$B/out/ollama-cpu.pid")"
