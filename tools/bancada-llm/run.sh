#!/bin/bash
# Uma configuração da bateria: modelo + servidor + parâmetros injetados.
#
#   run.sh <rótulo> <provedor-do-surr> <servidor sem /v1> <modelo> <json-injetado> <eval.json> <repetições>
#
# Mede primeiro a chamada fria (modelo descarregado no Ollama; no llama.cpp,
# prompt ainda fora do cache) pelo caminho do surr, com prazo largo; depois
# roda a avaliação fixa com o prazo padrão do daemon (30 s).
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

# Ollama: descarrega tudo (VRAM limpa), aquece uma vez (a primeira carga de
# cada modelo compila kernels e lê o disco: custo único, medido em 36-44 s)
# e descarrega de novo, para a chamada fria medir só carregar + prompt.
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
  echo "### $label  ($model @ $upstream, injeta $inject)"
  echo "### fria:"
  $PROBE --provider "$provider" --base "$base" --model "$model" --prompt ditado --timeout 600 \
    --text "eu tentei mais não consegui abrir o arquivo, aí eu mandei pro João"
  [ "$provider" = ollama ] && OLLAMA_HOST=${upstream#http://} ollama ps | sed 's/^/### ps: /'
  nvidia-smi --query-gpu=memory.used,temperature.gpu --format=csv,noheader | sed 's/^/### gpu: /'
} > "$OUT/$label.cold.txt" 2>&1

for i in $(seq 1 "$reps"); do
  $PROBE --provider "$provider" --base "$base" --model "$model" --eval "$evalf" --mostrar --esfriar --timeout "${TIMEOUT:-30}" ${MAX:+--max $MAX} \
    > "$OUT/$label.r$i.txt" 2>&1
done
echo "$label pronto"
