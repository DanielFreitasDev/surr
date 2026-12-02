#!/usr/bin/env bash
#
# confere-ollama.sh — prova que o surr-ditado-e2b responde igual pelo
# Modelfile (a receita medida, com o RENDERER gemma4 do Ollama) e pelos
# arquivos `template`, `system` e `params` da página do Hugging Face, que é o
# que o `ollama run hf.co/…` e o botão "Use this model → Ollama" usam.
#
#   tools/ajuste-fino/publicacao/confere-ollama.sh [--hf <conta/repo>]
#       [--gguf <arquivo>] [--bin <pasta dos binários>] [--porta <n>]
#
# Sem --hf, o modelo B nasce dos arquivos desta pasta (antes de publicar);
# com --hf, do `ollama pull hf.co/<conta/repo>` (o que está publicado).
#
# Num Ollama temporário, só no processador (porta própria, pasta de modelos
# nova, nada do Ollama do usuário):
#   1. cria A pelo Modelfile desta pasta e B pelos arquivos do Hugging Face;
#   2. roda os 129 casos (tools/eval/ditado.json, ditado-dev.json e
#      pos-processamento.json; o ditado-teste.json fica de fora: só se mede
#      no candidato final, uma vez) em A, de novo em A (controle: o processador
#      dá o mesmo resultado duas vezes?) e em B, reiniciando o Ollama antes de
#      cada rodada, para o cache de prompt começar vazio nas três;
#   3. compara as respostas e o número de tokens de cada prompt (do log do
#      llama-server). Sai 0 só se B for igual a A em tudo.
set -u

RAIZ=$(cd "$(dirname "$0")/../../.." && pwd)
PUB="$RAIZ/tools/ajuste-fino/publicacao"
HF=""
GGUF="$HOME/surr-modelos/surr-ditado-e2b/surr-ditado-e2b-Q4_0.gguf"
BIN="$RAIZ/build-dev/bin"
PORTA=11501
while [ $# -gt 0 ]; do
    case "$1" in
        --hf) HF=$2; shift ;;
        --gguf) GGUF=$2; shift ;;
        --bin) BIN=$2; shift ;;
        --porta) PORTA=$2; shift ;;
        *) echo "opção desconhecida: $1"; exit 2 ;;
    esac
    shift
done
[ -f "$GGUF" ] || { echo "GGUF não encontrado: $GGUF"; exit 2; }
PROBE="$BIN/surr-probe-llm"
[ -x "$PROBE" ] || { echo "surr-probe-llm não encontrado em $BIN"; exit 2; }

# Em disco, não no /tmp (tmpfs): o Ollama guarda uma cópia de 3,3 GB.
mkdir -p "$HOME/.cache"
TMP=$(mktemp -d "$HOME/.cache/surr-confere-ollama.XXXXXX")
PID=""
para() { [ -n "$PID" ] && kill "$PID" 2>/dev/null && wait "$PID" 2>/dev/null; PID=""; }
trap 'para; rm -rf "$TMP"' EXIT
export OLLAMA_HOST="127.0.0.1:$PORTA"
sobe() {
    OLLAMA_MODELS="$TMP/modelos" OLLAMA_NOPRUNE=1 CUDA_VISIBLE_DEVICES="" HIP_VISIBLE_DEVICES="" \
        GGML_VK_VISIBLE_DEVICES="" ollama serve >> "$TMP/ollama.log" 2>&1 &
    PID=$!
    for _ in $(seq 1 100); do
        curl -s --max-time 1 "http://$OLLAMA_HOST/api/version" > /dev/null && return 0
        sleep 0.2
    done
    echo "o Ollama temporário não subiu"; tail -5 "$TMP/ollama.log"; exit 1
}
sobe

# --- 1. os dois modelos ---------------------------------------------------------
mkdir -p "$TMP/receita"
ln -s "$GGUF" "$TMP/receita/surr-ditado-e2b-Q4_0.gguf"
cp "$PUB/Modelfile" "$TMP/receita/Modelfile"
(cd "$TMP/receita" && ollama create surr-ditado:receita -f Modelfile > /dev/null) || { echo "ollama create falhou"; exit 1; }
if [ -n "$HF" ]; then
    B="hf.co/$HF"
    ollama pull "$B" > "$TMP/pull.log" 2>&1 || { echo "ollama pull falhou"; tail -3 "$TMP/pull.log"; exit 1; }
else
    B="surr-ditado:pagina"
    SHA=$(sha256sum "$GGUF" | cut -d' ' -f1)
    python3 -I - "$PUB" "$SHA" "$B" > "$TMP/create.json" <<'EOF'
