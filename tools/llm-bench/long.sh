#!/bin/bash
# Ditado longo (824 palavras, ~5 min de fala) pelo caminho do surr, com o modelo já quente.
#   long.sh <rótulo> <servidor sem /v1> <modelo> <json-injetado> [provedor]
set -u
B=$(cd "$(dirname "$0")" && pwd)
PROBE=$(cd "$B/../.." && pwd)/build-dev/bin/surr-probe-llm
label=$1 upstream=$2 model=$3 inject=$4 provider=${5:-ollama}
port=$(( 19000 + RANDOM % 1000 ))
rm -f "$B/out/$label.jsonl"
python3 -I "$B/proxy.py" --listen $port --upstream "$upstream" --inject "$inject" --log "$B/out/$label.jsonl" &
pp=$!; trap 'kill $pp 2>/dev/null' EXIT; sleep 0.7
base="http://127.0.0.1:$port/v1"
# aquece: carrega o modelo e põe o prompt de sistema no cache, como no uso diário
$PROBE --provider "$provider" --base "$base" --model "$model" --prompt ditado --timeout 600 --text "teste de aquecimento" > /dev/null 2>&1
since=$(date '+%Y-%m-%d %H:%M:%S')
t0=$(date +%s.%N)
$PROBE --provider "$provider" --base "$base" --model "$model" --prompt ditado --timeout 300 \
  --text "$(cat "$B/long-dictation.txt")" > "$B/out/$label.txt" 2>&1
echo "rc=$? $(echo "$(date +%s.%N) - $t0" | bc) s" >> "$B/out/$label.txt"
echo "== $label"
python3 -I - "$B/out/$label.jsonl" <<'PY'
import json, sys
# O prompt troca "cinco da tarde" por "17h"; a despedida do fim passa intacta.
lines = [json.loads(l) for l in open(sys.argv[1])]
e = lines[-1]
c = e.get("content") or ""
print(f"  {e['ms']} ms fim={e.get('finish')} entrada={e.get('prompt_tokens')} saída={e.get('completion_tokens')} "
      f"palavras: 824 -> {len(c.split())}  chega_ao_fim={'bom trabalho pra todo mundo' in c[-300:].lower()}  {e.get('error','')[:160]}")
PY
tail -1 "$B/out/$label.txt" | sed 's/^/  sonda: /'
[ "$provider" = ollama ] && [ "$upstream" = http://127.0.0.1:11434 ] && \
  journalctl -u ollama --since "$since" --no-pager -o cat | grep -i -E "truncat|context|shift|exceed|limit" | head -5 | cut -c1-220 | sed 's/^/  log: /'
true
