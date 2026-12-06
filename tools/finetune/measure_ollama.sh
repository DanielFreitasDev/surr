#!/bin/bash
# Measures an Ollama model through surr's path (surr-probe-llm's ollama
# profile, the same request as the daemon), one request at a time.
#
#   measure_ollama.sh <model> <label> <set.json>...
#
# Output: tools/finetune/out/<label>-<set>.txt and each set's "cases:" line.
# Ollama decides CPU or GPU from the Modelfile (num_gpu 0 = CPU). After the
# measurement, the peak RAM of the Ollama process that served the model cannot
# be separated from the server's; for RAM, use measure_gguf.sh.
# PROBE_TIMEOUT: the probe's per-request timeout in seconds (default 120).
set -u
B=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$B/../.." && pwd)
P=$REPO/build-dev/bin/surr-probe-llm
model=$1 label=$2
shift 2
mkdir -p "$B/out"
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
for eval_set in "$@"; do
  name=$(basename "$eval_set" .json)
  XDG_DATA_HOME="$T/data" XDG_CONFIG_HOME="$T/config" DBUS_SESSION_BUS_ADDRESS="unix:path=/nonexistent" \
    "$P" --provider ollama --model "$model" --eval "$eval_set" --show --timeout "${PROBE_TIMEOUT:-120}" \
    > "$B/out/$label-$name.txt" 2>&1
  echo "$label $name: $(grep -E '^(cases|casos):' "$B/out/$label-$name.txt")"
done
