#!/usr/bin/env bash
# temperature_watch.sh <pid> [log] — pausa o processo (e os filhos) ao chegar a
# 78 °C na GPU ou 85 °C na CPU, e retoma ao cair a 65 °C (plano 0.2, §3.4).
# Registra o máximo visto. Sai quando o processo termina.
set -u
PID="$1"; LOG="${2:-/dev/stdout}"
max_gpu=0; max_cpu=0; pausado=0
grupo() { echo "$PID $(pgrep -P "$PID" | tr '\n' ' ')"; }
while kill -0 "$PID" 2>/dev/null; do
    g=$(nvidia-smi --query-gpu=temperature.gpu --format=csv,noheader,nounits 2>/dev/null | head -1)
    c=$(sensors 2>/dev/null | awk '/Tctl/ {gsub(/[+°C]/,"",$2); print int($2)}' | head -1)
    g=${g:-0}; c=${c:-0}
    [ "$g" -gt "$max_gpu" ] && max_gpu=$g
    [ "$c" -gt "$max_cpu" ] && max_cpu=$c
    if [ "$pausado" -eq 0 ] && { [ "$g" -ge 78 ] || [ "$c" -ge 85 ]; }; then
        kill -STOP $(grupo) 2>/dev/null; pausado=1; echo "$(date +%T) pausado: gpu=$g cpu=$c" >> "$LOG"
    elif [ "$pausado" -eq 1 ] && [ "$g" -le 65 ] && [ "$c" -le 65 ]; then
        kill -CONT $(grupo) 2>/dev/null; pausado=0; echo "$(date +%T) retomado: gpu=$g cpu=$c" >> "$LOG"
    fi
    sleep 3
done
echo "máximo: gpu=${max_gpu}°C cpu=${max_cpu}°C" >> "$LOG"
