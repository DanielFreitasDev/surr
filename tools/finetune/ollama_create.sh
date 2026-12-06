#!/bin/bash
# Cria um modelo no Ollama a partir do GGUF do ajuste fino: o
# modelo-Q4_0-qat.gguf do merge_q4_0.py (Q4_0 oficial do Google com o ajuste
# somado na grade do QAT). O Ollama 0.40.19 recusa ADAPTER ("LoRA adapters are
# no longer supported"); o terceiro argumento fica para versões que aceitem.
# O formato de chat é o do gemma4 oficial (RENDERER e PARSER gemma4; o
# "gemma4" e o "gemma4-small" que o `ollama show` mostra são o mesmo
# renderizador, sem o bloco de raciocínio vazio). O contexto fica em 8192 no
# próprio modelo: o ditado de ~5 min não cabe em 4096 (ACHADOS §19), e a /v1
# ignora o num_ctx do pedido.
#
#   ollama_create.sh <modelo.gguf> <nome:etiqueta> [lora.gguf]
#   CPU=1 ollama_create.sh ...    # num_gpu 0: o modelo roda só na CPU
set -eu
gguf=$(realpath "$1") nome=$2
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
ollama create "$nome" -f "$T/Modelfile"
