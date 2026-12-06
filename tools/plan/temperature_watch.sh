#!/usr/bin/env bash
# temperature_watch.sh <pid> [log] — pauses the process (and its children) when
# the GPU reaches 78 °C or the CPU 85 °C, and resumes it when both fall to
# 65 °C (plan 0.2, §3.4). Logs the maximum seen. Exits when the process ends.
set -u
PID="$1"; LOG="${2:-/dev/stdout}"
max_gpu=0; max_cpu=0; paused=0
group() { echo "$PID $(pgrep -P "$PID" | tr '\n' ' ')"; }
while kill -0 "$PID" 2>/dev/null; do
    g=$(nvidia-smi --query-gpu=temperature.gpu --format=csv,noheader,nounits 2>/dev/null | head -1)
    c=$(sensors 2>/dev/null | awk '/Tctl/ {gsub(/[+°C]/,"",$2); print int($2)}' | head -1)
    g=${g:-0}; c=${c:-0}
    [ "$g" -gt "$max_gpu" ] && max_gpu=$g
    [ "$c" -gt "$max_cpu" ] && max_cpu=$c
    if [ "$paused" -eq 0 ] && { [ "$g" -ge 78 ] || [ "$c" -ge 85 ]; }; then
        kill -STOP $(group) 2>/dev/null; paused=1; echo "$(date +%T) paused: gpu=$g cpu=$c" >> "$LOG"
    elif [ "$paused" -eq 1 ] && [ "$g" -le 65 ] && [ "$c" -le 65 ]; then
        kill -CONT $(group) 2>/dev/null; paused=0; echo "$(date +%T) resumed: gpu=$g cpu=$c" >> "$LOG"
    fi
    sleep 3
done
echo "maximum: gpu=${max_gpu}°C cpu=${max_cpu}°C" >> "$LOG"
