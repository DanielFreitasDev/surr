#!/usr/bin/env bash
#
# readme.sh — gera as imagens do README (docs/assets) a partir de um build,
# na escala 2 e com os dois temas, dentro do KWin aninhado (nada aparece na
# tela, nada da sessão é lido nem gravado):
#
#   tools/design/readme.sh <pasta> [--binario build-dev/bin/surr-snapshot]
#
# Grava na <pasta>:
# - capsula-estados.png: a Clássica gravando, transcrevendo e pronta, no tema
#   escuro e no claro (tools/design/tst_readme.qml);
# - capsulas.png: os dez estilos, o escuro à esquerda e o claro à direita;
# - configuracoes.png, capsula-pagina.png e historico.png: a janela de
#   Configurações (surr-snapshot --exemplos, dados inventados) com a sombra e
#   o desfoque do KWin, sobre o palco, num cartão de cantos redondos;
# - janelas/: as três páginas nos dois temas (as que o README não usa ficam
#   para comparar) e cru/: as fotos inteiras.
#
# Olhe as imagens antes de copiá-las para docs/assets/. Por que assim
# (PLANO da F6.2): o texto sai em tons de cinza, porque a saída virtual do
# KWin não informa subpixel (o README é visto em qualquer tela); a cápsula sai
# com fundo transparente, tirado de duas fotos (sobre preto e sobre branco), e
# assenta no GitHub claro e no escuro; a janela leva o próprio palco, porque a
# barra lateral é translúcida e, sem fundo, mostraria a página do GitHub.

set -u -o pipefail

RAIZ="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
ESCALA=2
# A tela lógica do KWin aninhado e a janela (o tamanho padrão do
# surr-snapshot): o KWin põe a janela nova no centro.
TELA_L=1400
TELA_A=900
JANELA_L=980
JANELA_A=700
# Folga do cartão em volta da janela, em pixels lógicos: a sombra do degrau
# "window" (Brand.js) vai a 56 px, e 10 px mais para baixo.
MARGEM_LADO=56
MARGEM_TOPO=48
MARGEM_BASE=68
# Arquivo do README, página do surr-snapshot e tema de cada imagem da janela:
# os temas se alternam, para os dois aparecerem e a vizinha contrastar.
JANELAS=(
    "configuracoes modelos escuro"
    "capsula-pagina capsula claro"
    "historico historico escuro"
)

