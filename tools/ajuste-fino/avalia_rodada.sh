#!/bin/bash
# Avalia um adaptador do treino pelos dois caminhos que importam, na CPU:
#   1. o adaptador em tempo de execução sobre o Q4_0 oficial (llama-server
#      --lora): a referência de qualidade;
#   2. o Q4_0 com o ajuste gravado pelo mescla_q4_0.py: o GGUF que o Ollama
#      aceita.
#
#   avalia_rodada.sh <adaptador> <rótulo> [conjunto.json...]
#
# Sem conjuntos, mede ditado, ditado-dev e pos-processamento (o ditado-teste
# fica para a medição final). SO_LORA=1 pula o passo 2 (para comparar
# checkpoints). Saídas: gguf/<rótulo>/ e tools/ajuste-fino/out/<rótulo>-*.
set -eu
B=$(cd "$(dirname "$0")" && pwd)
D=${BASE_AJUSTE:-$HOME/.local/share/surr-ajuste-fino}
adaptador=$1 rotulo=$2
shift 2
conjuntos=("$@")
[ ${#conjuntos[@]} -eq 0 ] && conjuntos=("$B/../eval/ditado.json" "$B/../eval/ditado-dev.json" \
  "$B/../eval/pos-processamento.json")
saida=$D/gguf/$rotulo
oficial=$D/gguf/base/gemma4-e2b-qat/gemma-4-E2B_q4_0-it.gguf
"$D/venv/bin/python" "$B/exporta.py" --adaptador "$adaptador" --saida "$saida"
LORA=$saida/lora-f16.gguf "$B/mede_gguf.sh" cpu "$oficial" "$rotulo-lora-cpu" "${conjuntos[@]}"
if [ "${SO_LORA:-0}" != 1 ]; then
  "$D/venv/bin/python" "$B/mescla_q4_0.py" --adaptador "$adaptador" --saida "$saida/modelo-Q4_0-qat.gguf"
  "$B/mede_gguf.sh" cpu "$saida/modelo-Q4_0-qat.gguf" "$rotulo-q4qat-cpu" "${conjuntos[@]}"
fi
