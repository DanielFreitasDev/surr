#!/bin/bash
# Medição final de um GGUF do ajuste fino pelo método da bancada
# (tools/llm-bench, ACHADOS §19): Ollama 0.40.19 na GPU (o serviço) e num
# segundo Ollama só CPU (porta 11435, ollama-cpu.sh); 2 rodadas dos 53 casos e
# 1 dos 26 com o run.sh, o mesmo "t0" injetado da campanha, ditado longo,
# carga fria na CPU, memória de vídeo e RAM. Os rótulos seguem os da bancada,
# com o modelo "surr-ditado-e2b"; as saídas vão para tools/llm-bench/out/.
#
#   final.sh <modelo-Q4_0-qat.gguf> [nome no Ollama, padrão surr-ditado:e2b]
#
# O run.sh descarrega todo modelo do serviço (a chamada fria mede só carregar
# + prompt); no fim, o gemma4:12b-it-qat volta para a placa, como o Daniel usa.
set -u
B=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$B/../.." && pwd)
BL=$REPO/tools/llm-bench
E=$REPO/tools/eval
# O caminho do GGUF se resolve antes do `cd "$REPO"`: relativo, ele deixava de
# existir, a criação no Ollama falhava e o resto media um modelo inexistente
# (todo pedido voltava "model not found"; aconteceu em 2026-12-02).
gguf=$(realpath -e "$1") || exit 1
nome=${2:-surr-ditado:e2b}
rot=surr-ditado-e2b
T0='{"reasoning_effort":"none","temperature":0,"presence_penalty":0}'
G=http://127.0.0.1:11434 C=http://127.0.0.1:11435
used() { nvidia-smi --query-gpu=memory.used --format=csv,noheader,nounits; }
descarrega() {
  for m in $(curl -s --noproxy '*' "$1/api/ps" | python3 -I -c 'import json,sys; print(" ".join(x["name"] for x in json.load(sys.stdin)["models"]))'); do
    curl -s --noproxy '*' "$1/api/generate" -d "{\"model\":\"$m\",\"keep_alive\":0}" > /dev/null
  done
  sleep 3
}
cd "$REPO"
echo "== $(date +%T) importa $gguf como $nome"
if ! saida=$("$B/ollama_create.sh" "$gguf" "$nome" 2>&1); then
  printf '%s\n' "$saida" | tail -5
  echo "falhou ao criar $nome no Ollama; nada foi medido"
  exit 1
fi
printf '%s\n' "$saida" | tail -1

echo "== $(date +%T) GPU (serviço)"
"$BL/run.sh" gpu-o40-t0-$rot ollama $G "$nome" "$T0" "$E/dictation.json" 2
"$BL/run.sh" pos-gpu-o40-t0-$rot ollama $G "$nome" "$T0" "$E/post-processing.json" 1
"$BL/long.sh" longo-ctx8192-$rot $G "$nome" '{}'
"$B/measure_ollama.sh" "$nome" $rot-gpu "$E/dictation-dev.json" "$E/dictation-test.json"
descarrega $G
base=$(used)
curl -s --noproxy '*' $G/api/generate -d "{\"model\":\"$nome\",\"prompt\":\"oi\",\"stream\":false,\"options\":{\"num_predict\":1}}" > /dev/null
echo "memória de vídeo: base $base MiB, com o modelo $(used) MiB (+$(( $(used) - base )) MiB)"
ollama ps | tail -n +2
descarrega $G

echo "== $(date +%T) CPU (segundo Ollama, porta 11435)"
"$BL/ollama-cpu.sh" > /dev/null || exit 1
sp=$(cat "$BL/out/ollama-cpu.pid")
"$BL/run.sh" cpu-o40-t0-$rot ollama $C "$nome" "$T0" "$E/dictation.json" 2
"$BL/run.sh" pos-cpu-o40-t0-$rot ollama $C "$nome" "$T0" "$E/post-processing.json" 1
"$BL/long.sh" longo-cpu-$rot $C "$nome" '{}'
for k in $(pgrep -P "$sp"); do
  r=$(awk '/^VmRSS/{print $2}' /proc/$k/status 2>/dev/null)
  a=$(awk '/^RssAnon/{print $2}' /proc/$k/status 2>/dev/null)
  f=$(awk '/^RssFile/{print $2}' /proc/$k/status 2>/dev/null)
  [ -n "$r" ] && echo "RAM na CPU: processo $(cat /proc/$k/comm) RSS $((r/1024)) MiB (anônima $((a/1024)), arquivo $((f/1024)))"
done
OLLAMA_HOST=127.0.0.1:11435 ollama ps | tail -n +2
"$BL/cold-cpu.sh" frio-cpu-$rot "$nome"
kill "$sp"

echo "== $(date +%T) devolve o gemma4:12b-it-qat à placa"
curl -s --noproxy '*' $G/api/generate -d '{"model":"gemma4:12b-it-qat","keep_alive":-1}' > /dev/null
ollama ps | tail -n +2
echo "== $(date +%T) fim"
