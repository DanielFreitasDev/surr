#!/usr/bin/env bash
#
# post-model.sh — the "Download and install in Ollama" button end to end, with
# no screen and without touching the user's Ollama or surr (plan 0.6).
#
#   tools/e2e/post-model.sh [--bin <surr>] [--id <model>] [--porta <n>]
#                           [--pasta <dir>] [--eval] [--keep]
#
# What it does:
#   1. starts a temporary, empty Ollama: its own port, OLLAMA_MODELS in a new
#      folder, the video card hidden;
#   2. starts a surr test instance (`--instance`, no portal, no tray) with
#      XDG_CONFIG_HOME, XDG_DATA_HOME and XDG_CACHE_HOME isolated;
#   3. asks over D-Bus what the button asks (`installPostProcessModel`, with
#      the temporary Ollama's address) and waits for `done` or `failed`;
#   4. checks: the model exists in the temporary Ollama, with the file and the
#      recipe from the catalog (renderer, parser, parameters), and surr's cache
#      stayed empty. With --eval, measures the 53 Natural dictation cases on the
#      installed model (`surr-probe-llm`);
#   5. undoes everything through `trap` (with --keep, leaves the folder for
#      inspection).
#
# It really downloads the catalog file (3.3 GB, from the published address), and
# the folder needs twice that space: surr's cache and Ollama.
# (--porta and --pasta stay in Portuguese: they are the script's interface,
# quoted in AGENTS.md.)
set -u

BIN=build-dev/bin/surr
ID=surr-ditado-e2b
PORT=11500
FOLDER=""
EVAL=""
KEEP=""
while [ $# -gt 0 ]; do
    case "$1" in
        --bin) BIN=$2; shift ;;
        --id) ID=$2; shift ;;
        --porta) PORT=$2; shift ;;
        --pasta) FOLDER=$2; shift ;;
        --eval) EVAL=1 ;;
        --keep) KEEP=1 ;;
        *) echo "unknown option: $1"; exit 2 ;;
    esac
    shift
done
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
BIN=$(realpath "$BIN")
command -v ollama > /dev/null || { echo "ollama not found"; exit 2; }
command -v gdbus > /dev/null || { echo "gdbus not found"; exit 2; }

# The expected recipe, read from the source catalog.
read -r OLLAMA_NAME SHA RENDERER PARSER PARAMS < <(python3 -I - "$ROOT/src/core/catalog/models.json" "$ID" <<'EOF'
import json, sys
d = json.load(open(sys.argv[1], encoding="utf-8"))
m = [x for x in d.get("postProcessModels", []) if x["id"] == sys.argv[2]][0]
o = m.get("ollama", {})
p = ",".join("%s=%s" % (k, v) for k, v in sorted(o.get("parameters", {}).items()))
print(m["ollamaName"], m["sha256"], o.get("renderer") or "-", o.get("parser") or "-", p or "-")
EOF
)
[ -n "${OLLAMA_NAME:-}" ] || { echo "model $ID is not in the catalog"; exit 2; }

if [ -n "$FOLDER" ]; then
    mkdir -p "$FOLDER"
    TMP=$(mktemp -d "$FOLDER/post-model.XXXXXX")
else
    TMP=$(mktemp -d)
fi
INSTANCE="postmodel$$"
NAME="br.com.cepify.Surr.Instance_$INSTANCE"
PID_OLLAMA="" PID_SURR="" PID_MON=""
cleanup() {
    [ -n "$PID_MON" ] && kill "$PID_MON" 2>/dev/null
    [ -n "$PID_SURR" ] && kill "$PID_SURR" 2>/dev/null
    [ -n "$PID_OLLAMA" ] && kill "$PID_OLLAMA" 2>/dev/null
    wait 2>/dev/null
    if [ -n "$KEEP" ]; then echo "folder kept: $TMP"; else rm -rf "$TMP"; fi
}
trap cleanup EXIT

# --- 1. Temporary Ollama ----------------------------------------------------
mkdir -p "$TMP/ollama"
OLLAMA_HOST="127.0.0.1:$PORT" OLLAMA_MODELS="$TMP/ollama" OLLAMA_NOPRUNE=1 \
    CUDA_VISIBLE_DEVICES="" HIP_VISIBLE_DEVICES="" GGML_VK_VISIBLE_DEVICES="" \
    ollama serve > "$TMP/ollama.log" 2>&1 &
PID_OLLAMA=$!
for _ in $(seq 1 100); do
    curl -s --max-time 1 "http://127.0.0.1:$PORT/api/version" > /dev/null && break
    sleep 0.2
