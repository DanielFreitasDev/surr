#!/bin/bash
# Another Ollama 0.40.19 on the GPU, port 11437, with a chosen context (default 8192).
B=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$B/ollama-ctx-home"
HOME="$B/ollama-ctx-home" OLLAMA_HOST=127.0.0.1:11437 OLLAMA_MODELS=/usr/share/ollama/.ollama/models \
OLLAMA_NOPRUNE=1 OLLAMA_CONTEXT_LENGTH=${CTX:-8192} /usr/local/bin/ollama serve > "$B/out/ollama-ctx.log" 2>&1 &
echo $! > "$B/out/ollama-ctx.pid"
for _ in $(seq 1 60); do
  curl -s --noproxy '*' http://127.0.0.1:11437/api/version && exit 0
  sleep 0.5
done
echo "did not start"; tail -20 "$B/out/ollama-ctx.log"; exit 1
