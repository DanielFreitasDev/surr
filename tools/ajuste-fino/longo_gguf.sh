#!/bin/bash
# Ditado longo (824 palavras, ~5 min de fala; tools/bancada-llm/ditado-longo.txt)
# por um GGUF, pelo caminho do surr, com o modelo já quente: o mesmo teste do
# longo.sh da bancada, que pede a resposta inteira até a despedida do fim.
#
#   longo_gguf.sh <cpu|cuda> <arquivo.gguf> <rótulo>
#
# LORA, PORTA e THREADS como no mede_gguf.sh; SERVIDOR, opções a mais do
# llama-server. Saída: out/<rótulo>-longo.txt.
set -u
B=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$B/../.." && pwd)
P=$REPO/build-dev/bin/surr-probe-llm
L=${LLAMACPP:-$HOME/.local/share/surr-ajuste-fino/llamacpp}
kind=$1 gguf=$2 label=$3
port=${PORTA:-18611}
dir=$(ls -d "$L/$kind"/llama-b* | grep -v '\.tar' | head -1)
export LD_LIBRARY_PATH="$dir"
[ "$kind" = cpu ] && ngl=0 || ngl=99
extra=()
[ -n "${LORA:-}" ] && extra=(--lora "$LORA")
# SERVIDOR: opções a mais do llama-server, separadas por espaço (por exemplo,
# a decodificação especulativa por n-gramas: "--spec-type ngram-simple").
[ -n "${SERVIDOR:-}" ] && read -r -a mais <<< "$SERVIDOR" && extra+=("${mais[@]}")
T=$(mktemp -d)
"$dir/llama-server" -m "$gguf" "${extra[@]}" --port "$port" --host 127.0.0.1 -ngl "$ngl" -c 8192 -np 1 --jinja \
  --no-webui -t "${THREADS:-6}" > "$T/llama.log" 2>&1 &
pid=$!
trap 'kill $pid 2>/dev/null; wait $pid 2>/dev/null; rm -rf "$T"' EXIT
for _ in $(seq 1 600); do
  curl -s --noproxy '*' "http://127.0.0.1:$port/health" | grep -q '"ok"' && break
  kill -0 $pid 2>/dev/null || { echo "llama-server morreu:"; tail -20 "$T/llama.log"; exit 1; }
  sleep 0.5
done
sonda() {
  XDG_DATA_HOME="$T/data" XDG_CONFIG_HOME="$T/config" DBUS_SESSION_BUS_ADDRESS="unix:path=/nonexistent" \
    "$P" --provider llamacpp --base "http://127.0.0.1:$port/v1" --model local --prompt ditado "$@"
}
# Aquece: põe o prompt de sistema no cache, como no uso diário.
sonda --timeout 600 --text "teste de aquecimento" > /dev/null 2>&1
t0=$(date +%s.%N)
sonda --timeout 300 --text "$(cat "$REPO/tools/bancada-llm/ditado-longo.txt")" > "$B/out/$label-longo.txt" 2>&1
s=$(echo "$(date +%s.%N) - $t0" | bc)
python3 -I - "$B/out/$label-longo.txt" "$s" <<'PY'
import sys
texto = open(sys.argv[1], encoding="utf-8").read()
corpo = "\n".join(l for l in texto.splitlines() if not l.startswith("surr."))
fim = "bom trabalho pra todo mundo" in corpo[-400:].lower()
print(f"{float(sys.argv[2]):.1f} s; palavras: 824 -> {len(corpo.split())}; chega ao fim: {fim}; "
      f"falhou: {'falhou' in texto}")
PY
