#!/usr/bin/env bash
#
# dictation.sh — one dictation cycle end to end, with no human and without
# touching the user's surr (plan 0.2, decision D12 and item F5.5).
#
#   tools/e2e/dictation.sh [--bin <surr>] [--clip <wav>] [--provider local|groq|cepify]
#                       [--model <id>] [--accelerator auto|gpu|cpu] [--real-daemon]
#                       [--post-process] [--keep] [--expect <result>]
#                       [--set Group/key=value]... [--readonly-history]
#                       [--cancel-after <seconds>]
#
# What it does:
#   1. sets up a virtual microphone (a fake sink + its monitor remapped as a
#      source);
#   2. starts a test instance (`--instance e2e`, no portal, no tray, keys in a
#      file) with XDG_CONFIG_HOME, XDG_DATA_HOME and XDG_RUNTIME_DIR isolated —
#      the user's models come in through a symbolic link, read-only;
#   3. `--start`, plays the clip into the virtual microphone, `--stop`;
#   4. waits for the `cycleFinished` signal and prints the result and the text
#      saved in the instance's history;
#   5. undoes everything through `trap`: audio modules, default input and
#      output, processes, temporary directories.
#
# With --real-daemon, steps 2 and 5 change: it uses the installed daemon (the
# user's), and whoever calls takes care of the surrrc (F12.4).
#
# It never injects keys: the instance has no paste session.

set -u -o pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BIN="$ROOT/build-dev/bin/surr"
CLIP="$ROOT/tests/fixtures/audio/fleurs-ptbr-1.wav"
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
        --real-daemon) REAL=1 ;;
        --post-process) PP="--post-process" ;;
        --keep) KEEP=1 ;;
        --expect) EXPECT="$2"; shift ;;
        --set) EXTRA+=("$2"); shift ;;
        --readonly-history) RO_HISTORY=1 ;;
        --cancel-after) CANCEL_AFTER="$2"; shift ;;
        *) echo "unknown option: $1" >&2; exit 2 ;;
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

cleanup() {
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
    if [ "$KEEP" -eq 0 ]; then rm -rf "$TMP"; else echo "temporary files kept in $TMP"; fi
}
trap cleanup EXIT INT TERM

# --- 1. virtual microphone -------------------------------------------------
MOD_SINK="$(pactl load-module module-null-sink sink_name=$SINK sink_properties=device.description=surr-e2e-output)" || exit 1
MOD_MIC="$(pactl load-module module-remap-source master=$SINK.monitor source_name=$MIC source_properties=device.description=surr-e2e-microphone)" || exit 1
pactl list short sources | grep -q "$MIC" || { echo "the virtual microphone did not show up"; exit 1; }

# --- 2. isolated instance --------------------------------------------------
if [ "$REAL" -eq 0 ]; then
    export XDG_CONFIG_HOME="$TMP/config" XDG_DATA_HOME="$TMP/data"
    mkdir -p "$XDG_CONFIG_HOME" "$XDG_DATA_HOME/surr/models" "$TMP/run"
    chmod 700 "$TMP/run"
    # Audio stays on the real server; only the runtime directory changes, so
    # the instance's WAV never mixes with the user's daemon.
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
    # `surr --start`'s --post-process only asks for post-processing; without
    # `PostProcess/enabled=true` the daemon skips it silently (the dictation
    # comes out raw, and nothing in the result gives it away). It happened on
    # 2026-12-02.
    if [ -n "$PP" ]; then
        printf '\n[PostProcess]\nenabled=true\n' >> "$XDG_CONFIG_HOME/surrrc"
    fi
    # Extra keys (--set Group/key=value), each in its own group.
    for kv in "${EXTRA[@]}"; do
        group="${kv%%/*}"; rest="${kv#*/}"
        printf '\n[%s]\n%s\n' "$group" "$rest" >> "$XDG_CONFIG_HOME/surrrc"
    done
    if [ "$RO_HISTORY" -eq 1 ]; then
        # A database that exists but cannot be written: the dictation must go on.
        mkdir -p "$XDG_DATA_HOME/surr"
        touch "$XDG_DATA_HOME/surr/history.sqlite3"
        chmod 0400 "$XDG_DATA_HOME/surr/history.sqlite3"
    fi
    QT_QPA_PLATFORM=offscreen QT_LOGGING_RULES="surr.*.info=true" \
        "$BIN" --instance "$INSTANCE" --no-portal > "$TMP/surr.log" 2>&1 &
    PID_SURR=$!
    TARGET=(--instance "$INSTANCE")
    NAME="br.com.cepify.Surr.Instance_$INSTANCE"
