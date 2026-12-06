#!/bin/bash
# Long dictation (824 words, ~5 min of speech; tools/llm-bench/long-dictation.txt)
# through a GGUF, by surr's path, with the model already warm: the same test as
# the bench's long.sh, which asks for the whole answer up to the closing
# sign-off.
#
#   long_gguf.sh <cpu|cuda> <file.gguf> <label>
#
# LORA, PORT and THREADS as in measure_gguf.sh; SERVER_ARGS, extra llama-server
# options. Output: out/<label>-long.txt.
set -u
B=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$B/../.." && pwd)
P=$REPO/build-dev/bin/surr-probe-llm
L=${LLAMACPP:-${SURR_FINETUNE_HOME:-$HOME/.local/share/surr-finetune}/llamacpp}
kind=$1 gguf=$2 label=$3
port=${PORT:-18611}
dir=$(ls -d "$L/$kind"/llama-b* | grep -v '\.tar' | head -1)
export LD_LIBRARY_PATH="$dir"
[ "$kind" = cpu ] && ngl=0 || ngl=99
extra=()
[ -n "${LORA:-}" ] && extra=(--lora "$LORA")
# SERVER_ARGS: extra llama-server options, space-separated (for example,
# n-gram speculative decoding: "--spec-type ngram-simple").
[ -n "${SERVER_ARGS:-}" ] && read -r -a more <<< "$SERVER_ARGS" && extra+=("${more[@]}")
T=$(mktemp -d)
"$dir/llama-server" -m "$gguf" "${extra[@]}" --port "$port" --host 127.0.0.1 -ngl "$ngl" -c 8192 -np 1 --jinja \
  --no-webui -t "${THREADS:-6}" > "$T/llama.log" 2>&1 &
pid=$!
trap 'kill $pid 2>/dev/null; wait $pid 2>/dev/null; rm -rf "$T"' EXIT
for _ in $(seq 1 600); do
  curl -s --noproxy '*' "http://127.0.0.1:$port/health" | grep -q '"ok"' && break
  kill -0 $pid 2>/dev/null || { echo "llama-server died:"; tail -20 "$T/llama.log"; exit 1; }
  sleep 0.5
done
probe() {
  XDG_DATA_HOME="$T/data" XDG_CONFIG_HOME="$T/config" DBUS_SESSION_BUS_ADDRESS="unix:path=/nonexistent" \
    "$P" --provider llamacpp --base "http://127.0.0.1:$port/v1" --model local --prompt dictation "$@"
}
# Warm up: puts the system prompt in the cache, as in daily use.
probe --timeout 600 --text "teste de aquecimento" > /dev/null 2>&1
t0=$(date +%s.%N)
probe --timeout 300 --text "$(cat "$REPO/tools/llm-bench/long-dictation.txt")" > "$B/out/$label-long.txt" 2>&1
s=$(echo "$(date +%s.%N) - $t0" | bc)
python3 -I - "$B/out/$label-long.txt" "$s" <<'PY'
import sys
text = open(sys.argv[1], encoding="utf-8").read()
body = "\n".join(l for l in text.splitlines() if not l.startswith("surr."))
# The long dictation ends with this sign-off (Portuguese data).
reached_end = "bom trabalho pra todo mundo" in body[-400:].lower()
print(f"{float(sys.argv[2]):.1f} s; words: 824 -> {len(body.split())}; reaches the end: {reached_end}; "
      f"failed: {'[failed:' in text or '[falhou:' in text}")  # the marker surr-probe-llm prints on a failure (old Portuguese form too)
PY
