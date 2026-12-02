#!/bin/bash
# Roda o surr-probe-llm num provedor de nuvem sobre conjuntos de avaliação,
# com a chave lida de um arquivo fora do repositório (padrão:
# $XDG_RUNTIME_DIR/surr-ajuste/chave, tmpfs, 0600). Como o nuvem.sh da
# bancada: secrets.json num XDG temporário, apagado no fim; a chave nunca vai
# aos argumentos da sonda.
#
#   nuvem_eval.sh <rótulo> <provedor> <modelo> <conjunto.json>...
set -u
B=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$B/../.." && pwd)
P=$REPO/build-dev/bin/surr-probe-llm
label=$1 provider=$2 model=$3; shift 3
CHAVE=${SURR_CHAVE_ARQUIVO:-$XDG_RUNTIME_DIR/surr-ajuste/chave}
[ -r "$CHAVE" ] || { echo "sem chave em $CHAVE"; exit 1; }
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
mkdir -p "$T/data/surr" "$T/config"
python3 -I - "$T/data/surr/secrets.json" "$provider" "$CHAVE" <<'PY'
import json, os, sys
caminho, provedor, chave = sys.argv[1:4]
fd = os.open(caminho, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
os.write(fd, json.dumps({f"llm.{provedor}.apiKey": open(chave).read().strip()}).encode())
os.close(fd)
PY
mkdir -p "$B/out"
for conj in "$@"; do
  nome=$(basename "$conj" .json)
  XDG_DATA_HOME="$T/data" XDG_CONFIG_HOME="$T/config" DBUS_SESSION_BUS_ADDRESS="unix:path=/nonexistent" \
    "$P" --provider "$provider" --model "$model" --eval "$conj" --mostrar --timeout 30 > "$B/out/$label-$nome.txt" 2>&1
  echo "$nome: $(grep '^casos:' "$B/out/$label-$nome.txt")"
done
