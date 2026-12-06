#!/bin/bash
# A cloud model through surr's own path, to compare with the local ones.
#
#   read -rs SURR_BANCADA_CHAVE; export SURR_BANCADA_CHAVE   # paste the key without echo or shell history
#   cloud.sh <label> <provider> <model> [rounds] [post-rounds]
#
# Example (2026-12-02): cloud.sh nuvem-haiku-5-5 anthropic claude-haiku-5-5 3 2
#
# Runs the 53 cases of tools/eval/dictation.json `rounds` times (default 3),
# the 26 of post-processing.json `post-rounds` times (default 2) and the long
# dictation (long-dictation.txt, ~5 min of speech), with the daemon's 30 s
# deadline. With MAX=<n>, only the first n cases of each set.
#
# The probe reads the key from surr's SecretStore. Without a session bus,
# KWallet does not open and the SecretStore uses the secrets.json of a
# temporary XDG_DATA_HOME: this script creates the file with mode 0600 and
# deletes it at the end. The key never goes into the probe's arguments or
# the repository.
set -u
B=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$B/../.." && pwd)
P=$REPO/build-dev/bin/surr-probe-llm
label=$1 provider=$2 model=$3 reps=${4:-3} reps_post=${5:-2}
: "${SURR_BANCADA_CHAVE:?set SURR_BANCADA_CHAVE to the provider key}"
[ -x "$P" ] || { echo "build first: cmake --build build-dev ($P)"; exit 1; }

T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
mkdir -p "$T/data/surr" "$T/config"
python3 -I - "$T/data/surr/secrets.json" "$provider" <<'PY'
import json, os, sys
path, provider = sys.argv[1], sys.argv[2]
fd = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
os.write(fd, json.dumps({f"llm.{provider}.apiKey": os.environ["SURR_BANCADA_CHAVE"]}).encode())
os.close(fd)
PY

probe() {
  XDG_DATA_HOME="$T/data" XDG_CONFIG_HOME="$T/config" DBUS_SESSION_BUS_ADDRESS="unix:path=/nonexistent" \
    "$P" --provider "$provider" --model "$model" "$@"
}

cd "$REPO" || exit 1
mkdir -p "$B/out"
for i in $(seq 1 "$reps"); do
  probe --eval tools/eval/dictation.json --mostrar --timeout 30 ${MAX:+--max $MAX} > "$B/out/$label.r$i.txt" 2>&1
  echo "dictation r$i: $(grep '^casos:' "$B/out/$label.r$i.txt")"
done
for i in $(seq 1 "$reps_post"); do
  probe --eval tools/eval/post-processing.json --mostrar --timeout 30 ${MAX:+--max $MAX} > "$B/out/pos-$label.r$i.txt" 2>&1
  echo "post r$i: $(grep '^casos:' "$B/out/pos-$label.r$i.txt")"
done
# Long dictation: a short request first, as in daily use, then the long one.
probe --prompt dictation --timeout 600 --text "teste de aquecimento" > /dev/null 2>&1
t0=$(date +%s.%N)
probe --prompt dictation --timeout 300 --text "$(cat "$B/long-dictation.txt")" > "$B/out/longo-$label.txt" 2>&1
echo "rc=$? $(echo "$(date +%s.%N) - $t0" | bc) s" >> "$B/out/longo-$label.txt"
echo "long: $(tail -1 "$B/out/longo-$label.txt")"
