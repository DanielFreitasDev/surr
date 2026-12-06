#!/bin/bash
# CPU, part 2: the 53 cases on the candidates, and llama.cpp (CPU) with the same GGUF files.
B=$(cd "$(dirname "$0")" && pwd)
cd "$B/../.."
T0='{"reasoning_effort":"none","temperature":0,"presence_penalty":0}'
"$B/ollama-cpu.sh" > /dev/null || exit 1
# Does the first call with a cold model blow the 30 s limit? And the following ones?
"$B/cold-cpu.sh" frio-cpu-nemotron3.5bolt-e4b nemotron-3.5-bolt:e4b
"$B/cold-cpu.sh" frio-cpu-gemma4-e4b gemma4:e4b-it-qat
$B/batch.sh cpu-o40-t0 ollama http://127.0.0.1:11435 "$T0" tools/eval/dictation.json 1 \
  nemotron3.5bolt-e4b=nemotron-3.5-bolt:e4b gemma4-e4b=gemma4:e4b-it-qat ornith1.5-9b=ornith-1.5:9b
kill "$(cat "$B/out/ollama-cpu.pid")"; sleep 3
# llama.cpp on the CPU (-t 6, the 6 physical cores), surr's llamacpp profile
L='{"temperature":0,"presence_penalty":0}'
for item in qwen3.5-4b=qwen3.5:4b-q4_K_M nemotron3.5bolt-e4b=nemotron-3.5-bolt:e4b gemma4-e4b=gemma4:e4b-it-qat; do
  label=${item%%=*}; model=${item#*=}
  "$B/llama.sh" cpu "$model" 18901 || continue
  MAX=12 "$B/run.sh" cpu-lcpp-t0-max12-$label llamacpp http://127.0.0.1:18901 "$model" "$L" tools/eval/dictation.json 1
  kill "$(cat "$B/out/llama-18901.pid")"; sleep 3
done
echo DONE
