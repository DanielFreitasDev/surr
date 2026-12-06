#!/usr/bin/env bash
#
# dictation.sh — um ciclo de ditado de ponta a ponta, sem humano e sem tocar no
# surr do usuário (plano 0.2, decisão D12 e item F5.5).
#
#   tools/e2e/dictation.sh [--bin <surr>] [--clip <wav>] [--provider local|groq|cepify]
#                       [--model <id>] [--accelerator auto|gpu|cpu] [--daemon-real]
#                       [--post-process] [--keep] [--expect <resultado>]
#                       [--set Grupo/chave=valor]... [--readonly-history]
#                       [--cancel-after <segundos>]
#
# O que faz:
#   1. monta um microfone virtual (saída falsa + monitor remapeado como fonte);
#   2. sobe uma instância de teste (`--instance e2e`, sem portal, sem bandeja,
#      chaves em arquivo) com XDG_CONFIG_HOME, XDG_DATA_HOME e XDG_RUNTIME_DIR
#      isolados — os modelos do usuário entram por link simbólico, só leitura;
#   3. `--start`, toca o clipe no microfone virtual, `--stop`;
#   4. espera o sinal `cycleFinished` e imprime o resultado e o texto gravado
#      no histórico da instância;
#   5. desfaz tudo por `trap`: módulos de áudio, padrões de entrada e saída,
#      processos, diretórios temporários.
#
# Com --daemon-real, os passos 2 e 5 mudam: usa o daemon instalado (o do
# usuário), e quem cuida do surrrc é quem chama (F12.4).
#
# Nunca injeta teclas: a instância não tem sessão de colagem.

set -u -o pipefail

RAIZ="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BIN="$RAIZ/build-dev/bin/surr"
CLIP="$RAIZ/tests/fixtures/audio/fleurs-ptbr-1.wav"
PROVIDER="local"
MODEL="whisper-large-v3-turbo-q8_0"
ACCEL="auto"
INSTANCE="e2e"
REAL=0
PP=""
KEEP=0
EXPECT=""
EXTRA=()
RO_HISTORY=0
CANCEL_AFTER=""
while [ $# -gt 0 ]; do
    case "$1" in
        --bin) BIN="$2"; shift ;;
        --clip) CLIP="$2"; shift ;;
        --provider) PROVIDER="$2"; shift ;;
        --model) MODEL="$2"; shift ;;
        --accelerator) ACCEL="$2"; shift ;;
        --daemon-real) REAL=1 ;;
        --post-process) PP="--post-process" ;;
        --keep) KEEP=1 ;;
        --expect) EXPECT="$2"; shift ;;
        --set) EXTRA+=("$2"); shift ;;
        --readonly-history) RO_HISTORY=1 ;;
        --cancel-after) CANCEL_AFTER="$2"; shift ;;
        *) echo "opção desconhecida: $1" >&2; exit 2 ;;
    esac
    shift
done

SINK=surr_e2e_sink
MIC=surr_e2e_mic
TMP="$(mktemp -d)"
chmod 700 "$TMP"
MOD_SINK=""
MOD_MIC=""
PID_SURR=""
PID_MON=""
DEF_SINK="$(pactl get-default-sink)"
DEF_SOURCE="$(pactl get-default-source)"

limpa() {
    [ -n "$PID_MON" ] && kill "$PID_MON" 2>/dev/null
    if [ -n "$PID_SURR" ]; then
        kill -TERM "$PID_SURR" 2>/dev/null
        for _ in 1 2 3 4 5 6 7 8 9 10; do kill -0 "$PID_SURR" 2>/dev/null || break; sleep 0.3; done
        kill -KILL "$PID_SURR" 2>/dev/null
    fi
    [ -n "$MOD_MIC" ] && pactl unload-module "$MOD_MIC" 2>/dev/null
    [ -n "$MOD_SINK" ] && pactl unload-module "$MOD_SINK" 2>/dev/null
    [ "$(pactl get-default-sink)" != "$DEF_SINK" ] && pactl set-default-sink "$DEF_SINK"
    [ "$(pactl get-default-source)" != "$DEF_SOURCE" ] && pactl set-default-source "$DEF_SOURCE"
    if [ "$KEEP" -eq 0 ]; then rm -rf "$TMP"; else echo "temporários mantidos em $TMP"; fi
}
trap limpa EXIT INT TERM