import json, pathlib, sys
pub, sha, nome = pathlib.Path(sys.argv[1]), sys.argv[2], sys.argv[3]
print(json.dumps({"model": nome, "files": {"surr-ditado-e2b-Q4_0.gguf": "sha256:" + sha},
                  "template": (pub / "template").read_text(encoding="utf-8"),
                  "system": (pub / "system").read_text(encoding="utf-8"),
                  "parameters": json.loads((pub / "params").read_text(encoding="utf-8")), "stream": False}))
EOF
    curl -s --max-time 300 "http://$OLLAMA_HOST/api/create" -d @"$TMP/create.json" | grep -q success \
        || { echo "/api/create falhou"; exit 1; }
fi
echo "== receitas (sem o FROM)"
for m in surr-ditado:receita "$B"; do
    echo "-- $m"; ollama show --modelfile "$m" | grep -v -E "^#|^FROM|^$" | cut -c1-100 | head -14
done

# --- 2. as três rodadas -------------------------------------------------------------
export XDG_CONFIG_HOME="$TMP/config" XDG_DATA_HOME="$TMP/data"
rodada() {  # rodada <rótulo> <modelo>
    para; sobe
    local antes; antes=$(grep -c "task.n_tokens" "$TMP/ollama.log")
    for f in ditado ditado-dev pos-processamento; do
        "$PROBE" --provider ollama --base "http://$OLLAMA_HOST/v1" --model "$2" \
            --eval "$RAIZ/tools/eval/$f.json" --mostrar --timeout 120 >> "$TMP/$1.txt" 2>&1
    done
    grep "task.n_tokens" "$TMP/ollama.log" | tail -n +"$((antes + 1))" | sed -E 's/.*task.n_tokens = ([0-9]+).*/\1/' > "$TMP/$1.tokens"
    # O que muda de uma rodada para outra sem mudar a resposta: a latência, o
    # alinhamento da coluna dela (que depende do número de dígitos) e o nome.
    sed -E -e 's/[0-9]+ ms/N ms/g' -e 's/[[:space:]]+/ /g' -e "s#$2#MODELO#g" "$TMP/$1.txt" > "$TMP/$1.norm"
    echo "$1: $(grep -c . "$TMP/$1.tokens") pedidos; $(grep -E "^casos:" "$TMP/$1.txt" | sed -E 's/ · latência.*//' | tr '\n' ';')"
}
rodada A1 surr-ditado:receita
rodada A2 surr-ditado:receita
rodada B "$B"

# --- 3. comparação ----------------------------------------------------------------
falhas=0
confere() { if cmp -s "$2" "$3"; then echo "igual: $1"; else echo "DIFERENTE: $1"; diff "$2" "$3" | head -20; falhas=$((falhas + 1)); fi; }
SAIDA="${CONFERE_SAIDA:-}"
[ -n "$SAIDA" ] && mkdir -p "$SAIDA" && cp "$TMP"/*.txt "$TMP"/*.tokens "$SAIDA"/
echo "== controle (A1 contra A2)"
cmp -s "$TMP/A1.norm" "$TMP/A2.norm" && echo "igual: o processador repete as respostas" || echo "atenção: A1 e A2 diferem; a comparação abaixo perde força"
echo "== modelo B contra a receita medida"
confere "tokens de cada prompt" "$TMP/A1.tokens" "$TMP/B.tokens"
confere "respostas dos 129 casos" "$TMP/A1.norm" "$TMP/B.norm"

# --- 4. os comandos que a página ensina (só com --hf) ------------------------------
if [ -n "$HF" ]; then
    echo "== os comandos da página (sem mensagem de sistema: vale o system do repositório)"
    para; sobe
    FALA="o orçamento ficou em mil e quinhentos reais"
    R1=$(ollama run "$B" "<transcricao>
$FALA
</transcricao>" 2>/dev/null)
    R2=$(curl -s --max-time 120 "http://$OLLAMA_HOST/v1/chat/completions" -d "$(python3 -I -c '
import json, sys
print(json.dumps({"model": sys.argv[1], "temperature": 0, "messages": [
    {"role": "user", "content": "<transcricao>\n%s\n</transcricao>" % sys.argv[2]}]}))' "$B" "$FALA")" \
        | python3 -I -c 'import json, sys; print(json.load(sys.stdin)["choices"][0]["message"]["content"])')
    echo "ollama run: $R1"
    echo "curl /v1:   $R2"
    [ "$R1" = "O orçamento ficou em R\$ 1.500." ] && [ "$R2" = "$R1" ] && echo "igual: os dois comandos dão o texto limpo" \
        || { echo "DIFERENTE: os comandos da página"; falhas=$((falhas + 1)); }
fi
[ "$falhas" -eq 0 ]
