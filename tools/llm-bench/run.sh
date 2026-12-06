#!/bin/bash
# One configuration of the battery: model + server + injected parameters.
#
#   run.sh <label> <surr-provider> <server without /v1> <model> <injected-json> <eval.json> <repetitions>
#
# First measures the cold call (model unloaded in Ollama; in llama.cpp, prompt
# not yet in the cache) through surr's path, with a generous deadline; then
# runs the fixed evaluation with the daemon's default deadline (30 s).
set -u
BENCH=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$BENCH/../.." && pwd)
PROBE=$REPO/build-dev/bin/surr-probe-llm
label=$1 provider=$2 upstream=$3 model=$4 inject=$5 evalf=$6 reps=$7
OUT=$BENCH/out; mkdir -p "$OUT"
port=$(( 18000 + RANDOM % 1000 ))
rm -f "$OUT/$label.jsonl"
python3 -I "$BENCH/proxy.py" --listen $port --upstream "$upstream" --inject "$inject" --log "$OUT/$label.jsonl" &
pp=$!
trap 'kill $pp 2>/dev/null' EXIT
sleep 0.7
base="http://127.0.0.1:$port/v1"

# Ollama: unload everything (clean VRAM), warm up once (the first load of
# each model compiles kernels and reads the disk: a one-time cost, measured
# at 36-44 s) and unload again, so the cold call measures only load + prompt.
unload_all() {
  for m in $(curl -s --noproxy '*' "$upstream/api/ps" | python3 -I -c 'import json,sys; print(" ".join(x["name"] for x in json.load(sys.stdin)["models"]))'); do
    curl -s --noproxy '*' "$upstream/api/generate" -d "{\"model\":\"$m\",\"keep_alive\":0}" > /dev/null
  done
  sleep 2
}
if [ "$provider" = ollama ]; then
  unload_all
  curl -s --noproxy '*' "$upstream/api/generate" -d "{\"model\":\"$model\",\"prompt\":\"oi\",\"stream\":false,\"options\":{\"num_predict\":1}}" > /dev/null
  unload_all
fi
{
  echo "### $label  ($model @ $upstream, injects $inject)"
  echo "### cold:"
  $PROBE --provider "$provider" --base "$base" --model "$model" --prompt dictation --timeout 600 \
    --text "eu tentei mais não consegui abrir o arquivo, aí eu mandei pro João"
  [ "$provider" = ollama ] && OLLAMA_HOST=${upstream#http://} ollama ps | sed 's/^/### ps: /'
  nvidia-smi --query-gpu=memory.used,temperature.gpu --format=csv,noheader | sed 's/^/### gpu: /'
} > "$OUT/$label.cold.txt" 2>&1

for i in $(seq 1 "$reps"); do
  $PROBE --provider "$provider" --base "$base" --model "$model" --eval "$evalf" --mostrar --esfriar --timeout "${TIMEOUT:-30}" ${MAX:+--max $MAX} \
    > "$OUT/$label.r$i.txt" 2>&1
done
echo "$label pronto"