done
curl -s --max-time 2 "http://127.0.0.1:$PORT/api/version" || { echo "the temporary Ollama did not start"; tail -5 "$TMP/ollama.log"; exit 1; }
echo " (temporary Ollama on port $PORT)"

# --- 2. Isolated surr instance ---------------------------------------------
export XDG_CONFIG_HOME="$TMP/config" XDG_DATA_HOME="$TMP/data" XDG_CACHE_HOME="$TMP/cache"
mkdir -p "$XDG_CONFIG_HOME" "$XDG_DATA_HOME" "$XDG_CACHE_HOME"
QT_QPA_PLATFORM=offscreen QT_LOGGING_RULES="surr.*.info=true" \
    "$BIN" --instance "$INSTANCE" --no-portal > "$TMP/surr.log" 2>&1 &
PID_SURR=$!
for _ in $(seq 1 50); do
    "$BIN" --instance "$INSTANCE" --status > /dev/null 2>&1 && break
    sleep 0.2
done
"$BIN" --instance "$INSTANCE" --status > /dev/null || { echo "the instance did not respond"; tail -20 "$TMP/surr.log"; exit 1; }

# --- 3. The button's request ------------------------------------------------------
gdbus monitor --session --dest "$NAME" --object-path /Control > "$TMP/signals.log" 2>&1 &
PID_MON=$!
sleep 0.3
T0=$(date +%s)
gdbus call --session --dest "$NAME" --object-path /Control \
    --method br.com.cepify.Surr.Control.installPostProcessModel "$ID" "http://127.0.0.1:$PORT/v1" > /dev/null \
    || { echo "the D-Bus call failed"; exit 1; }
state() {
    gdbus call --session --dest "$NAME" --object-path /Control \
        --method br.com.cepify.Surr.Control.postProcessModelStates 2>/dev/null \
        | python3 -I -c 'import ast, json, sys; t = ast.literal_eval(sys.stdin.read())[0]; print(json.loads(t).get(sys.argv[1], {}).get("state", "?"))' "$ID"
}
last=""
while :; do
    e=$(state)
    [ "$e" != "$last" ] && { echo " $(( $(date +%s) - T0 )) s: $e"; last=$e; }
    case "$e" in done|failed|idle) break ;; esac
    [ $(( $(date +%s) - T0 )) -gt 3600 ] && { echo "over 1 hour"; exit 1; }
    sleep 2
done
grep -a "postProcessModelStateChanged" "$TMP/signals.log" | sed -E 's/^.*StateChanged //' | tail -1
[ "$e" = "done" ] || { echo "the installation ended in $e"; tail -20 "$TMP/surr.log"; exit 1; }

# --- 4. Verification ------------------------------------------------------------
failures=0
check() { if eval "$2"; then echo "ok: $1"; else echo "FAILED: $1"; failures=$((failures + 1)); fi; }
# shellcheck disable=SC2034  # read by the check conditions, through eval
MF=$(OLLAMA_HOST="127.0.0.1:$PORT" ollama show --modelfile "$OLLAMA_NAME" 2>&1)
check "the model $OLLAMA_NAME exists in the temporary Ollama" '[ -n "$MF" ] && ! grep -q "not found" <<< "$MF"'
check "the file is the catalog's (sha256-$SHA)" 'grep -q "sha256-$SHA" <<< "$MF"'
[ "$RENDERER" != "-" ] && check "RENDERER $RENDERER" 'grep -qx "RENDERER $RENDERER" <<< "$MF"'
[ "$PARSER" != "-" ] && check "PARSER $PARSER" 'grep -qx "PARSER $PARSER" <<< "$MF"'
if [ "$PARAMS" != "-" ]; then
    IFS=, read -r -a pairs <<< "$PARAMS"
    for pair in "${pairs[@]}"; do
        check "PARAMETER ${pair%%=*} ${pair#*=}" 'grep -qx "PARAMETER ${pair%%=*} ${pair#*=}" <<< "$MF"'
    done
fi
check "surr's cache stayed empty" '[ -z "$(find "$XDG_CACHE_HOME" -type f -name "*.gguf*" 2>/dev/null)" ]'
check "the daemon logged the installation" 'grep -q "installed in Ollama" "$TMP/surr.log"'

if [ -n "$EVAL" ]; then
    PROBE="$(dirname "$BIN")/surr-probe-llm"
    "$PROBE" --provider ollama --base "http://127.0.0.1:$PORT/v1" --model "$OLLAMA_NAME" \
        --eval "$ROOT/tools/eval/dictation.json" --timeout 60 > "$TMP/eval.txt" 2>&1
    tail -3 "$TMP/eval.txt"
fi
echo "total time: $(( $(date +%s) - T0 )) s"
[ "$failures" -eq 0 ] || exit 1
