#!/bin/bash
# Final measurement of a fine-tune GGUF with the bench's method
# (tools/llm-bench, ENVIRONMENT-FINDINGS §19): Ollama 0.40.19 on the GPU (the
# service) and on a second CPU-only Ollama (port 11435, ollama-cpu.sh); 2 rounds
# of the 53 cases and 1 of the 26 with run.sh, the same injected "t0" as the
# campaign, long dictation, cold load on the CPU, video memory and RAM. The
# labels follow the bench's, with the model "surr-ditado-e2b"; the outputs go
# to tools/llm-bench/out/.
#
#   final.sh <model-Q4_0-qat.gguf> [Ollama name, default surr-ditado:e2b]
#
# run.sh unloads every model from the service (the cold call measures only
# load + prompt); at the end, gemma4:12b-it-qat goes back to the card, as Daniel
# uses it.
set -u
B=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$B/../.." && pwd)
BL=$REPO/tools/llm-bench
E=$REPO/tools/eval
# The GGUF path is resolved before `cd "$REPO"`: a relative one stopped
# existing, the creation in Ollama failed and the rest measured a nonexistent
# model (every request came back "model not found"; it happened on 2026-12-02).
gguf=$(realpath -e "$1") || exit 1
name=${2:-surr-ditado:e2b}
rot=surr-ditado-e2b
T0='{"reasoning_effort":"none","temperature":0,"presence_penalty":0}'
G=http://127.0.0.1:11434 C=http://127.0.0.1:11435
used() { nvidia-smi --query-gpu=memory.used --format=csv,noheader,nounits; }
unload() {
  for m in $(curl -s --noproxy '*' "$1/api/ps" | python3 -I -c 'import json,sys; print(" ".join(x["name"] for x in json.load(sys.stdin)["models"]))'); do
    curl -s --noproxy '*' "$1/api/generate" -d "{\"model\":\"$m\",\"keep_alive\":0}" > /dev/null
  done
  sleep 3
}
cd "$REPO"
echo "== $(date +%T) importing $gguf as $name"
if ! output=$("$B/ollama_create.sh" "$gguf" "$name" 2>&1); then
  printf '%s\n' "$output" | tail -5
  echo "failed to create $name in Ollama; nothing was measured"
  exit 1
fi
printf '%s\n' "$output" | tail -1

# The label prefixes below (pos-, longo-, frio-) are tools/llm-bench's file-name
# conventions (data), kept as they are.
echo "== $(date +%T) GPU (service)"
"$BL/run.sh" gpu-o40-t0-$rot ollama $G "$name" "$T0" "$E/dictation.json" 2
"$BL/run.sh" pos-gpu-o40-t0-$rot ollama $G "$name" "$T0" "$E/post-processing.json" 1
"$BL/long.sh" longo-ctx8192-$rot $G "$name" '{}'
"$B/measure_ollama.sh" "$name" $rot-gpu "$E/dictation-dev.json" "$E/dictation-test.json"
unload $G
base=$(used)
curl -s --noproxy '*' $G/api/generate -d "{\"model\":\"$name\",\"prompt\":\"oi\",\"stream\":false,\"options\":{\"num_predict\":1}}" > /dev/null
echo "video memory: base $base MiB, with the model $(used) MiB (+$(( $(used) - base )) MiB)"
ollama ps | tail -n +2
unload $G

echo "== $(date +%T) CPU (second Ollama, port 11435)"
"$BL/ollama-cpu.sh" > /dev/null || exit 1
sp=$(cat "$BL/out/ollama-cpu.pid")
"$BL/run.sh" cpu-o40-t0-$rot ollama $C "$name" "$T0" "$E/dictation.json" 2
"$BL/run.sh" pos-cpu-o40-t0-$rot ollama $C "$name" "$T0" "$E/post-processing.json" 1
"$BL/long.sh" longo-cpu-$rot $C "$name" '{}'
for k in $(pgrep -P "$sp"); do
  r=$(awk '/^VmRSS/{print $2}' /proc/$k/status 2>/dev/null)
  a=$(awk '/^RssAnon/{print $2}' /proc/$k/status 2>/dev/null)
  f=$(awk '/^RssFile/{print $2}' /proc/$k/status 2>/dev/null)
  [ -n "$r" ] && echo "RAM on the CPU: process $(cat /proc/$k/comm) RSS $((r/1024)) MiB (anonymous $((a/1024)), file $((f/1024)))"
done
OLLAMA_HOST=127.0.0.1:11435 ollama ps | tail -n +2
"$BL/cold-cpu.sh" frio-cpu-$rot "$name"
kill "$sp"

echo "== $(date +%T) putting gemma4:12b-it-qat back on the card"
curl -s --noproxy '*' $G/api/generate -d '{"model":"gemma4:12b-it-qat","keep_alive":-1}' > /dev/null
ollama ps | tail -n +2
echo "== $(date +%T) done"