# --- 1. microfone virtual -------------------------------------------------
MOD_SINK="$(pactl load-module module-null-sink sink_name=$SINK sink_properties=device.description=surr-e2e-saida)" || exit 1
MOD_MIC="$(pactl load-module module-remap-source master=$SINK.monitor source_name=$MIC source_properties=device.description=surr-e2e-microfone)" || exit 1
pactl list short sources | grep -q "$MIC" || { echo "o microfone virtual não apareceu"; exit 1; }

# --- 2. instância isolada --------------------------------------------------
if [ "$REAL" -eq 0 ]; then
    export XDG_CONFIG_HOME="$TMP/config" XDG_DATA_HOME="$TMP/data"
    mkdir -p "$XDG_CONFIG_HOME" "$XDG_DATA_HOME/surr/models" "$TMP/run"
    chmod 700 "$TMP/run"
    # O áudio continua no servidor de verdade; só o diretório de runtime muda,
    # para o WAV da instância nunca cruzar com o do daemon do usuário.
    export PULSE_SERVER="unix:$XDG_RUNTIME_DIR/pulse/native"
    export PIPEWIRE_RUNTIME_DIR="${PIPEWIRE_RUNTIME_DIR:-$XDG_RUNTIME_DIR}"
    export XDG_RUNTIME_DIR="$TMP/run"
    for f in "$HOME"/.local/share/surr/models/*.gguf; do
        [ -e "$f" ] && ln -s "$f" "$XDG_DATA_HOME/surr/models/"
    done
    [ -f "$HOME/.local/share/surr/models/.verificados.json" ] \
        && cp "$HOME/.local/share/surr/models/.verificados.json" "$XDG_DATA_HOME/surr/models/"
    cat > "$XDG_CONFIG_HOME/surrrc" <<EOF
[Audio]
inputDevice=$MIC
minimumHoldMs=0

[Delivery]
autoPaste=false

[Local]
accelerator=$ACCEL
model=$MODEL

[Transcription]
language=pt
provider=$PROVIDER
EOF
    # O --post-process do `surr --start` só pede o pós-processamento; sem
    # `PostProcess/enabled=true` o daemon o pula em silêncio (o ditado sai
    # cru, e nada no resultado acusa). Aconteceu em 2026-12-02.
    if [ -n "$PP" ]; then
        printf '\n[PostProcess]\nenabled=true\n' >> "$XDG_CONFIG_HOME/surrrc"
    fi
    # Chaves extras (--set Grupo/chave=valor), cada uma no seu grupo.
    for kv in "${EXTRA[@]}"; do
        grupo="${kv%%/*}"; resto="${kv#*/}"
        printf '\n[%s]\n%s\n' "$grupo" "$resto" >> "$XDG_CONFIG_HOME/surrrc"
    done
    if [ "$RO_HISTORY" -eq 1 ]; then
        # Um banco que existe mas não se deixa gravar: o ditado tem de seguir.
        mkdir -p "$XDG_DATA_HOME/surr"
        touch "$XDG_DATA_HOME/surr/history.sqlite3"
        chmod 0400 "$XDG_DATA_HOME/surr/history.sqlite3"
    fi
    QT_QPA_PLATFORM=offscreen QT_LOGGING_RULES="surr.*.info=true" \
        "$BIN" --instance "$INSTANCE" --no-portal > "$TMP/surr.log" 2>&1 &
    PID_SURR=$!
    ALVO=(--instance "$INSTANCE")
    NOME="br.com.cepify.Surr.Instance_$INSTANCE"
else
    ALVO=()
    NOME="br.com.cepify.Surr"
fi

for _ in $(seq 1 50); do
    "$BIN" "${ALVO[@]}" --status > /dev/null 2>&1 && break
    sleep 0.2
done
"$BIN" "${ALVO[@]}" --status || { echo "a instância não respondeu"; cat "$TMP/surr.log" 2>/dev/null | tail -20; exit 1; }

