#!/bin/bash
# Runs run.sh for each "label=model" in the list, with the same server and injection.
# usage: batch.sh <prefix> <provider> <server> <json> <eval> <reps> label=model...
B=$(cd "$(dirname "$0")" && pwd)
prefix=$1 provider=$2 upstream=$3 inject=$4 evalf=$5 reps=$6; shift 6
cd "$B/../.."
for item in "$@"; do
  label=${item%%=*}; model=${item#*=}
  t0=$(date +%s)
  "$B/run.sh" "$prefix-$label" "$provider" "$upstream" "$model" "$inject" "$evalf" "$reps" > /dev/null
  echo "$(date +%H:%M:%S) $prefix-$label $(( $(date +%s) - t0 ))s"
done
echo DONE
