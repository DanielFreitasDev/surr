#!/bin/bash
# Segundo Ollama (0.40.19), só CPU, porta 11435, mesmos modelos do serviço.
# A GPU fica escondida (CUDA e Vulkan) e nada é apagado da pasta de modelos.
B=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$B/ollama-cpu-home"
HOME="$B/ollama-cpu-home" OLLAMA_HOST=127.0.0.1:11435 OLLAMA_MODELS=/usr/share/ollama/.ollama/models \
OLLAMA_NOPRUNE=1 CUDA_VISIBLE_DEVICES=-1 GGML_VK_VISIBLE_DEVICES=-1 OLLAMA_VULKAN=0 OLLAMA_KEEP_ALIVE=30m \
  /usr/local/bin/ollama serve > "$B/out/ollama-cpu.log" 2>&1 &
echo $! > "$B/out/ollama-cpu.pid"
for _ in $(seq 1 60); do
  curl -s --noproxy '*' http://127.0.0.1:11435/api/version && exit 0
  sleep 0.5
done
echo "não subiu"; tail -20 "$B/out/ollama-cpu.log"; exit 1
