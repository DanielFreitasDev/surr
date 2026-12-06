#!/bin/bash
# Baixa os candidatos em ordem; registra tempo e resultado.
for m in "$@"; do
  t0=$(date +%s)
  if ollama pull "$m" > /dev/null 2>&1; then r=ok; else r=FALHOU; fi
  echo "$(date +%H:%M:%S) $m $r $(( $(date +%s) - t0 ))s"
done
echo FIM
