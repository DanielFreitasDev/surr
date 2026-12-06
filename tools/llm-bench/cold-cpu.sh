#!/bin/bash
# Uso real na CPU: o modelo saiu da memória (5 min parado), e o surr tem 30 s de prazo.
#   cold-cpu.sh <rótulo> <modelo>   (Ollama da CPU na porta 11435 já de pé)
B=$(cd "$(dirname "$0")" && pwd)
PROBE=$(cd "$B/../.." && pwd)/build-dev/bin/surr-probe-llm
U=http://127.0.0.1:11435
label=$1 model=$2
curl -s --noproxy '*' $U/api/generate -d "{\"model\":\"$model\",\"keep_alive\":0}" > /dev/null; sleep 3
{
  echo "### $label ($model), prazo de 30 s como no daemon"
  for i in 1 2 3 4; do
    t0=$(date +%s.%N)
    out=$($PROBE --provider ollama --base $U/v1 --model "$model" --prompt ditado --timeout 30 \
      --text "eu acho que a reunião foi boa mas ainda falta definir o prazo do projeto" 2>&1 | grep -E "^ok|^saída")
    printf "ditado %d: %.1f s  %s\n" $i "$(echo "$(date +%s.%N) - $t0" | bc | tr . ,)" "$(echo $out | tr '\n' ' ')"
    sleep 2
  done
  OLLAMA_HOST=127.0.0.1:11435 ollama ps | tail -1 | sed 's/^/ps: /'
} > "$B/out/$label.txt" 2>&1
cat "$B/out/$label.txt"
