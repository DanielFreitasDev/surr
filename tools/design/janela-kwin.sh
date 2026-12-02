#!/usr/bin/env bash
#
# janela-kwin.sh — roteiro para o kwin-aninhado.sh: abre a janela de
# Configurações de um build num tema, sobre um papel de parede, e salva a tela
# do KWin aninhado. É a única foto que mostra o que o compositor desenha em
# volta da janela: a sombra (KWindowShadow) e o desfoque da barra lateral.
#
#   tools/design/kwin-aninhado.sh [--escala 2] -- tools/design/janela-kwin.sh \
#       <saida.png> <claro|escuro> [--binario B] [--pagina P] \
#       [--papel claro|escuro|movimentado] [--trocar-tema <saida2.png>]
#
# --trocar-tema: depois da primeira foto, troca o tema ao vivo (o outro dos
# dois) como o painel de cores do Plasma faz: grava o esquema no kdeglobals
# e emite KGlobalSettings.notifyChange(PaletteChanged). Tira a segunda foto.
#
# O tema entra por um kdeglobals com o esquema de cores no XDG temporário do
# KWin aninhado, como no surr-snapshot. A janela fala com um barramento D-Bus
# só dela, sem ativação de serviços: recebe o aviso de troca de tema, mas não
# acorda KWallet, portal nem daemon (chamadas a eles falham na hora). Sombra e
# desfoque não dependem disso: vão pelo Wayland.

set -u -o pipefail

uso() { echo "uso: janela-kwin.sh <saida.png> <claro|escuro> [--binario B] [--pagina P] [--papel claro|escuro|movimentado] [--trocar-tema saida2.png]"; exit 2; }
[ $# -ge 2 ] || uso
SAIDA="$1"
TEMA="$2"
shift 2
RAIZ="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BIN="$RAIZ/build-dev/bin/surr"
PAGINA=transcricao
PAPEL="$TEMA"
TROCA=""
while [ $# -gt 0 ]; do
    case "$1" in
        --binario) BIN="$2"; shift 2 ;;
        --pagina) PAGINA="$2"; shift 2 ;;
        --papel) PAPEL="$2"; shift 2 ;;
        --trocar-tema) TROCA="$2"; shift 2 ;;
        *) uso ;;
    esac
done
[ -n "${KN_CAPTURA:-}" ] || { echo "rode dentro do kwin-aninhado.sh"; exit 2; }

esquema() {
    local nome=BreezeLight
    [ "$1" = escuro ] && nome=BreezeDark
    cp "/usr/share/color-schemes/$nome.colors" "$XDG_CONFIG_HOME/kdeglobals"
    printf '\n[General]\nColorScheme=%s\n' "$nome" >> "$XDG_CONFIG_HOME/kdeglobals"
}
esquema "$TEMA"
export QT_QPA_PLATFORMTHEME=kde

# Barramento da janela: sem <servicedir>, nada é ativado sob demanda.
cat > "$XDG_RUNTIME_DIR/bus-janela.conf" <<EOF
<!DOCTYPE busconfig PUBLIC "-//freedesktop//DTD D-Bus Bus Configuration 1.0//EN"
 "http://www.freedesktop.org/standards/dbus/1.0/busconfig.dtd">
<busconfig>
  <type>session</type>
  <listen>unix:path=$XDG_RUNTIME_DIR/bus-janela</listen>
  <auth>EXTERNAL</auth>
  <policy context="default">
    <allow send_destination="*" eavesdrop="true"/>
    <allow eavesdrop="true"/>
    <allow own="*"/>
  </policy>
</busconfig>
EOF
dbus-daemon --config-file="$XDG_RUNTIME_DIR/bus-janela.conf" --nofork > "$XDG_RUNTIME_DIR/bus.log" 2>&1 &
PID_BUS=$!
for _ in $(seq 1 50); do
    [ -S "$XDG_RUNTIME_DIR/bus-janela" ] && break
    sleep 0.1
done
BARRAMENTO="unix:path=$XDG_RUNTIME_DIR/bus-janela"

/usr/lib/qt6/bin/qmltestrunner -input "$RAIZ/tools/design/papel_de_parede.qml" "Papel::test_$PAPEL" \
    > "$XDG_RUNTIME_DIR/papel.log" 2>&1 &
PID_PAPEL=$!
sleep 1.5

DBUS_SESSION_BUS_ADDRESS="$BARRAMENTO" "$BIN" --settings --page "$PAGINA" > "$XDG_RUNTIME_DIR/janela.log" 2>&1 &
PID_JANELA=$!
sleep 4

mkdir -p "$(dirname "$SAIDA")"
$KN_CAPTURA "$SAIDA"
rc=$?

if [ $rc -eq 0 ] && [ -n "$TROCA" ]; then
    OUTRO=escuro
    [ "$TEMA" = escuro ] && OUTRO=claro
    esquema "$OUTRO"
    DBUS_SESSION_BUS_ADDRESS="$BARRAMENTO" dbus-send --session --type=signal /KGlobalSettings \
        org.kde.KGlobalSettings.notifyChange int32:0 int32:0
    sleep 2.5
    mkdir -p "$(dirname "$TROCA")"
    $KN_CAPTURA "$TROCA"
    rc=$?
fi

kill "$PID_JANELA" "$PID_PAPEL" "$PID_BUS" 2>/dev/null
wait "$PID_JANELA" "$PID_PAPEL" "$PID_BUS" 2>/dev/null
[ $rc -eq 0 ] || cat "$XDG_RUNTIME_DIR/janela.log"
exit $rc
