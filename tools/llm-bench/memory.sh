#!/bin/bash
# 1) Memória de vídeo dos modelos da tabela que faltavam; 2) quem pensa por padrão;
# 3) RAM real (RSS) dos modelos na CPU, no segundo Ollama só CPU (porta 11435).
B=$(cd "$(dirname "$0")" && pwd)
G=http://127.0.0.1:11434; C=http://127.0.0.1:11435
used() { nvidia-smi --query-gpu=memory.used --format=csv,noheader,nounits; }
load() { curl -s --noproxy '*' $1/v1/chat/completions -H 'Content-Type: application/json' \
  -d "{\"model\":\"$2\",\"max_tokens\":3,\"reasoning_effort\":\"none\",\"messages\":[{\"role\":\"user\",\"content\":\"oi\"}]}" > /dev/null; }
unload() { curl -s --noproxy '*' $1/api/generate -d "{\"model\":\"$2\",\"keep_alive\":0}" > /dev/null; sleep 3; }
echo "## memória de vídeo, contexto 4096 (base $(used) MiB)"
base=$(used)
for m in mimo-v2.6:9b ministral-3:8b qwen3.5:4b-q4_K_M gemma4:e2b-it-qat; do
  load $G $m; sleep 1; echo "$m: +$(( $(used) - base )) MiB"; unload $G $m
done
echo "## raciocínio por padrão (sonda direta na /v1, modelo já carregado)"
for m in qwen3:4b nemotron-3-nano:4b granite4.2:3b granite4.2:8b ministral-3:8b mimo-v2.6:9b ornith-1.5:9b gemma4:e4b-it-qat qwen3.5:9b-q4_K_M; do
  load $G $m; echo "=== $m"; python3 -I $B/think_probe2.py $G/v1 $m 2>&1 | grep -E "^(padrão|reasoning)"; unload $G $m
done
echo "## RAM na CPU (RSS do processo que roda o modelo, depois de um ditado do conjunto)"
$B/ollama-cpu.sh > /dev/null || exit 1
sp=$(cat $B/out/ollama-cpu.pid)
for m in nemotron-3.5-bolt:e4b gemma4:e4b-it-qat gemma4:12b-it-qat; do
  load $C $m
  python3 -I -c 'import json,sys; print(json.dumps({"model":sys.argv[2],"max_tokens":200,"reasoning_effort":"none","temperature":0,"messages":[{"role":"system","content":open(sys.argv[1],encoding="utf-8").read()},{"role":"user","content":"<transcricao>\neu tentei mais não consegui abrir o arquivo\n</transcricao>"}]}))' "$B/dictation_prompt.txt" $m \
    | curl -s --noproxy '*' $C/v1/chat/completions -H 'Content-Type: application/json' -d @- > /dev/null
  for k in $(pgrep -P $sp); do
    r=$(awk '/^VmRSS/{print $2}' /proc/$k/status 2>/dev/null)
    a=$(awk '/^RssAnon/{print $2}' /proc/$k/status 2>/dev/null)
    f=$(awk '/^RssFile/{print $2}' /proc/$k/status 2>/dev/null)
    [ -n "$r" ] && echo "$m: processo $k ($(cat /proc/$k/comm)) RSS $((r/1024)) MiB (anônima $((a/1024)), arquivo $((f/1024)))"
  done
  curl -s --noproxy '*' $C/api/ps | python3 -I -c 'import json,sys; [print("   ollama ps:", x["name"], round(x["size"]/1e9,1), "GB") for x in json.load(sys.stdin)["models"]]'
  unload $C $m
done
kill $sp; echo "fim"
