#!/bin/bash
B=$(cd "$(dirname "$0")" && pwd)
U=http://127.0.0.1:11434
FIN="gemma4-12b=gemma4:12b-it-qat nemotron3.5bolt-e4b=nemotron-3.5-bolt:e4b gemma4-e4b=gemma4:e4b-it-qat ministral3-8b=ministral-3:8b qwen3.5-9b=qwen3.5:9b-q4_K_M qwen3.5-4b=qwen3.5:4b-q4_K_M"
# 1) três repetições com os padrões do Ollama (raciocínio desligado)
$B/batch.sh gpu-o40 ollama $U '{"reasoning_effort":"none"}' tools/eval/dictation.json 3 $FIN
# 2) temperatura 0 (e sem penalidade de presença, que o qwen3.5 traz ligada)
$B/batch.sh gpu-o40-t0 ollama $U '{"reasoning_effort":"none","temperature":0,"presence_penalty":0}' tools/eval/dictation.json 2 $FIN
# 3) o outro conjunto (26 casos: clean, formal, tópicos, curto, inglês)
$B/batch.sh pos-gpu-o40 ollama $U '{"reasoning_effort":"none"}' tools/eval/post-processing.json 2 $FIN
