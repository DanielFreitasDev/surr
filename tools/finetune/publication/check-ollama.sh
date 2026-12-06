#!/usr/bin/env bash
#
# check-ollama.sh — proves that surr-ditado-e2b answers the same through the
# Modelfile (the measured recipe, with Ollama's gemma4 RENDERER) and through
# the `template`, `system` and `params` files of the Hugging Face page, which
# are what `ollama run hf.co/…` and the "Use this model → Ollama" button use.
#
#   tools/finetune/publication/check-ollama.sh [--hf <account/repo>]
#       [--gguf <file>] [--bin <folder with the binaries>] [--port <n>]
#
# Without --hf, model B is built from the files in this folder (before
# publishing); with --hf, from `ollama pull hf.co/<account/repo>` (what is
# published).
#
# On a temporary Ollama, CPU only (its own port, a new models folder, nothing
# from the user's Ollama):
#   1. creates A from this folder's Modelfile and B from the Hugging Face files;
#   2. runs the 129 cases (tools/eval/dictation.json, dictation-dev.json and
#      post-processing.json; dictation-test.json stays out: it is only measured
#      on the final candidate, once) on A, again on A (control: does the CPU
#      give the same result twice?) and on B, restarting Ollama before each
#      round so the prompt cache starts empty in all three;
#   3. compares the answers and the token count of each prompt (from the
#      llama-server log). Exits 0 only if B equals A in everything.
set -u

ROOT=$(cd "$(dirname "$0")/../../.." && pwd)
PUB="$ROOT/tools/finetune/publication"
HF=""
GGUF="$HOME/surr-modelos/surr-ditado-e2b/surr-ditado-e2b-Q4_0.gguf"
BIN="$ROOT/build-dev/bin"
PORT=11501
while [ $# -gt 0 ]; do
    case "$1" in
        --hf) HF=$2; shift ;;
        --gguf) GGUF=$2; shift ;;
        --bin) BIN=$2; shift ;;
        --port) PORT=$2; shift ;;
        *) echo "unknown option: $1"; exit 2 ;;
    esac
    shift
done
[ -f "$GGUF" ] || { echo "GGUF not found: $GGUF"; exit 2; }
PROBE="$BIN/surr-probe-llm"
[ -x "$PROBE" ] || { echo "surr-probe-llm not found in $BIN"; exit 2; }

# On disk, not in /tmp (tmpfs): Ollama keeps a 3.3 GB copy.
mkdir -p "$HOME/.cache"
TMP=$(mktemp -d "$HOME/.cache/surr-check-ollama.XXXXXX")
PID=""
stop_ollama() { [ -n "$PID" ] && kill "$PID" 2>/dev/null && wait "$PID" 2>/dev/null; PID=""; }
trap 'stop_ollama; rm -rf "$TMP"' EXIT
export OLLAMA_HOST="127.0.0.1:$PORT"
start_ollama() {
    OLLAMA_MODELS="$TMP/models" OLLAMA_NOPRUNE=1 CUDA_VISIBLE_DEVICES="" HIP_VISIBLE_DEVICES="" \
        GGML_VK_VISIBLE_DEVICES="" ollama serve >> "$TMP/ollama.log" 2>&1 &
    PID=$!
    for _ in $(seq 1 100); do
        curl -s --max-time 1 "http://$OLLAMA_HOST/api/version" > /dev/null && return 0
        sleep 0.2
    done
    echo "the temporary Ollama did not start"; tail -5 "$TMP/ollama.log"; exit 1
}
start_ollama

# --- 1. the two models ---------------------------------------------------------
mkdir -p "$TMP/recipe"
ln -s "$GGUF" "$TMP/recipe/surr-ditado-e2b-Q4_0.gguf"
cp "$PUB/Modelfile" "$TMP/recipe/Modelfile"
(cd "$TMP/recipe" && ollama create surr-ditado:recipe -f Modelfile > /dev/null) || { echo "ollama create failed"; exit 1; }
if [ -n "$HF" ]; then
    B="hf.co/$HF"
    ollama pull "$B" > "$TMP/pull.log" 2>&1 || { echo "ollama pull failed"; tail -3 "$TMP/pull.log"; exit 1; }
else
    B="surr-ditado:page"
    SHA=$(sha256sum "$GGUF" | cut -d' ' -f1)
    python3 -I - "$PUB" "$SHA" "$B" > "$TMP/create.json" <<'PY'
