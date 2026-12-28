#!/bin/sh
# Which lines of dsp/ and plugin/ do the tests reach?
#   tests/coverage.sh [build folder]         summary per file, unreached lines in coverage.txt
# Takes about a quarter of an hour. The graphical interface is not included.
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-$ROOT/build/coverage}
JOBS=$(nproc 2>/dev/null || echo 4)
mkdir -p "$OUT"
cmake -S "$ROOT" -B "$OUT" -DCMAKE_BUILD_TYPE=Release -DBLUESGLOW_COVERAGE=ON -DBLUESGLOW_GUI=OFF \
      -DBLUESGLOW_TARGETS=clap > "$OUT/build.log" 2>&1
cmake --build "$OUT" -j "$JOBS" >> "$OUT/build.log" 2>&1 || { tail -30 "$OUT/build.log"; exit 1; }
find "$OUT" -name '*.gcda' -delete
"$OUT/state_test" "$OUT/bin/bluesglow.clap" "$ROOT/tests/projects" 2> /dev/null | tail -n 1
"$OUT/robustness_test" files 5000 | tail -n 1
"$OUT/robustness_test" settings 60 | tail -n 1
"$OUT/robustness_test" threads | tail -n 1
"$OUT/robustness_test" realtime | tail -n 1
"$OUT/circuit_test" | tail -n 1
sh "$ROOT/tests/run-tests.sh" "$OUT/bluesglow_test" | tail -n 1
python3 "$ROOT/tests/coverage.py" "$ROOT" "$OUT"