else
    TARGET=()
    NAME="br.com.cepify.Surr"
fi

for _ in $(seq 1 50); do
    "$BIN" "${TARGET[@]}" --status > /dev/null 2>&1 && break
    sleep 0.2
done
"$BIN" "${TARGET[@]}" --status || { echo "the instance did not respond"; cat "$TMP/surr.log" 2>/dev/null | tail -20; exit 1; }

# --- 3. dictation ---------------------------------------------------------------
gdbus monitor --session --dest "$NAME" --object-path /Control > "$TMP/signals.log" 2>&1 &
PID_MON=$!
sleep 0.3
T0=$(date +%s.%N)
"$BIN" "${TARGET[@]}" --start $PP || exit 1
for _ in $(seq 1 50); do
    "$BIN" "${TARGET[@]}" --status 2>/dev/null | grep -q 'state=recording' && break
    sleep 0.1
done
sleep 0.4   # the first real sample turns "recording" on; half a second of margin
pw-cat --playback --target "$SINK" "$CLIP" || exit 1
sleep 0.3
"$BIN" "${TARGET[@]}" --stop || exit 1
# Cancel in the middle of the next stage (transcription or refining): the
# cycle must end "cancelled", only once, without pasting and without a record.
if [ -n "$CANCEL_AFTER" ]; then
    sleep "$CANCEL_AFTER"
    "$BIN" "${TARGET[@]}" --status 2>/dev/null | sed 's/^/state when cancelling: /'
    "$BIN" "${TARGET[@]}" --cancel || exit 1
fi

# --- 4. result ------------------------------------------------------------
RES=""
for _ in $(seq 1 600); do
    RES="$(grep -o "cycleFinished ([^)]*)" "$TMP/signals.log" | tail -1)"
    [ -n "$RES" ] && break
    sleep 0.1
done
T1=$(date +%s.%N)
echo "signal: ${RES:-none}"
if [ -n "$CANCEL_AFTER" ]; then
    sleep 2 # a late reply from the service must not produce a second end
    echo "cycle ends emitted: $(grep -c "cycleFinished" "$TMP/signals.log")"
fi
LC_NUMERIC=C printf 'from --start to the end: %.2f s (includes playing the clip)\n' "$(echo "$T1 - $T0" | bc)"
if [ "$REAL" -eq 0 ]; then
    grep -E "surr\.(app|engine)" "$TMP/surr.log" | grep -viE "wallet|proxy" | tail -8
    PROBE="$(dirname "$BIN")/surr-probe-history"
    if [ -x "$PROBE" ]; then
        "$PROBE"
        TEXT="$("$PROBE" --last-text)"
        echo "history text: $TEXT"
        REF="$(python3 -c 'import json,sys,os; d=json.load(open(sys.argv[1])); n=os.path.basename(sys.argv[2])[:-4]; print(d.get(n,{}).get("ref",""))' \
               "$ROOT/tests/fixtures/audio/references.json" "$CLIP" 2>/dev/null)"
        if [ -n "$REF" ]; then
            python3 - "$REF" "$TEXT" <<'PYEOF'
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
print("reference:", sys.argv[1])
print("WER: %.1f%% (%d errors in %d words)" % (100.0 * d[-1][-1] / max(1, len(r)), d[-1][-1], len(r)))
PYEOF
        fi
    fi
fi
if [ "$REAL" -eq 0 ]; then
    echo "recordings kept: $(find "$XDG_DATA_HOME/surr/recordings" -name '*.wav' 2>/dev/null | wc -l)"
    echo "WAV left over in the instance runtime: $(find "$XDG_RUNTIME_DIR" -name '*.wav' 2>/dev/null | wc -l)"
fi
if [ -n "$EXPECT" ]; then
    case "$RES" in *"'$EXPECT'"*) exit 0 ;; *) exit 1 ;; esac
fi
case "$RES" in
    *"'copied'"*|*"'delivered'"*) exit 0 ;;
    *) exit 1 ;;
esac