import json, pathlib, sys
pub, sha, name = pathlib.Path(sys.argv[1]), sys.argv[2], sys.argv[3]
print(json.dumps({"model": name, "files": {"surr-ditado-e2b-Q4_0.gguf": "sha256:" + sha},
                  "template": (pub / "template").read_text(encoding="utf-8"),
                  "system": (pub / "system").read_text(encoding="utf-8"),
                  "parameters": json.loads((pub / "params").read_text(encoding="utf-8")), "stream": False}))
PY
    curl -s --max-time 300 "http://$OLLAMA_HOST/api/create" -d @"$TMP/create.json" | grep -q success \
        || { echo "/api/create failed"; exit 1; }
fi
echo "== recipes (without the FROM)"
for m in surr-ditado:recipe "$B"; do
    echo "-- $m"; ollama show --modelfile "$m" | grep -v -E "^#|^FROM|^$" | cut -c1-100 | head -14
done

# --- 2. the three rounds -------------------------------------------------------------
export XDG_CONFIG_HOME="$TMP/config" XDG_DATA_HOME="$TMP/data"
run_round() {  # run_round <label> <model>
    stop_ollama; start_ollama
    local before; before=$(grep -c "task.n_tokens" "$TMP/ollama.log")
    for f in dictation dictation-dev post-processing; do
        "$PROBE" --provider ollama --base "http://$OLLAMA_HOST/v1" --model "$2" \
            --eval "$ROOT/tools/eval/$f.json" --show --timeout 120 >> "$TMP/$1.txt" 2>&1
    done
    grep "task.n_tokens" "$TMP/ollama.log" | tail -n +"$((before + 1))" | sed -E 's/.*task.n_tokens = ([0-9]+).*/\1/' > "$TMP/$1.tokens"
    # What changes from one round to another without changing the answer: the
    # latency, the alignment of its column (which depends on the number of
    # digits) and the model name.
    sed -E -e 's/[0-9]+ ms/N ms/g' -e 's/[[:space:]]+/ /g' -e "s#$2#MODEL#g" "$TMP/$1.txt" > "$TMP/$1.norm"
    # "cases:" and "mean latency" are the summary of surr-probe-llm (the Portuguese
    # "casos:" and "latência média" of the saved outputs are accepted too).
    echo "$1: $(grep -c . "$TMP/$1.tokens") requests; $(grep -E "^(cases|casos):" "$TMP/$1.txt" | sed -E 's/ · (mean latency|latência).*//' | tr '\n' ';')"
}
run_round A1 surr-ditado:recipe
run_round A2 surr-ditado:recipe
run_round B "$B"

# --- 3. comparison ----------------------------------------------------------------
failures=0
compare() { if cmp -s "$2" "$3"; then echo "same: $1"; else echo "DIFFERENT: $1"; diff "$2" "$3" | head -20; failures=$((failures + 1)); fi; }
OUTPUT="${CHECK_OUTPUT:-}"
[ -n "$OUTPUT" ] && mkdir -p "$OUTPUT" && cp "$TMP"/*.txt "$TMP"/*.tokens "$OUTPUT"/
echo "== control (A1 against A2)"
cmp -s "$TMP/A1.norm" "$TMP/A2.norm" && echo "same: the CPU repeats the answers" || echo "warning: A1 and A2 differ; the comparison below loses strength"
echo "== model B against the measured recipe"
compare "tokens of each prompt" "$TMP/A1.tokens" "$TMP/B.tokens"
compare "answers of the 129 cases" "$TMP/A1.norm" "$TMP/B.norm"

# --- 4. the commands the page teaches (only with --hf) ------------------------------
if [ -n "$HF" ]; then
    echo "== the page's commands (no system message: the repository's system prompt applies)"
    stop_ollama; start_ollama
    SPEECH="o orçamento ficou em mil e quinhentos reais"
    R1=$(ollama run "$B" "<transcricao>
$SPEECH
</transcricao>" 2>/dev/null)
    R2=$(curl -s --max-time 120 "http://$OLLAMA_HOST/v1/chat/completions" -d "$(python3 -I -c '
import json, sys
print(json.dumps({"model": sys.argv[1], "temperature": 0, "messages": [
    {"role": "user", "content": "<transcricao>\n%s\n</transcricao>" % sys.argv[2]}]}))' "$B" "$SPEECH")" \
        | python3 -I -c 'import json, sys; print(json.load(sys.stdin)["choices"][0]["message"]["content"])')
    echo "ollama run: $R1"
    echo "curl /v1:   $R2"
    [ "$R1" = "O orçamento ficou em R\$ 1.500." ] && [ "$R2" = "$R1" ] && echo "same: both commands give the clean text" \
        || { echo "DIFFERENT: the page's commands"; failures=$((failures + 1)); }
fi
[ "$failures" -eq 0 ]
