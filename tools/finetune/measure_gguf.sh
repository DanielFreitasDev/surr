#!/bin/bash
# Measures a GGUF through surr's path: starts a llama-server (b12923) with it
# and runs surr-probe-llm (llamacpp profile, the same request as the daemon)
# over the evaluation sets. One request at a time, as surr does.
#
#   measure_gguf.sh <cpu|cuda> <file.gguf> <label> <set.json>...
#
# Output: tools/finetune/out/<label>-<set>.txt, plus each set's "cases:" line
# on the terminal. Variables: LLAMACPP (folder with <cpu|cuda>/llama-b*/),
# PORT (default 18611), THREADS (default 6, the physical cores of the
# Ryzen 5 4600G; ENVIRONMENT-FINDINGS §20) and LORA (a GGUF adapter applied at run time
# on top of the model, without merging).
set -u
B=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$B/../.." && pwd)
P=$REPO/build-dev/bin/surr-probe-llm
L=${LLAMACPP:-${SURR_FINETUNE_HOME:-$HOME/.local/share/surr-finetune}/llamacpp}
kind=$1 gguf=$2 label=$3; shift 3
port=${PORT:-18611}
dir=$(ls -d "$L/$kind"/llama-b* | head -1)
export LD_LIBRARY_PATH="$dir:$(ls -d "$L"/cuda/cudart-* 2>/dev/null | head -1)"
[ "$kind" = cpu ] && ngl=0 || ngl=99
mkdir -p "$B/out"
log="$B/out/llama-$label.log"
T=$(mktemp -d)
# -c 8192: fits a 5 min dictation (3157 tokens measured) with room to spare;
# --jinja: the GGUF's own chat template, as Ollama 0.40 does.
extra=()
[ -n "${LORA:-}" ] && extra=(--lora "$LORA")
"$dir/llama-server" -m "$gguf" "${extra[@]}" --port "$port" --host 127.0.0.1 -ngl "$ngl" -c 8192 -np 1 --jinja \
  --no-webui -t "${THREADS:-6}" > "$log" 2>&1 &
pid=$!
trap 'kill $pid 2>/dev/null; wait $pid 2>/dev/null; rm -rf "$T"' EXIT
for _ in $(seq 1 600); do
  curl -s --noproxy '*' "http://127.0.0.1:$port/health" | grep -q '"ok"' && break
  kill -0 $pid 2>/dev/null || { echo "llama-server died:"; tail -20 "$log"; exit 1; }
  sleep 0.5
done
for eval_set in "$@"; do
  name=$(basename "$eval_set" .json)
  XDG_DATA_HOME="$T/data" XDG_CONFIG_HOME="$T/config" DBUS_SESSION_BUS_ADDRESS="unix:path=/nonexistent" \
    "$P" --provider llamacpp --base "http://127.0.0.1:$port/v1" --model local --eval "$eval_set" --show \
    --timeout 120 > "$B/out/$label-$name.txt" 2>&1
  echo "$label $name: $(grep -E '^(cases|casos):' "$B/out/$label-$name.txt")"
done
# llama-server's peak resident memory (it includes the pages of the mapped
# model that were read): the RAM the model really takes.
echo "$label peak RAM: $(awk '/VmHWM/ {printf "%.0f MiB", $2/1024}' /proc/$pid/status)"
