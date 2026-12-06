#!/bin/bash
# Ollama 0.33.2 (the copy from before the update), on the GPU, port 11436, same models.
B=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$B/ollama-old-home"
HOME="$B/ollama-old-home" OLLAMA_HOST=127.0.0.1:11436 OLLAMA_MODELS=/usr/share/ollama/.ollama/models \
OLLAMA_NOPRUNE=1 OLLAMA_KEEP_ALIVE=5m /opt/ollama-0.33.2/bin/ollama serve > "$B/out/ollama-old.log" 2>&1 &
echo $! > "$B/out/ollama-old.pid"
for _ in $(seq 1 60); do
  curl -s --noproxy '*' http://127.0.0.1:11436/api/version && exit 0
  sleep 0.5
done
echo "did not start"; tail -20 "$B/out/ollama-old.log"; exit 1
