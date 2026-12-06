#!/bin/bash
# GPU: llama.cpp (CUDA, b12909) with the same GGUF as Ollama, through surr's "llamacpp" profile.
B=$(cd "$(dirname "$0")" && pwd)
cd "$B/../.."
for m in $(curl -s --noproxy '*' http://127.0.0.1:11434/api/ps | python3 -I -c 'import json,sys; print(" ".join(x["name"] for x in json.load(sys.stdin)["models"]))'); do
  curl -s --noproxy '*' http://127.0.0.1:11434/api/generate -d "{\"model\":\"$m\",\"keep_alive\":0}" > /dev/null
done
sleep 2
T0='{"temperature":0,"presence_penalty":0}'
for item in gemma4-12b=gemma4:12b-it-qat qwen3.5-4b=qwen3.5:4b-q4_K_M ornith1.5-9b=ornith-1.5:9b; do
  label=${item%%=*}; model=${item#*=}
  "$B/llama.sh" cuda "$model" 18900 || continue
  "$B/run.sh" gpu-lcpp-$label llamacpp http://127.0.0.1:18900 "$model" '{}' tools/eval/dictation.json 1
  "$B/run.sh" gpu-lcpp-t0-$label llamacpp http://127.0.0.1:18900 "$model" "$T0" tools/eval/dictation.json 1
  kill "$(cat "$B/out/llama-18900.pid")"; sleep 3
done
echo DONE