# ---- Roteiro de dentro do KWin aninhado: palco, janela, foto --------------
if [ "${1:-}" = "--dentro" ]; then
    FOTO="$2" BIN="$3" PAGINA="$4" TEMA="$5"
    INST="$XDG_RUNTIME_DIR/instantaneo"
    mkdir -p "$INST"
    /usr/lib/qt6/bin/qmltestrunner -input "$RAIZ/tools/design/papel_de_parede.qml" \
        "Papel::test_palco_$TEMA" > "$XDG_RUNTIME_DIR/papel.log" 2>&1 &
    PAPEL=$!
    sleep 1.5
    # --segurar: a janela fica na tela depois da foto dela, para o KWin
    # fotografar a tela com a sombra e o desfoque.
    "$BIN" "$INST" --tema "$TEMA" --paginas "$PAGINA" --exemplos --sem-aviso --atalho Pause \
        --segurar 10000 > "$XDG_RUNTIME_DIR/instantaneo.log" 2>&1 &
    JANELA=$!
    for _ in $(seq 1 300); do
        compgen -G "$INST/*.png" > /dev/null && break
        sleep 0.1
    done
    rc=1
    if compgen -G "$INST/*.png" > /dev/null; then
        # A foto da própria janela já saiu; mais um instante para o arquivo
        # fechar e o quadro chegar ao KWin.
        sleep 0.8
        $KN_CAPTURA "$FOTO" && rc=0
        cp "$(compgen -G "$INST/*.png" | head -1)" "${FOTO%.png}-janela.png"
    else
        echo "a janela não se fotografou:"
        cat "$XDG_RUNTIME_DIR/instantaneo.log"
    fi
    kill "$JANELA" "$PAPEL" 2>/dev/null
    wait "$JANELA" "$PAPEL" 2>/dev/null
    exit $rc
fi

if [ "${1:-}" = "--dentro-capsula" ]; then
    cd "$2" && /usr/lib/qt6/bin/qmltestrunner -input "$RAIZ/tools/design/tst_readme.qml"
    exit $?
fi

# ---- Fora: monta as imagens ------------------------------------------------
uso() { echo "uso: readme.sh <pasta> [--binario build-dev/bin/surr-snapshot]"; exit 2; }
[ $# -ge 1 ] || uso
SAIDA="$1"
shift
BIN="$RAIZ/build-dev/bin/surr-snapshot"
while [ $# -gt 0 ]; do
    case "$1" in
        --binario) BIN="$2"; shift 2 ;;
        *) uso ;;
    esac
done
[ -x "$BIN" ] || { echo "sem o surr-snapshot em $BIN (compile o build-dev)"; exit 2; }
BIN="$(cd "$(dirname "$BIN")" && pwd)/$(basename "$BIN")"
mkdir -p "$SAIDA/cru" "$SAIDA/janelas"
SAIDA="$(cd "$SAIDA" && pwd)"
PY="python3 -I $RAIZ/tools/design/readme.py"
falhas=0

echo "== cápsula"
if timeout 300 "$RAIZ/tools/design/kwin-aninhado.sh" --escala "$ESCALA" --tamanho "${TELA_L}x1500" -- \
    "$0" --dentro-capsula "$SAIDA/cru" > "$SAIDA/cru/capsula.log" 2>&1; then
    $PY fundo "$SAIDA/cru/capsula-estados-sobre-preto.png" "$SAIDA/cru/capsula-estados-sobre-branco.png" \
        "$SAIDA/capsula-estados.png" || falhas=$((falhas + 1))
    $PY fundo "$SAIDA/cru/capsulas-sobre-preto.png" "$SAIDA/cru/capsulas-sobre-branco.png" \
        "$SAIDA/capsulas.png" || falhas=$((falhas + 1))
else
    echo "a cena da cápsula falhou:"
    tail -20 "$SAIDA/cru/capsula.log"
    falhas=$((falhas + 1))
fi

# Onde a janela cai na foto (pixels da foto) e o recorte do cartão.
JX=$(( (TELA_L - JANELA_L) / 2 * ESCALA ))
JY=$(( (TELA_A - JANELA_A) / 2 * ESCALA ))
CX=$(( JX - MARGEM_LADO * ESCALA ))
CY=$(( JY - MARGEM_TOPO * ESCALA ))
CL=$(( (JANELA_L + 2 * MARGEM_LADO) * ESCALA ))
CA=$(( (JANELA_A + MARGEM_TOPO + MARGEM_BASE) * ESCALA ))

for pagina in modelos capsula historico; do
    for tema in escuro claro; do
        echo "== janela: $pagina, tema $tema"
        foto="$SAIDA/cru/$pagina-$tema.png"
        if timeout 120 "$RAIZ/tools/design/kwin-aninhado.sh" --escala "$ESCALA" --tamanho "${TELA_L}x${TELA_A}" -- \
            "$0" --dentro "$foto" "$BIN" "$pagina" "$tema" > "${foto%.png}.log" 2>&1 \
            && $PY confere "$foto" "${foto%.png}-janela.png" "$JX" "$JY" \
            && $PY cartao "$foto" "$SAIDA/janelas/$pagina-$tema.png" "$CX" "$CY" "$CL" "$CA" "$tema" "$ESCALA"; then
            :
        else
            echo "falhou: $pagina, tema $tema (registro em ${foto%.png}.log)"
            falhas=$((falhas + 1))
        fi
    done
done

for linha in "${JANELAS[@]}"; do
    read -r nome pagina tema <<< "$linha"
    cp "$SAIDA/janelas/$pagina-$tema.png" "$SAIDA/$nome.png" 2>/dev/null || falhas=$((falhas + 1))
done

echo
if [ "$falhas" -gt 0 ]; then
    echo "FALHOU: $falhas parte(s)"
    exit 1
fi
echo "imagens em $SAIDA (olhe antes de copiar para docs/assets/)"
