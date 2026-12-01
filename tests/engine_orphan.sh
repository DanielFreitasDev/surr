#!/bin/sh
# O surr-engine sai sozinho quando o pai morre (PR_SET_PDEATHSIG).
# Um "pai" de mentira (sh) sobe o motor com a entrada presa num fifo aberto,
# para o motor não sair por fim de entrada; depois o pai leva SIGKILL.
set -u
ENGINE="$1"
DIR=$(mktemp -d)
trap 'rm -rf "$DIR"' EXIT
mkfifo "$DIR/in"
sh -c "exec 3<>'$DIR/in'; '$ENGINE' <&3 & echo \$! > '$DIR/pid'; wait" &
PAI=$!
for _ in 1 2 3 4 5 6 7 8 9 10; do [ -s "$DIR/pid" ] && break; sleep 0.2; done
FILHO=$(cat "$DIR/pid")
kill -0 "$FILHO" 2>/dev/null || { echo "o motor nem subiu"; exit 1; }
kill -9 "$PAI"
for _ in 1 2 3 4 5 6 7 8 9 10; do
    kill -0 "$FILHO" 2>/dev/null || { echo "motor $FILHO saiu depois que o pai morreu"; exit 0; }
    sleep 0.2
done
echo "motor $FILHO continua vivo 2 s depois de o pai morrer"
kill -9 "$FILHO" 2>/dev/null
exit 1
