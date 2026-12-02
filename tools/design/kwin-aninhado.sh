#!/usr/bin/env bash
#
# kwin-aninhado.sh — roda um roteiro dentro de um KWin aninhado, isolado da
# sessão do usuário: D-Bus próprio (dbus-run-session), KWin no framebuffer
# virtual (nada aparece na tela) e XDG próprio.
#
#   tools/design/kwin-aninhado.sh [--escala 2] [--tamanho 1920x1080] -- <roteiro> [args…]
#
# Dentro do roteiro valem: WAYLAND_DISPLAY (o KWin aninhado),
# QT_QPA_PLATFORM=wayland, DBUS_SESSION_BUS_ADDRESS (o da sessão aninhada),
# XDG_CONFIG_HOME/XDG_DATA_HOME/XDG_CACHE_HOME temporários e KN_CAPTURA
# (o comando que salva a tela: "$KN_CAPTURA saida.png [x y l a]").
#
# Por que assim (docs/learning/gotcha-desfoque-do-kwin-na-janela.md):
# - o caminho do socket do Wayland tem limite de 108 bytes, então o
#   XDG_RUNTIME_DIR é curto;
# - a captura pelo ScreenShot2 só é aceita com
#   KWIN_SCREENSHOT_NO_PERMISSION_CHECKS=1 no ambiente do PRÓPRIO kwin_wayland
#   aninhado (nunca no da sessão do usuário). Quem lê a variável é o plugin
#   qt6/plugins/kwin/plugins/screenshot.so (KWin 6.6.7, conferido em
#   2026-12-02); a KWIN_WAYLAND_NO_PERMISSION_CHECKS, da libkwin, não libera a
#   captura (recusa "The process is not authorized to take a screenshot").
# - o --scale do kwin_wayland --virtual só multiplica o tamanho da saída: o
#   KWin aplica na partida a configuração de saídas dele, que dá escala 1 à
#   saída virtual (sem tamanho físico), e os clientes recebiam uma tela de
#   2800×1800 em escala 1 (Screen.devicePixelRatio 1, medido em 2026-12-02).
#   Com --escala diferente de 1, a escala é posta por dentro, pelo
#   kscreen-doctor, antes do roteiro: a tela fica com --tamanho lógico.

set -u -o pipefail

RAIZ="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
ESCALA=1
TAMANHO=1920x1080
while [ $# -gt 0 ]; do
    case "$1" in
        --escala) ESCALA="$2"; shift 2 ;;
        --tamanho) TAMANHO="$2"; shift 2 ;;
        --) shift; break ;;
        *) echo "opção desconhecida: $1"; exit 2 ;;
    esac
done
[ $# -ge 1 ] || { echo "uso: kwin-aninhado.sh [--escala N] [--tamanho LxA] -- <roteiro> [args…]"; exit 2; }

BASE="/run/user/$(id -u)"
[ -d "$BASE" ] || BASE="/tmp"
RT="$(mktemp -d "$BASE/kn.XXXX")"
chmod 700 "$RT"
CASA="$(mktemp -d)"
limpar() { rm -rf "$RT" "$CASA"; }
trap limpar EXIT

export XDG_RUNTIME_DIR="$RT"
export XDG_CONFIG_HOME="$CASA/config" XDG_DATA_HOME="$CASA/data" XDG_CACHE_HOME="$CASA/cache"
mkdir -p "$XDG_CONFIG_HOME" "$XDG_DATA_HOME" "$XDG_CACHE_HOME"
export KN_CAPTURA="python3 -I $RAIZ/tools/design/captura.py"
export KN_SOCKET="kn0"

# shellcheck disable=SC2016
exec timeout 600 dbus-run-session -- bash -c '
    set -u
    KWIN_SCREENSHOT_NO_PERMISSION_CHECKS=1 kwin_wayland --virtual --socket "$KN_SOCKET" \
        --width "${0%x*}" --height "${0#*x}" --scale "$1" --no-lockscreen \
        > "$XDG_RUNTIME_DIR/kwin.log" 2>&1 &
    KWIN=$!
    for _ in $(seq 1 100); do
        [ -S "$XDG_RUNTIME_DIR/$KN_SOCKET" ] && break
        sleep 0.1
    done
    [ -S "$XDG_RUNTIME_DIR/$KN_SOCKET" ] || { echo "o KWin aninhado não abriu o socket"; cat "$XDG_RUNTIME_DIR/kwin.log"; exit 3; }
    export WAYLAND_DISPLAY="$KN_SOCKET" QT_QPA_PLATFORM=wayland
    if [ "$1" != 1 ]; then
        timeout 20 kscreen-doctor "output.1.scale.$1" > "$XDG_RUNTIME_DIR/kscreen.log" 2>&1
        for _ in $(seq 1 50); do
            timeout 5 kscreen-doctor -o 2>/dev/null | sed "s/\x1b\[[0-9;]*m//g" | grep -qE "Scale: $1( |\$)" && break
            sleep 0.1
        done
        timeout 5 kscreen-doctor -o 2>/dev/null | sed "s/\x1b\[[0-9;]*m//g" | grep -qE "Scale: $1( |\$)" || {
            echo "o KWin aninhado não aceitou a escala $1"; cat "$XDG_RUNTIME_DIR/kscreen.log"; exit 3; }
    fi
    shift 1
    "$@"
    rc=$?
    kill "$KWIN" 2>/dev/null
    wait "$KWIN" 2>/dev/null
    exit $rc
' "$TAMANHO" "$ESCALA" "$@"
