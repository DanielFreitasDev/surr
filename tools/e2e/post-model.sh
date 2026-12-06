#!/usr/bin/env bash
#
# post-model.sh — o botão "Baixar e instalar no Ollama" de ponta a ponta, sem
# tela e sem tocar no Ollama nem no surr do usuário (plano 0.6).
#
#   tools/e2e/post-model.sh [--bin <surr>] [--id <modelo>] [--porta <n>]
#                           [--pasta <dir>] [--eval] [--keep]
#
# O que faz:
#   1. sobe um Ollama temporário e vazio: porta própria, OLLAMA_MODELS numa
#      pasta nova, placa de vídeo escondida;
#   2. sobe uma instância de teste do surr (`--instance`, sem portal, sem
#      bandeja) com XDG_CONFIG_HOME, XDG_DATA_HOME e XDG_CACHE_HOME isolados;
#   3. pede pelo D-Bus o que o botão pede (`installPostProcessModel`, com o
#      endereço do Ollama temporário) e espera `done` ou `failed`;
#   4. confere: o modelo existe no Ollama temporário, com o arquivo e a
#      receita do catálogo (renderer, parser, parâmetros), e o cache do surr
#      ficou vazio. Com --eval, mede os 53 casos do Ditado natural no modelo
#      instalado (`surr-probe-llm`);
#   5. desfaz tudo por `trap` (com --keep, deixa a pasta para inspeção).
#
# Baixa de verdade o arquivo do catálogo (3,3 GB, do endereço publicado), e
# a pasta precisa de duas vezes esse espaço: o cache do surr e o Ollama.
set -u

BIN=build-dev/bin/surr
ID=surr-ditado-e2b
PORTA=11500
PASTA=""
EVAL=""
KEEP=""
while [ $# -gt 0 ]; do
    case "$1" in
        --bin) BIN=$2; shift ;;
        --id) ID=$2; shift ;;
        --porta) PORTA=$2; shift ;;
        --pasta) PASTA=$2; shift ;;
        --eval) EVAL=1 ;;
        --keep) KEEP=1 ;;
        *) echo "opção desconhecida: $1"; exit 2 ;;
    esac
    shift
done
RAIZ=$(cd "$(dirname "$0")/../.." && pwd)
BIN=$(realpath "$BIN")
command -v ollama > /dev/null || { echo "ollama não encontrado"; exit 2; }
command -v gdbus > /dev/null || { echo "gdbus não encontrado"; exit 2; }

# A receita esperada, lida do catálogo do fonte.
read -r NOME_OLLAMA SHA RENDERER PARSER PARAMS < <(python3 -I - "$RAIZ/src/core/catalog/models.json" "$ID" <<'EOF'
import json, sys
d = json.load(open(sys.argv[1], encoding="utf-8"))
m = [x for x in d.get("postProcessModels", []) if x["id"] == sys.argv[2]][0]
o = m.get("ollama", {})
p = ",".join("%s=%s" % (k, v) for k, v in sorted(o.get("parameters", {}).items()))
print(m["ollamaName"], m["sha256"], o.get("renderer") or "-", o.get("parser") or "-", p or "-")
EOF
)
[ -n "${NOME_OLLAMA:-}" ] || { echo "modelo $ID fora do catálogo"; exit 2; }

if [ -n "$PASTA" ]; then
    mkdir -p "$PASTA"
    TMP=$(mktemp -d "$PASTA/modelo-pos.XXXXXX")
else
    TMP=$(mktemp -d)
fi
INSTANCE="modelopos$$"
NOME="br.com.cepify.Surr.Instance_$INSTANCE"
PID_OLLAMA="" PID_SURR="" PID_MON=""
limpa() {
    [ -n "$PID_MON" ] && kill "$PID_MON" 2>/dev/null
    [ -n "$PID_SURR" ] && kill "$PID_SURR" 2>/dev/null
    [ -n "$PID_OLLAMA" ] && kill "$PID_OLLAMA" 2>/dev/null
    wait 2>/dev/null
    if [ -n "$KEEP" ]; then echo "pasta mantida: $TMP"; else rm -rf "$TMP"; fi
}
trap limpa EXIT

# --- 1. Ollama temporário ----------------------------------------------------
mkdir -p "$TMP/ollama"
OLLAMA_HOST="127.0.0.1:$PORTA" OLLAMA_MODELS="$TMP/ollama" OLLAMA_NOPRUNE=1 \
    CUDA_VISIBLE_DEVICES="" HIP_VISIBLE_DEVICES="" GGML_VK_VISIBLE_DEVICES="" \
    ollama serve > "$TMP/ollama.log" 2>&1 &
PID_OLLAMA=$!
for _ in $(seq 1 100); do
    curl -s --max-time 1 "http://127.0.0.1:$PORTA/api/version" > /dev/null && break
    sleep 0.2
