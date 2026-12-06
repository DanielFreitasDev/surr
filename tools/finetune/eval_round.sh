#!/bin/bash
# Evaluates a training adapter through the two paths that matter, on the CPU:
#   1. the adapter at run time on top of the official Q4_0 (llama-server
#      --lora): the quality reference;
#   2. the Q4_0 with the adjustment written by merge_q4_0.py: the GGUF that
#      Ollama accepts.
#
#   eval_round.sh <adapter> <label> [set.json...]
#
# With no sets, it measures dictation, dictation-dev and post-processing
# (dictation-test is kept for the final measurement). LORA_ONLY=1 skips step 2
# (to compare checkpoints). Outputs: gguf/<label>/ and tools/finetune/out/<label>-*.
set -eu
B=$(cd "$(dirname "$0")" && pwd)
D=${SURR_FINETUNE_HOME:-$HOME/.local/share/surr-finetune}
adapter=$1 label=$2
shift 2
sets=("$@")
[ ${#sets[@]} -eq 0 ] && sets=("$B/../eval/dictation.json" "$B/../eval/dictation-dev.json" \
  "$B/../eval/post-processing.json")
output=$D/gguf/$label
official=$D/gguf/base/gemma4-e2b-qat/gemma-4-E2B_q4_0-it.gguf
"$D/venv/bin/python" "$B/export.py" --adapter "$adapter" --output "$output"
LORA=$output/lora-f16.gguf "$B/measure_gguf.sh" cpu "$official" "$label-lora-cpu" "${sets[@]}"
if [ "${LORA_ONLY:-0}" != 1 ]; then
  "$D/venv/bin/python" "$B/merge_q4_0.py" --adapter "$adapter" --output "$output/model-Q4_0-qat.gguf"
  "$B/measure_gguf.sh" cpu "$output/model-Q4_0-qat.gguf" "$label-q4qat-cpu" "${sets[@]}"
fi
