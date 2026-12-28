#!/bin/sh
# Runs the offline checks in parallel, then the CPU benchmark on its own.
#   run-tests.sh <bluesglow_test> [jobs]        (RUNNER=wine for the Windows build)
# The checks are split into three parts per job; a job that is done takes the
# next part, so that all processors are busy until the end.
# Prints the complete log and, as the last line, ALL OK or FAILED.
set -u
EXE=$1
JOBS=${2:-$(nproc 2>/dev/null || echo 4)}
N=$((JOBS * 3))
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
export EXE N TMP RUNNER
seq -w 0 "$((N - 1))" | xargs -P "$JOBS" -I {} sh -c \
    '${RUNNER:-} "$EXE" --part "$1/$N" > "$TMP/$1.log" 2>&1; echo $? > "$TMP/$1.rc"' part {}
${RUNNER:-} "$EXE" --cpu > "$TMP/cpu.log" 2>&1
echo $? > "$TMP/cpu.rc"
cat "$TMP"/*.log | tr -d '\r' | grep -v -x -e 'ALL OK' -e 'FAILED'
bad=0
for rc in "$TMP"/*.rc; do [ "$(cat "$rc")" = 0 ] || bad=1; done
[ "$(ls "$TMP"/*.rc | wc -l)" = $((N + 1)) ] || bad=1
[ "$(cat "$TMP"/*.log | tr -d '\r' | grep -c -x 'ALL OK')" = $((N + 1)) ] || bad=1
if [ "$bad" = 0 ]; then echo "ALL OK"; else echo "FAILED"; fi
exit "$bad"
