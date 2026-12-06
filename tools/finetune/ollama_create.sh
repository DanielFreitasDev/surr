#!/bin/bash
# Creates a model in Ollama from the fine-tune's GGUF: the model-Q4_0-qat.gguf
# from merge_q4_0.py (Google's official Q4_0 with the adjustment added on the
# QAT grid). Ollama 0.40.19 refuses ADAPTER ("LoRA adapters are no longer
# supported"); the third argument is for versions that accept it.
# The chat format is the official gemma4 one (RENDERER and PARSER gemma4; the
# "gemma4" and "gemma4-small" that `ollama show` displays are the same
# renderer, without the empty reasoning block). The context is set to 8192 in
# the model itself: a ~5 min dictation does not fit in 4096 (ENVIRONMENT-FINDINGS §19),
# and /v1 ignores the request's num_ctx.
#
#   ollama_create.sh <model.gguf> <name:tag> [lora.gguf]
#   CPU=1 ollama_create.sh ...    # num_gpu 0: the model runs on the CPU only
set -eu
gguf=$(realpath "$1") name=$2
lora=${3:+$(realpath "$3")}
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
{
  echo "FROM $gguf"
  [ -n "$lora" ] && echo "ADAPTER $lora"
  echo "RENDERER gemma4"
  echo "PARSER gemma4"
  echo "PARAMETER temperature 0"
  echo "PARAMETER num_ctx 8192"
  [ -n "${CPU:-}" ] && echo "PARAMETER num_gpu 0"
} > "$T/Modelfile"
ollama create "$name" -f "$T/Modelfile"
