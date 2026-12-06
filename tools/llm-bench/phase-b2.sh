#!/bin/bash
# Resume after the power outage (2026-12-01): what phase B did not finish.
B=$(cd "$(dirname "$0")" && pwd)
U=http://127.0.0.1:11434
J='{"reasoning_effort":"none"}'
# 0) the two screening models that were still missing
$B/batch.sh gpu-o40 ollama $U "$J" tools/eval/dictation.json 1 ornith1.5-9b=ornith-1.5:9b mimo2.6-9b=mimo-v2.6:9b
FIN="gemma4-12b=gemma4:12b-it-qat nemotron3.5bolt-e4b=nemotron-3.5-bolt:e4b gemma4-e4b=gemma4:e4b-it-qat ministral3-8b=ministral-3:8b qwen3.5-9b=qwen3.5:9b-q4_K_M qwen3.5-4b=qwen3.5:4b-q4_K_M"
# 2) temperature 0 (and no presence penalty, which qwen3.5 ships enabled)
$B/batch.sh gpu-o40-t0 ollama $U '{"reasoning_effort":"none","temperature":0,"presence_penalty":0}' tools/eval/dictation.json 2 $FIN
# 3) the other set (26 cases: clean, formal, topics, short, English)
$B/batch.sh pos-gpu-o40 ollama $U "$J" tools/eval/post-processing.json 2 $FIN
