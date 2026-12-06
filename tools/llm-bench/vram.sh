#!/bin/bash
# Video memory of each recommended model (alone) and of gemma4:12b alongside the transcription engine.
B=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$B/../.." && pwd)
U=http://127.0.0.1:11434
used() { nvidia-smi --query-gpu=memory.used --format=csv,noheader,nounits; }
load() { curl -s --noproxy '*' $U/v1/chat/completions -H 'Content-Type: application/json' \
  -d "{\"model\":\"$1\",\"max_tokens\":3,\"reasoning_effort\":\"none\",\"messages\":[{\"role\":\"user\",\"content\":\"oi\"}]}" > /dev/null; }
unload() { curl -s --noproxy '*' $U/api/generate -d "{\"model\":\"$1\",\"keep_alive\":0}" > /dev/null; sleep 3; }
base=$(used); echo "base (desktop): $base MiB"
for m in gemma4:12b-it-qat nemotron-3.5-bolt:e4b gemma4:e4b-it-qat ornith-1.5:9b; do
  load $m; sleep 1; echo "$m: +$(( $(used) - base )) MiB (context 4096)"; unload $m
done
# Local transcription on the GPU (Whisper Turbo Q8_0, the default) with gemma4:12b loaded
T=$(mktemp -d -p "$XDG_RUNTIME_DIR"); mkdir -p "$T/data/surr" "$T/config"
ln -s "$HOME/.local/share/surr/models" "$T/data/surr/models"
load gemma4:12b-it-qat; echo "gemma4:12b loaded: $(used) MiB in total"
( while sleep 0.2; do used; done ) > "$T/peak.txt" & sp=$!
t0=$(date +%s.%N)
XDG_DATA_HOME="$T/data" XDG_CONFIG_HOME="$T/config" "$R/build-dev/bin/surr" --transcribe "$R/tests/fixtures/audio/fleurs-ptbr-1.wav" --provider local > "$T/output.txt" 2> "$T/error.txt"
rc=$?; kill $sp
echo "local transcription with the LLM on the GPU: rc=$rc in $(echo "$(date +%s.%N) - $t0" | bc) s, peak $(sort -n "$T/peak.txt" | tail -1) MiB of 12288; $(wc -w < "$T/output.txt") words"
grep -i -E "accelerator|vulkan|cpu|gpu|error|fail" "$T/error.txt" | head -5
unload gemma4:12b-it-qat; rm -rf "$T"
