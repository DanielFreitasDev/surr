#!/bin/bash
# Starts a llama-server (b12909) with the same GGUF that Ollama uses.
#
#   llama.sh <cuda|vulkan|cpu> <ollama-model> <port> [extra llama-server args]
#
# Waits for /health to answer and prints the startup time. The process stays
# in the background; the PID goes to out/llama-<port>.pid. The binaries live in
# $LLAMACPP/<cuda|vulkan|cpu>/llama-b*/ (and the release's cudart-* in cuda/).
set -u
BENCH=$(cd "$(dirname "$0")" && pwd)
L=$(cd "${LLAMACPP:-$BENCH/llamacpp}" && pwd)  # llama.cpp binaries (download_llamacpp.py)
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
# -np 1: one request at a time, as surr does; -c 8192: a 5 min dictation fits
# (measured: 3157 input tokens) with room to spare; --jinja uses the chat
# template of the GGUF itself, as Ollama 0.40 does ("gguf_chat_template").
"$dir/llama-server" -m "$gguf" --port "$port" --host 127.0.0.1 -ngl "$ngl" -c 8192 -np 1 --jinja \
  --no-webui -t 6 "$@" > "$log" 2>&1 &
echo $! > "$BENCH/out/llama-$port.pid"
for _ in $(seq 1 600); do
  if curl -s --noproxy '*' "http://127.0.0.1:$port/health" | grep -q '"ok"'; then
    printf "llama-server %s %s ready in %.1f s\n" "$kind" "$model" "$(echo "$(date +%s.%N) - $t0" | bc)"
    exit 0
  fi
  if ! kill -0 "$(cat "$BENCH/out/llama-$port.pid")" 2>/dev/null; then
    echo "llama-server died:"; tail -20 "$log"; exit 1
  fi
  sleep 0.5
done
echo "llama-server did not answer within 300 s"; exit 1
