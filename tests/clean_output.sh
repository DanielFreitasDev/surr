#!/usr/bin/env bash
# O daemon sai limpo pelo quitForUpdate, o caminho de toda atualização (0.9).
#
# Até a prova humana da 0.9 (2026-12-03), o controlador era destruído depois
# de o Qt desmontar a aplicação: o histórico não fechava o banco ("QSqlDatabase
# requires a QCoreApplication") e a cápsula avisava "disconnect: Unexpected
# nullptr" a cada atualização. Instância isolada (--instance: sem portal, sem
# bandeja, chaves em arquivo), XDG temporário e barramento de sessão próprio,
# sem ativação de serviço: nada do usuário é tocado e nada aparece na tela.
#
# Uso: clean_output.sh <binário surr> <configuração do barramento>
set -u

if [ "${1:-}" = "--dentro" ]; then
    # Já dentro do barramento isolado.
    bin=$2 d=$3
    mkdir -p "$d/config" "$d/data" "$d/cache" "$d/run"
    chmod 700 "$d/run"
    export XDG_CONFIG_HOME="$d/config" XDG_DATA_HOME="$d/data" XDG_CACHE_HOME="$d/cache" XDG_RUNTIME_DIR="$d/run"
    QT_QPA_PLATFORM=offscreen "$bin" --instance saida_limpa --no-portal > "$d/surr.log" 2>&1 &
    pid=$!
    for _ in $(seq 1 200); do
        grep -q " pronto" "$d/surr.log" && break
        kill -0 "$pid" 2>/dev/null || break
        sleep 0.1
    done
    if ! grep -q " pronto" "$d/surr.log"; then
        echo "FALHOU: a instância não ficou pronta em 20 s"
        cat "$d/surr.log"
        kill -9 "$pid" 2>/dev/null
        exit 1
    fi
    if ! gdbus call --session --dest br.com.cepify.Surr.Instance_saida_limpa --object-path /Control \
        --method br.com.cepify.Surr.Control.quitForUpdate >/dev/null; then
        echo "FALHOU: o quitForUpdate não chegou à instância"
        kill -9 "$pid" 2>/dev/null
        exit 1
    fi
    for _ in $(seq 1 200); do
        kill -0 "$pid" 2>/dev/null || break
        sleep 0.1
    done
    if kill -0 "$pid" 2>/dev/null; then
        echo "FALHOU: a instância não saiu em 20 s"
        kill -9 "$pid" 2>/dev/null
        exit 1
    fi
    wait "$pid"
    rc=$?
    falhou=0
    if [ "$rc" -ne 0 ]; then
        echo "FALHOU: a instância saiu com $rc"
        falhou=1
    fi
    if grep -E "QSqlDatabase requires a QCoreApplication|Unexpected nullptr parameter" "$d/surr.log"; then
        echo "FALHOU: aviso de desmontagem na saída (o controlador saiu depois da aplicação)"
        falhou=1
    fi
    [ "$falhou" -eq 0 ] && echo "saída limpa: rc 0, sem aviso de desmontagem"
    exit "$falhou"
fi

bin=${1:?uso: clean_output.sh <binário surr> <configuração do barramento>}
conf=${2:?falta a configuração do barramento}
for ferramenta in dbus-run-session gdbus; do
    command -v "$ferramenta" >/dev/null || { echo "sem $ferramenta: teste pulado"; exit 77; }
done
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
dbus-run-session --config-file="$conf" -- bash "$0" --dentro "$bin" "$d"