# --- 3. ditado ---------------------------------------------------------------
gdbus monitor --session --dest "$NOME" --object-path /Control > "$TMP/sinais.log" 2>&1 &
PID_MON=$!
sleep 0.3
T0=$(date +%s.%N)
"$BIN" "${ALVO[@]}" --start $PP || exit 1
for _ in $(seq 1 50); do
    "$BIN" "${ALVO[@]}" --status 2>/dev/null | grep -q 'estado=recording' && break
    sleep 0.1
done
sleep 0.4   # a primeira amostra real liga o "gravando"; meio segundo de folga
pw-cat --playback --target "$SINK" "$CLIP" || exit 1
sleep 0.3
"$BIN" "${ALVO[@]}" --stop || exit 1
# Cancelar no meio da etapa seguinte (transcrição ou refinamento): o ciclo
# tem de acabar "cancelled", uma vez só, sem colar e sem registro.
if [ -n "$CANCEL_AFTER" ]; then
    sleep "$CANCEL_AFTER"
    "$BIN" "${ALVO[@]}" --status 2>/dev/null | sed 's/^/estado ao cancelar: /'
    "$BIN" "${ALVO[@]}" --cancel || exit 1
fi

# --- 4. resultado ------------------------------------------------------------
RES=""
for _ in $(seq 1 600); do
    RES="$(grep -o "cycleFinished ([^)]*)" "$TMP/sinais.log" | tail -1)"
    [ -n "$RES" ] && break
    sleep 0.1
done
T1=$(date +%s.%N)
echo "sinal: ${RES:-nenhum}"
if [ -n "$CANCEL_AFTER" ]; then
    sleep 2 # uma resposta atrasada do serviço não pode gerar um segundo fim
    echo "fins de ciclo emitidos: $(grep -c "cycleFinished" "$TMP/sinais.log")"
fi
LC_NUMERIC=C printf 'do --start ao fim: %.2f s (inclui tocar o clipe)\n' "$(echo "$T1 - $T0" | bc)"
if [ "$REAL" -eq 0 ]; then
    grep -E "surr\.(app|engine)" "$TMP/surr.log" | grep -vE "carteira|proxy" | tail -8
    SONDA="$(dirname "$BIN")/surr-probe-history"
    if [ -x "$SONDA" ]; then
        "$SONDA"
        TEXTO="$("$SONDA" --last-text)"
        echo "texto do histórico: $TEXTO"
        REF="$(python3 -c 'import json,sys,os; d=json.load(open(sys.argv[1])); n=os.path.basename(sys.argv[2])[:-4]; print(d.get(n,{}).get("ref",""))' \
               "$RAIZ/tests/fixtures/audio/references.json" "$CLIP" 2>/dev/null)"
        if [ -n "$REF" ]; then
            python3 - "$REF" "$TEXTO" <<'PYEOF'
import re, sys, unicodedata
def norm(s):
    s = unicodedata.normalize("NFC", s.lower())
    return re.sub(r"[^\w\s]", " ", s).split()
r, h = norm(sys.argv[1]), norm(sys.argv[2])
d = [[0] * (len(h) + 1) for _ in range(len(r) + 1)]
for i in range(len(r) + 1):
    d[i][0] = i
for j in range(len(h) + 1):
    d[0][j] = j
for i in range(1, len(r) + 1):
    for j in range(1, len(h) + 1):
        d[i][j] = min(d[i-1][j] + 1, d[i][j-1] + 1, d[i-1][j-1] + (r[i-1] != h[j-1]))
print("referência:", sys.argv[1])
print("WER: %.1f%% (%d erros em %d palavras)" % (100.0 * d[-1][-1] / max(1, len(r)), d[-1][-1], len(r)))
PYEOF
        fi
    fi
fi
if [ "$REAL" -eq 0 ]; then
    echo "gravações guardadas: $(find "$XDG_DATA_HOME/surr/recordings" -name '*.wav' 2>/dev/null | wc -l)"
    echo "WAV sobrando no runtime da instância: $(find "$XDG_RUNTIME_DIR" -name '*.wav' 2>/dev/null | wc -l)"
fi
if [ -n "$EXPECT" ]; then
    case "$RES" in *"'$EXPECT'"*) exit 0 ;; *) exit 1 ;; esac
fi
case "$RES" in
    *"'copied'"*|*"'delivered'"*) exit 0 ;;
    *) exit 1 ;;
esac
