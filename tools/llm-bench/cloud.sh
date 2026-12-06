#!/bin/bash
# Um modelo de nuvem pelo caminho do surr, para comparar com os locais.
#
#   read -rs SURR_BANCADA_CHAVE; export SURR_BANCADA_CHAVE   # cola a chave sem eco nem histórico
#   cloud.sh <rótulo> <provedor> <modelo> [rodadas] [rodadas-pos]
#
# Exemplo (2026-12-02): cloud.sh nuvem-haiku-5-5 anthropic claude-haiku-5-5 3 2
#
# Roda `rodadas` vezes os 53 casos de tools/eval/dictation.json (padrão 3),
# `rodadas-pos` vezes os 26 de post-processing.json (padrão 2) e o ditado
# longo (long-dictation.txt, ~5 min de fala), com o prazo de 30 s do daemon.
# Com MAX=<n>, só os n primeiros casos de cada conjunto.
#
# A sonda lê a chave do SecretStore do surr. Sem barramento de sessão, o
# KWallet não abre, e o SecretStore usa o secrets.json de um XDG_DATA_HOME
# temporário: este script cria o arquivo com permissão 0600 e o apaga no fim.
# A chave nunca vai aos argumentos da sonda nem ao repositório.
set -u
B=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$B/../.." && pwd)
P=$REPO/build-dev/bin/surr-probe-llm
label=$1 provider=$2 model=$3 reps=${4:-3} reps_pos=${5:-2}
: "${SURR_BANCADA_CHAVE:?defina SURR_BANCADA_CHAVE com a chave do provedor}"
[ -x "$P" ] || { echo "compile antes: cmake --build build-dev ($P)"; exit 1; }

T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
mkdir -p "$T/data/surr" "$T/config"
python3 -I - "$T/data/surr/secrets.json" "$provider" <<'PY'
import json, os, sys
caminho, provedor = sys.argv[1], sys.argv[2]
fd = os.open(caminho, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
os.write(fd, json.dumps({f"llm.{provedor}.apiKey": os.environ["SURR_BANCADA_CHAVE"]}).encode())
os.close(fd)
PY

sonda() {
  XDG_DATA_HOME="$T/data" XDG_CONFIG_HOME="$T/config" DBUS_SESSION_BUS_ADDRESS="unix:path=/nonexistent" \
    "$P" --provider "$provider" --model "$model" "$@"
}

cd "$REPO" || exit 1
mkdir -p "$B/out"
for i in $(seq 1 "$reps"); do
  sonda --eval tools/eval/dictation.json --mostrar --timeout 30 ${MAX:+--max $MAX} > "$B/out/$label.r$i.txt" 2>&1
  echo "ditado r$i: $(grep '^casos:' "$B/out/$label.r$i.txt")"
done
for i in $(seq 1 "$reps_pos"); do
  sonda --eval tools/eval/post-processing.json --mostrar --timeout 30 ${MAX:+--max $MAX} > "$B/out/pos-$label.r$i.txt" 2>&1
  echo "pós r$i: $(grep '^casos:' "$B/out/pos-$label.r$i.txt")"
done
# Ditado longo: um pedido curto antes, como no uso diário, e depois o longo.
sonda --prompt ditado --timeout 600 --text "teste de aquecimento" > /dev/null 2>&1
t0=$(date +%s.%N)
sonda --prompt ditado --timeout 300 --text "$(cat "$B/long-dictation.txt")" > "$B/out/longo-$label.txt" 2>&1
echo "rc=$? $(echo "$(date +%s.%N) - $t0" | bc) s" >> "$B/out/longo-$label.txt"
echo "longo: $(tail -1 "$B/out/longo-$label.txt")"
