#!/usr/bin/env bash
#
# retrato.sh — fotografa a matriz do refino visual (docs/design/PEDIDO.md §4):
# a janela de Configurações, a cápsula pelo daemon e pelo laboratório, e os
# componentes, por software e por GPU, nas escalas pedidas.
#
#   tools/design/retrato.sh <pasta> [partes…]
#
# Partes (sem nenhuma, todas): janela, janela-robustez, capsula, lab,
# componentes, icones. Cada uma roda isolada (XDG temporário, sem D-Bus: é o
# que o surr-snapshot já faz) e com prazo; o que falha fica no relatório
# <pasta>/retrato.log e o resto continua.
#
# Variáveis: BIN (padrão build-dev/bin), FONTE (de onde os laboratórios e o
# ícone leem o QML e o SVG; padrão a raiz do repositório: para congelar um
# retrato, aponte BIN para uma cópia do binário e FONTE para um
# `git archive` do mesmo commit), ESCALAS (padrão "1 2"),
# TEMAS_CAPSULA (padrão "claro escuro": só valem depois que a cápsula conhece
# o tema; antes disso as duas saem iguais).
#
# Por GPU quer dizer: Xvfb com OpenGL por software (llvmpipe), o mesmo
# caminho de RHI da sessão; o "sw" é o renderizador por software do Qt Quick,
# o do verificar.sh e do teste do pacote (gotcha-instantaneo-sem-gpu.md).

set -u -o pipefail

