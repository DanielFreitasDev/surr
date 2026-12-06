#!/bin/bash
# Long dictation (824 words, ~5 min of speech) through surr's path, with the model already warm.
#   long.sh <label> <server without /v1> <model> <injected-json> [provider]
set -u
B=$(cd "$(dirname "$0")" && pwd)
PROBE=$(cd "$B/../.." && pwd)/build-dev/bin/surr-probe-llm
label=$1 upstream=$2 model=$3 inject=$4 provider=${5:-ollama}
port=$(( 19000 + RANDOM % 1000 ))
rm -f "$B/out/$label.jsonl"
python3 -I "$B/proxy.py" --listen $port --upstream "$upstream" --inject "$inject" --log "$B/out/$label.jsonl" &
pp=$!; trap 'kill $pp 2>/dev/null' EXIT; sleep 0.7
base="http://127.0.0.1:$port/v1"
# warm up: load the model and put the system prompt in the cache, as in daily use
$PROBE --provider "$provider" --base "$base" --model "$model" --prompt dictation --timeout 600 --text "teste de aquecimento" > /dev/null 2>&1
since=$(date '+%Y-%m-%d %H:%M:%S')
t0=$(date +%s.%N)
$PROBE --provider "$provider" --base "$base" --model "$model" --prompt dictation --timeout 300 \
  --text "$(cat "$B/long-dictation.txt")" > "$B/out/$label.txt" 2>&1
echo "rc=$? $(echo "$(date +%s.%N) - $t0" | bc) s" >> "$B/out/$label.txt"
echo "== $label"
python3 -I - "$B/out/$label.jsonl" <<'PY'
import json, sys
# The prompt turns "cinco da tarde" into "17h"; the closing farewell passes through intact.
lines = [json.loads(l) for l in open(sys.argv[1])]
e = lines[-1]
c = e.get("content") or ""
print(f"  {e['ms']} ms finish={e.get('finish')} input={e.get('prompt_tokens')} output={e.get('completion_tokens')} "
      f"words: 824 -> {len(c.split())}  reaches_end={'bom trabalho pra todo mundo' in c[-300:].lower()}  {e.get('error','')[:160]}")
PY
tail -1 "$B/out/$label.txt" | sed 's/^/  probe: /'
[ "$provider" = ollama ] && [ "$upstream" = http://127.0.0.1:11434 ] && \
  journalctl -u ollama --since "$since" --no-pager -o cat | grep -i -E "truncat|context|shift|exceed|limit" | head -5 | cut -c1-220 | sed 's/^/  log: /'
true
