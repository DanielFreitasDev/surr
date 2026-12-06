#!/bin/bash
# Pulls the candidates in order; records the time and the result.
for m in "$@"; do
  t0=$(date +%s)
  if ollama pull "$m" > /dev/null 2>&1; then r=ok; else r=FAILED; fi
  echo "$(date +%H:%M:%S) $m $r $(( $(date +%s) - t0 ))s"
done
echo DONE
