#!/bin/bash
# Ollama 0.33.2 (a cópia de antes da atualização), na GPU, porta 11436, mesmos modelos.
B=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$B/ollama-velho-home"
HOME="$B/ollama-velho-home" OLLAMA_HOST=127.0.0.1:11436 OLLAMA_MODELS=/usr/share/ollama/.ollama/models \
OLLAMA_NOPRUNE=1 OLLAMA_KEEP_ALIVE=5m /opt/ollama-0.33.2/bin/ollama serve > "$B/out/ollama-velho.log" 2>&1 &
echo $! > "$B/out/ollama-velho.pid"
for _ in $(seq 1 60); do
  curl -s --noproxy '*' http://127.0.0.1:11436/api/version && exit 0
  sleep 0.5
done
echo "não subiu"; tail -20 "$B/out/ollama-velho.log"; exit 1
