#!/bin/bash
# Runs surr-probe-llm against a cloud provider over evaluation sets, with the
# key read from a file outside the repository (default:
# $XDG_RUNTIME_DIR/surr-finetune/key, tmpfs, 0600). Like the bench's cloud.sh:
# secrets.json in a temporary XDG, deleted at the end; the key never goes in
# the probe's arguments.
#
#   cloud_eval.sh <label> <provider> <model> <set.json>...
set -u
B=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$B/../.." && pwd)
P=$REPO/build-dev/bin/surr-probe-llm
label=$1 provider=$2 model=$3; shift 3
KEY_FILE=${SURR_KEY_FILE:-$XDG_RUNTIME_DIR/surr-finetune/key}
[ -r "$KEY_FILE" ] || { echo "no key in $KEY_FILE"; exit 1; }
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
mkdir -p "$T/data/surr" "$T/config"
python3 -I - "$T/data/surr/secrets.json" "$provider" "$KEY_FILE" <<'PY'
import json, os, sys
path, provider, key_file = sys.argv[1:4]
fd = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
os.write(fd, json.dumps({f"llm.{provider}.apiKey": open(key_file).read().strip()}).encode())
os.close(fd)
PY
mkdir -p "$B/out"
for eval_set in "$@"; do
  name=$(basename "$eval_set" .json)
  XDG_DATA_HOME="$T/data" XDG_CONFIG_HOME="$T/config" DBUS_SESSION_BUS_ADDRESS="unix:path=/nonexistent" \
    "$P" --provider "$provider" --model "$model" --eval "$eval_set" --show --timeout 30 > "$B/out/$label-$name.txt" 2>&1
  echo "$name: $(grep -E '^(cases|casos):' "$B/out/$label-$name.txt")"
done