done
curl -s --max-time 2 "http://127.0.0.1:$PORTA/api/version" || { echo "o Ollama temporário não subiu"; tail -5 "$TMP/ollama.log"; exit 1; }
echo " (Ollama temporário na porta $PORTA)"

# --- 2. instância isolada do surr ---------------------------------------------
export XDG_CONFIG_HOME="$TMP/config" XDG_DATA_HOME="$TMP/data" XDG_CACHE_HOME="$TMP/cache"
mkdir -p "$XDG_CONFIG_HOME" "$XDG_DATA_HOME" "$XDG_CACHE_HOME"
QT_QPA_PLATFORM=offscreen QT_LOGGING_RULES="surr.*.info=true" \
    "$BIN" --instance "$INSTANCE" --no-portal > "$TMP/surr.log" 2>&1 &
PID_SURR=$!
for _ in $(seq 1 50); do
    "$BIN" --instance "$INSTANCE" --status > /dev/null 2>&1 && break
    sleep 0.2
done
"$BIN" --instance "$INSTANCE" --status > /dev/null || { echo "a instância não respondeu"; tail -20 "$TMP/surr.log"; exit 1; }

# --- 3. o pedido do botão ------------------------------------------------------
gdbus monitor --session --dest "$NOME" --object-path /Control > "$TMP/sinais.log" 2>&1 &
PID_MON=$!
sleep 0.3
T0=$(date +%s)
gdbus call --session --dest "$NOME" --object-path /Control \
    --method br.com.cepify.Surr.Control.installPostProcessModel "$ID" "http://127.0.0.1:$PORTA/v1" > /dev/null \
    || { echo "a chamada D-Bus falhou"; exit 1; }
estado() {
    gdbus call --session --dest "$NOME" --object-path /Control \
        --method br.com.cepify.Surr.Control.postProcessModelStates 2>/dev/null \
        | python3 -I -c 'import ast, json, sys; t = ast.literal_eval(sys.stdin.read())[0]; print(json.loads(t).get(sys.argv[1], {}).get("state", "?"))' "$ID"
}
ultimo=""
while :; do
    e=$(estado)
    [ "$e" != "$ultimo" ] && { echo " $(( $(date +%s) - T0 )) s: $e"; ultimo=$e; }
    case "$e" in done|failed|idle) break ;; esac
    [ $(( $(date +%s) - T0 )) -gt 3600 ] && { echo "passou de 1 hora"; exit 1; }
    sleep 2
done
grep -a "postProcessModelStateChanged" "$TMP/sinais.log" | sed -E 's/^.*StateChanged //' | tail -1
[ "$e" = "done" ] || { echo "a instalação terminou em $e"; tail -20 "$TMP/surr.log"; exit 1; }

# --- 4. conferência ------------------------------------------------------------
falhas=0
confere() { if eval "$2"; then echo "ok: $1"; else echo "FALHOU: $1"; falhas=$((falhas + 1)); fi; }
# shellcheck disable=SC2034  # lido pelas condições do confere, por eval
MF=$(OLLAMA_HOST="127.0.0.1:$PORTA" ollama show --modelfile "$NOME_OLLAMA" 2>&1)
confere "o modelo $NOME_OLLAMA existe no Ollama temporário" '[ -n "$MF" ] && ! grep -q "not found" <<< "$MF"'
confere "o arquivo é o do catálogo (sha256-$SHA)" 'grep -q "sha256-$SHA" <<< "$MF"'
[ "$RENDERER" != "-" ] && confere "RENDERER $RENDERER" 'grep -qx "RENDERER $RENDERER" <<< "$MF"'
[ "$PARSER" != "-" ] && confere "PARSER $PARSER" 'grep -qx "PARSER $PARSER" <<< "$MF"'
if [ "$PARAMS" != "-" ]; then
    IFS=, read -r -a pares <<< "$PARAMS"
    for par in "${pares[@]}"; do
        confere "PARAMETER ${par%%=*} ${par#*=}" 'grep -qx "PARAMETER ${par%%=*} ${par#*=}" <<< "$MF"'
    done
fi
confere "o cache do surr ficou vazio" '[ -z "$(find "$XDG_CACHE_HOME" -type f -name "*.gguf*" 2>/dev/null)" ]'
confere "o daemon registrou a instalação" 'grep -q "instalado no Ollama" "$TMP/surr.log"'

if [ -n "$EVAL" ]; then
    PROBE="$(dirname "$BIN")/surr-probe-llm"
    "$PROBE" --provider ollama --base "http://127.0.0.1:$PORTA/v1" --model "$NOME_OLLAMA" \
        --eval "$RAIZ/tools/eval/dictation.json" --timeout 60 > "$TMP/eval.txt" 2>&1
    tail -3 "$TMP/eval.txt"
fi
echo "tempo total: $(( $(date +%s) - T0 )) s"
[ "$falhas" -eq 0 ] || exit 1
