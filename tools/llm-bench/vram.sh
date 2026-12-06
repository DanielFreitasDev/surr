#!/bin/bash
# Memória de vídeo de cada recomendado (sozinho) e do gemma4:12b junto do motor de transcrição.
B=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$B/../.." && pwd)
U=http://127.0.0.1:11434
used() { nvidia-smi --query-gpu=memory.used --format=csv,noheader,nounits; }
load() { curl -s --noproxy '*' $U/v1/chat/completions -H 'Content-Type: application/json' \
  -d "{\"model\":\"$1\",\"max_tokens\":3,\"reasoning_effort\":\"none\",\"messages\":[{\"role\":\"user\",\"content\":\"oi\"}]}" > /dev/null; }
unload() { curl -s --noproxy '*' $U/api/generate -d "{\"model\":\"$1\",\"keep_alive\":0}" > /dev/null; sleep 3; }
base=$(used); echo "base (área de trabalho): $base MiB"
for m in gemma4:12b-it-qat nemotron-3.5-bolt:e4b gemma4:e4b-it-qat ornith-1.5:9b; do
  load $m; sleep 1; echo "$m: +$(( $(used) - base )) MiB (contexto 4096)"; unload $m
done
# Transcrição local na GPU (Whisper Turbo Q8_0, o padrão) com o gemma4:12b carregado
T=$(mktemp -d -p "$XDG_RUNTIME_DIR"); mkdir -p "$T/data/surr" "$T/config"
ln -s "$HOME/.local/share/surr/models" "$T/data/surr/models"
load gemma4:12b-it-qat; echo "gemma4:12b carregado: $(used) MiB no total"
( while sleep 0.2; do used; done ) > "$T/pico.txt" & sp=$!
t0=$(date +%s.%N)
XDG_DATA_HOME="$T/data" XDG_CONFIG_HOME="$T/config" "$R/build-dev/bin/surr" --transcribe "$R/tests/fixtures/audio/fleurs-ptbr-1.wav" --provider local > "$T/saida.txt" 2> "$T/erro.txt"
rc=$?; kill $sp
echo "transcrição local com o LLM na GPU: rc=$rc em $(echo "$(date +%s.%N) - $t0" | bc) s, pico $(sort -n "$T/pico.txt" | tail -1) MiB de 12288; $(wc -w < "$T/saida.txt") palavras"
grep -i -E "acelerador|vulkan|cpu|gpu|erro|falh" "$T/erro.txt" | head -5
unload gemma4:12b-it-qat; rm -rf "$T"
