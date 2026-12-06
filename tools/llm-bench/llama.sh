#!/bin/bash
# Sobe um llama-server (b12909) com o mesmo GGUF que o Ollama usa.
#
#   llama.sh <cuda|vulkan|cpu> <modelo-do-ollama> <porta> [args extras do llama-server]
#
# Espera o /health responder e imprime o tempo de partida. O processo fica
# em segundo plano; o PID vai para out/llama-<porta>.pid. Os binários ficam em
# $LLAMACPP/<cuda|vulkan|cpu>/llama-b*/ (e o cudart-* da release em cuda/).
set -u
BENCH=$(cd "$(dirname "$0")" && pwd)
L=$(cd "${LLAMACPP:-$BENCH/llamacpp}" && pwd)  # binários do llama.cpp (download_llamacpp.py)
kind=$1 model=$2 port=$3; shift 3
gguf=$(python3 -I "$BENCH/blob.py" "$model" model)
dir=$(ls -d "$L/$kind"/llama-b*)
export LD_LIBRARY_PATH="$dir:$(ls -d "$L"/cuda/cudart-* 2>/dev/null | head -1)"
case $kind in
  cpu) ngl=0 ;;
  *) ngl=99 ;;
esac
log="$BENCH/out/llama-$port.log"
t0=$(date +%s.%N)
# -np 1: um pedido por vez, como o surr faz; -c 8192: cabe um ditado de 5 min
# (medido: 3157 tokens de entrada) com folga; --jinja usa o modelo de chat
# do próprio GGUF, como o Ollama 0.40 faz ("gguf_chat_template").
"$dir/llama-server" -m "$gguf" --port "$port" --host 127.0.0.1 -ngl "$ngl" -c 8192 -np 1 --jinja \
  --no-webui -t 6 "$@" > "$log" 2>&1 &
echo $! > "$BENCH/out/llama-$port.pid"
for _ in $(seq 1 600); do
  if curl -s --noproxy '*' "http://127.0.0.1:$port/health" | grep -q '"ok"'; then
    printf "llama-server %s %s pronto em %.1f s\n" "$kind" "$model" "$(echo "$(date +%s.%N) - $t0" | bc)"
    exit 0
  fi
  if ! kill -0 "$(cat "$BENCH/out/llama-$port.pid")" 2>/dev/null; then
    echo "llama-server morreu:"; tail -20 "$log"; exit 1
  fi
  sleep 0.5
done
echo "llama-server não respondeu em 300 s"; exit 1
