#!/bin/bash
# Mede um GGUF pelo caminho do surr: sobe um llama-server (b12923) com ele e
# roda o surr-probe-llm (perfil llamacpp, o mesmo pedido do daemon) nos
# conjuntos de avaliação. Um pedido por vez, como o surr faz.
#
#   mede_gguf.sh <cpu|cuda> <arquivo.gguf> <rótulo> <conjunto.json>...
#
# Saída: tools/ajuste-fino/out/<rótulo>-<conjunto>.txt, mais a linha "casos:"
# de cada conjunto no terminal. Variáveis: LLAMACPP (pasta com
# <cpu|cuda>/llama-b*/), PORTA (padrão 18611), THREADS (padrão 6, os núcleos
# físicos do Ryzen 5 4600G; ACHADOS §20) e LORA (um adaptador GGUF aplicado em
# tempo de execução sobre o modelo, sem mesclar).
set -u
B=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$B/../.." && pwd)
P=$REPO/build-dev/bin/surr-probe-llm
L=${LLAMACPP:-$HOME/.local/share/surr-ajuste-fino/llamacpp}
kind=$1 gguf=$2 label=$3; shift 3
port=${PORTA:-18611}
dir=$(ls -d "$L/$kind"/llama-b* | head -1)
export LD_LIBRARY_PATH="$dir:$(ls -d "$L"/cuda/cudart-* 2>/dev/null | head -1)"
[ "$kind" = cpu ] && ngl=0 || ngl=99
mkdir -p "$B/out"
log="$B/out/llama-$label.log"
T=$(mktemp -d)
# -c 8192: cabe um ditado de 5 min (3157 tokens medidos) com folga;
# --jinja: o modelo de chat do próprio GGUF, como o Ollama 0.40 faz.
extra=()
[ -n "${LORA:-}" ] && extra=(--lora "$LORA")
"$dir/llama-server" -m "$gguf" "${extra[@]}" --port "$port" --host 127.0.0.1 -ngl "$ngl" -c 8192 -np 1 --jinja \
  --no-webui -t "${THREADS:-6}" > "$log" 2>&1 &
pid=$!
trap 'kill $pid 2>/dev/null; wait $pid 2>/dev/null; rm -rf "$T"' EXIT
for _ in $(seq 1 600); do
  curl -s --noproxy '*' "http://127.0.0.1:$port/health" | grep -q '"ok"' && break
  kill -0 $pid 2>/dev/null || { echo "llama-server morreu:"; tail -20 "$log"; exit 1; }
  sleep 0.5
done
for conj in "$@"; do
  nome=$(basename "$conj" .json)
  XDG_DATA_HOME="$T/data" XDG_CONFIG_HOME="$T/config" DBUS_SESSION_BUS_ADDRESS="unix:path=/nonexistent" \
    "$P" --provider llamacpp --base "http://127.0.0.1:$port/v1" --model local --eval "$conj" --mostrar \
    --timeout 120 > "$B/out/$label-$nome.txt" 2>&1
  echo "$label $nome: $(grep '^casos:' "$B/out/$label-$nome.txt")"
done
# Pico de memória residente do llama-server (inclui as páginas do modelo
# mapeado que foram lidas): a RAM que o modelo ocupa de verdade.
echo "$label pico de RAM: $(awk '/VmHWM/ {printf "%.0f MiB", $2/1024}' /proc/$pid/status)"