RAIZ="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
SAIDA="${1:?uso: retrato.sh <pasta> [partes…]}"
shift
PARTES=("$@")
[ ${#PARTES[@]} -eq 0 ] && PARTES=(janela janela-robustez capsula lab componentes icones)
BIN="${BIN:-$RAIZ/build-dev/bin}"
FONTE="${FONTE:-$RAIZ}"
ESCALAS="${ESCALAS:-1 2}"
TEMAS_CAPSULA="${TEMAS_CAPSULA:-claro escuro}"
QMLTEST=/usr/lib/qt6/bin/qmltestrunner
mkdir -p "$SAIDA"
SAIDA="$(cd "$SAIDA" && pwd)"
LOG="$SAIDA/retrato.log"
: > "$LOG"
falhas=0

quer() {
    local p
    for p in "${PARTES[@]}"; do [ "$p" = "$1" ] && return 0; done
    return 1
}

# Roda um comando com prazo, por software ou por GPU (Xvfb + xcb).
roda() {
    local render="$1" prazo="$2"
    shift 2
    if [ "$render" = gpu ]; then
        timeout "$prazo" xvfb-run -a -s "-screen 0 3840x2400x24" \
            env QT_QPA_PLATFORM=xcb "$@"
    else
        timeout "$prazo" env QT_QPA_PLATFORM=offscreen "$@"
    fi
}

registra() {
    local rc="$1" nome="$2" saida="$3"
    if [ "$rc" -eq 0 ]; then
        echo "ok    $nome" >> "$LOG"
    else
        echo "FALHA $nome (rc $rc): $saida" >> "$LOG"
        falhas=$((falhas + 1))
    fi
}

# ---- Janela: 11 páginas × tema × tamanho × renderizador × escala ----------
janela() {
    local render escala tema tam pasta
    for render in sw gpu; do
        for escala in $ESCALAS; do
            for tema in claro escuro; do
                for tam in 760x520 980x700 1440x960; do
                    pasta="$SAIDA/janela/$render-x$escala"
                    mkdir -p "$pasta"
                    QT_SCALE_FACTOR="$escala" roda "$render" 240 "$BIN/surr-snapshot" "$pasta" \
                        --tema "$tema" --tamanho "$tam" --exemplos --sem-aviso --atalho Pause \
                        > "$pasta/$tema-$tam.log" 2>&1
                    registra $? "janela $render x$escala $tema $tam" "$pasta/$tema-$tam.log"
                done
            done
        done
    done
}

# ---- Janela nas escalas fracionárias (robustez) ------------------------------
janela_robustez() {
    local escala tema pasta
    for escala in 1.25 1.5; do
        for tema in claro escuro; do
            pasta="$SAIDA/janela/sw-x$escala"
            mkdir -p "$pasta"
            QT_SCALE_FACTOR="$escala" roda sw 240 "$BIN/surr-snapshot" "$pasta" \
                --tema "$tema" --tamanho 980x700 --exemplos --sem-aviso --atalho Pause \
                > "$pasta/$tema.log" 2>&1
            registra $? "janela sw x$escala $tema" "$pasta/$tema.log"
        done
    done
}

# ---- Cápsula como o daemon a cria (OverlayController), PNG transparente -----
capsula() {
    local render escala tema pasta extra
    for render in sw gpu; do
        for escala in $ESCALAS 1.25 1.5; do
            # As fracionárias só por software: robustez, não a matriz inteira.
            if [ "$render" = gpu ] && [ "$escala" != 1 ] && [ "$escala" != 2 ]; then
                continue
            fi
            for tema in $TEMAS_CAPSULA; do
                pasta="$SAIDA/capsula/$render-x$escala/$tema"
                mkdir -p "$pasta"
                # O surr-snapshot não tem --help (o primeiro argumento é a
                # pasta); a opção nova se descobre pelos textos do binário.
                extra=()
                grep -aq -- '--tema-capsula' "$BIN/surr-snapshot" && extra=(--tema-capsula "$tema")
                QT_SCALE_FACTOR="$escala" roda "$render" 300 "$BIN/surr-snapshot" "$pasta" \
                    --capsula --tema "$tema" "${extra[@]}" > "$pasta/capsula.log" 2>&1
                registra $? "cápsula $render x$escala $tema" "$pasta/capsula.log"
            done
        done
    done
}

# ---- Laboratório: fases × fundo (× tema, quando houver), tamanhos, posição ----
lab() {
    local render escala pasta
    for render in sw gpu; do
        for escala in $ESCALAS; do
            pasta="$SAIDA/lab/$render-x$escala"
            mkdir -p "$pasta"
            (cd "$pasta" && QT_SCALE_FACTOR="$escala" roda "$render" 900 "$QMLTEST" \
                -input "$FONTE/tools/capsulas/tst_laboratorio.qml") > "$pasta/lab.log" 2>&1
            registra $? "laboratório $render x$escala" "$pasta/lab.log"
        done
    done
}

# ---- Componentes: estados de cada controle, nos dois temas -------------------
componentes() {
    local render escala pasta
    [ -f "$FONTE/tools/design/tst_componentes_lab.qml" ] || { echo "pulado componentes (sem laboratório)" >> "$LOG"; return; }
    for render in sw gpu; do
        for escala in $ESCALAS; do
            pasta="$SAIDA/componentes/$render-x$escala"
            mkdir -p "$pasta"
            (cd "$pasta" && QT_SCALE_FACTOR="$escala" roda "$render" 600 "$QMLTEST" \
                -input "$FONTE/tools/design/tst_componentes_lab.qml") > "$pasta/componentes.log" 2>&1
            registra $? "componentes $render x$escala" "$pasta/componentes.log"
        done
    done
}

# ---- Ícones: o do aplicativo nos tamanhos em que o Plasma o pede -------------
icones() {
    local pasta="$SAIDA/icones" t e
    mkdir -p "$pasta"
    for t in 16 22 24 32 48 64 128 256; do
        magick -background none -density 384 "$FONTE/data/icons/br.com.cepify.Surr.svg" \
            -resize "${t}x${t}" "$pasta/app-$t.png" 2>> "$LOG"
        registra $? "ícone $t" "$LOG"
    done
    # Como o Plasma os mostra: pelo tema de plataforma do KDE, com o arquivo de
    # cada tamanho, sobre a cor do tema, com os ícones da bandeja ao lado.
    for e in 1 2; do
        "$RAIZ/tools/design/icones.sh" "$pasta/plasma-x$e" --fonte "$FONTE" --escala "$e" >> "$LOG" 2>&1
        registra $? "ícones no Plasma x$e" "$LOG"
    done
}

quer janela && janela
quer janela-robustez && janela_robustez
quer capsula && capsula
quer lab && lab
quer componentes && componentes
quer icones && icones

echo "falhas: $falhas" >> "$LOG"
cat "$LOG"
[ "$falhas" -eq 0 ]
