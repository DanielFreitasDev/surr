#!/bin/sh
# surr-engine exits on its own when its parent dies (PR_SET_PDEATHSIG).
# A fake "parent" (sh) starts the engine with its input held on an open fifo,
# so the engine does not exit on end of input; then the parent gets SIGKILL.
set -u
ENGINE="$1"
DIR=$(mktemp -d)
trap 'rm -rf "$DIR"' EXIT
mkfifo "$DIR/in"
sh -c "exec 3<>'$DIR/in'; '$ENGINE' <&3 & echo \$! > '$DIR/pid'; wait" &
PARENT=$!
for _ in 1 2 3 4 5 6 7 8 9 10; do [ -s "$DIR/pid" ] && break; sleep 0.2; done
CHILD=$(cat "$DIR/pid")
kill -0 "$CHILD" 2>/dev/null || { echo "the engine did not even start"; exit 1; }
kill -9 "$PARENT"
for _ in 1 2 3 4 5 6 7 8 9 10; do
    kill -0 "$CHILD" 2>/dev/null || { echo "engine $CHILD exited after the parent died"; exit 0; }
    sleep 0.2
done
echo "engine $CHILD is still alive 2 s after the parent died"
kill -9 "$CHILD" 2>/dev/null
exit 1
