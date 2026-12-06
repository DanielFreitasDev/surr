#!/bin/bash
# Mede um modelo do Ollama pelo caminho do surr (perfil ollama do
# surr-probe-llm, o mesmo pedido do daemon), um pedido por vez.
#
#   measure_ollama.sh <modelo> <rótulo> <conjunto.json>...
#
# Saída: tools/finetune/out/<rótulo>-<conjunto>.txt e a linha "casos:" de
# cada conjunto. O Ollama decide CPU ou GPU pelo Modelfile (num_gpu 0 = CPU).
# Depois da medição, o pico de RAM do processo do Ollama que serviu o modelo
# não é separável do servidor; para RAM, use o measure_gguf.sh.
set -u
B=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$B/../.." && pwd)
P=$REPO/build-dev/bin/surr-probe-llm
modelo=$1 label=$2
shift 2
mkdir -p "$B/out"
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
for conj in "$@"; do
  nome=$(basename "$conj" .json)
  XDG_DATA_HOME="$T/data" XDG_CONFIG_HOME="$T/config" DBUS_SESSION_BUS_ADDRESS="unix:path=/nonexistent" \
    "$P" --provider ollama --model "$modelo" --eval "$conj" --mostrar --timeout "${PRAZO:-120}" \
    > "$B/out/$label-$nome.txt" 2>&1
  echo "$label $nome: $(grep '^casos:' "$B/out/$label-$nome.txt")"
done
