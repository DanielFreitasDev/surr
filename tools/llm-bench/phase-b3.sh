#!/bin/bash
# Temperature 0 (the candidate configuration for the product) on the ones still missing.
B=$(cd "$(dirname "$0")" && pwd)
U=http://127.0.0.1:11434
T0='{"reasoning_effort":"none","temperature":0,"presence_penalty":0}'
$B/batch.sh gpu-o40-t0 ollama $U "$T0" tools/eval/dictation.json 2 ornith1.5-9b=ornith-1.5:9b mimo2.6-9b=mimo-v2.6:9b
# The small ones (CPU candidates): quality is measured here, fast; on the CPU, latency.
$B/batch.sh gpu-o40-t0 ollama $U "$T0" tools/eval/dictation.json 1 \
  qwen3.5-2b=qwen3.5:2b-q4_K_M qwen3.5-0.8b=qwen3.5:0.8b gemma4-e2b=gemma4:e2b-it-qat granite4.2-3b=granite4.2:3b \
  ministral3-3b=ministral-3:3b lfm3-1.7b=lfm3:1.7b nemotron3nano-4b=nemotron-3-nano:4b bonsai2-4b=bonsai-2:4b \
  qwen3.5-4b-mtp=qwen3.5:4b-mtp-q4_K_M qwen3.5-2b-mtp=qwen3.5:2b-mtp-q4_K_M
$B/batch.sh pos-gpu-o40-t0 ollama $U "$T0" tools/eval/post-processing.json 2 \
  gemma4-12b=gemma4:12b-it-qat nemotron3.5bolt-e4b=nemotron-3.5-bolt:e4b gemma4-e4b=gemma4:e4b-it-qat \
  ministral3-8b=ministral-3:8b qwen3.5-9b=qwen3.5:9b-q4_K_M qwen3.5-4b=qwen3.5:4b-q4_K_M ornith1.5-9b=ornith-1.5:9b
