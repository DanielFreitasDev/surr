#!/bin/bash
# Ollama 0.12.3 (the last one before "none" turned reasoning off), port 11438,
# with its own models folder holding only qwen3:4b (links to the blobs).
B=$(cd "$(dirname "$0")" && pwd)
X=${OLLAMA_0123:?"folder of the extracted Ollama 0.12.3 (ollama-linux-amd64.tgz from release v0.12.3, with bin/ollama)"}
M=$B/ollama-0123-models; H=$B/ollama-0123-home
rm -rf "$M"; mkdir -p "$M/manifests/registry.ollama.ai/library/qwen3" "$M/blobs" "$H"
SRC=/usr/share/ollama/.ollama/models
cp "$SRC/manifests/registry.ollama.ai/library/qwen3/4b" "$M/manifests/registry.ollama.ai/library/qwen3/4b"
for dg in $(python3 -I -c 'import json,sys; m=json.load(open(sys.argv[1])); print(" ".join([m["config"]["digest"]]+[l["digest"] for l in m["layers"]]))' "$M/manifests/registry.ollama.ai/library/qwen3/4b"); do
  f=${dg/:/-}; ln -s "$SRC/blobs/$f" "$M/blobs/$f"
done
HOME="$H" OLLAMA_HOST=127.0.0.1:11438 OLLAMA_MODELS="$M" OLLAMA_NOPRUNE=1 OLLAMA_KEEP_ALIVE=10m \
  "$X/bin/ollama" serve > "$B/out/ollama-0123.log" 2>&1 &
echo $! > "$B/out/ollama-0123.pid"
for _ in $(seq 1 60); do curl -s --noproxy '*' http://127.0.0.1:11438/api/version && exit 0; sleep 0.5; done
echo "did not start"; tail -20 "$B/out/ollama-0123.log"; exit 1
