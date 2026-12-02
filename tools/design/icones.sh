#!/usr/bin/env bash
#
# icones.sh — folha do ícone do aplicativo e dos ícones da bandeja nos tamanhos
# em que o Plasma os pede (16, 22, 24, 32 e 48), nos dois temas, carregados
# como o Plasma carrega: pelo tema de plataforma do KDE, que escolhe o arquivo
# do tamanho (hicolor/<N>x<N>) e pinta as classes ColorScheme-*.
#
#   tools/design/icones.sh <pasta> [--fonte DIR] [--escala N]
#
# --fonte: a árvore de onde sai o data/icons (padrão: este repositório; o
# retrato do "antes" passa a árvore congelada). Grava na <pasta>
# icones-tema-claro.png e icones-tema-escuro.png.
#
# Tudo em XDG temporário: XDG_DATA_HOME também, senão o ícone instalado na
# máquina (pacote ou ~/.local) vence o da árvore. Nada da sessão é lido nem
# gravado.

set -u -o pipefail

uso() { echo "uso: icones.sh <pasta> [--fonte DIR] [--escala N]"; exit 2; }
[ $# -ge 1 ] || uso
SAIDA="$1"
shift
RAIZ="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
FONTE="$RAIZ"
ESCALA=1
while [ $# -gt 0 ]; do
    case "$1" in
        --fonte) FONTE="$2"; shift 2 ;;
        --escala) ESCALA="$2"; shift 2 ;;
        *) uso ;;
    esac
done
mkdir -p "$SAIDA"
SAIDA="$(cd "$SAIDA" && pwd)"
TMP="$(mktemp -d "${XDG_RUNTIME_DIR:-/tmp}/icones.XXXXXX")"

# Os ícones da árvore, onde o tema hicolor os procura.
DADOS="$TMP/dados"
mkdir -p "$DADOS/icons/hicolor/scalable/apps"
cp "$FONTE/data/icons/br.com.cepify.Surr.svg" "$DADOS/icons/hicolor/scalable/apps/"
for d in "$FONTE"/data/icons/*x*/; do
    [ -d "$d" ] || continue
    n="$(basename "$d")"
    mkdir -p "$DADOS/icons/hicolor/$n/apps"
    cp "$d"br.com.cepify.Surr.svg "$DADOS/icons/hicolor/$n/apps/"
done

rc=0
for esquema in BreezeLight BreezeDark; do
    cfg="$TMP/cfg-$esquema"
    mkdir -p "$cfg" "$TMP/cache-$esquema"
    cp "/usr/share/color-schemes/$esquema.colors" "$cfg/kdeglobals"
    printf '\n[General]\nColorScheme=%s\n' "$esquema" >> "$cfg/kdeglobals"
    (cd "$SAIDA" && timeout 120 xvfb-run -a -s "-screen 0 1920x1200x24" env \
        QT_QPA_PLATFORM=xcb QT_QPA_PLATFORMTHEME=kde QT_SCALE_FACTOR="$ESCALA" \
        XDG_CONFIG_HOME="$cfg" XDG_CACHE_HOME="$TMP/cache-$esquema" \
        XDG_DATA_HOME="$DADOS" XDG_DATA_DIRS="$DADOS:/usr/local/share:/usr/share" \
        /usr/lib/qt6/bin/qmltestrunner -input "$RAIZ/tools/design/tst_icones.qml") \
        > "$TMP/$esquema.log" 2>&1 || { rc=1; cat "$TMP/$esquema.log"; }
done
exit $rc
