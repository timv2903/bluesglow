#!/bin/sh
# Builds the test programs with the sanitizers of the compiler and runs them. Finds access to
# wrong memory, undefined behaviour and data races that a normal run survives by luck.
#   tests/sanitize.sh address|thread [quick] [build folder]
# quick: only the random files, settings, what the window does and the plugin itself (about two minutes)
# Without it the complete test suites run too (about half an hour each).
set -eu
KIND=${1:-address}
QUICK=0
if [ "${2:-}" = quick ]; then QUICK=1; shift; fi
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${2:-$ROOT/build/sanitize-$KIND}
case "$KIND" in
    address) FLAGS="address,undefined" ;;
    thread)  FLAGS="thread" ;;
    *) echo "usage: $0 address|thread [quick] [build folder]" >&2; exit 2 ;;
esac
JOBS=$(nproc 2>/dev/null || echo 4)
# Clang builds this much faster than GCC (Debian/Ubuntu: apt install clang libclang-rt-18-dev)
mkdir -p "$OUT"
if [ -z "${CXX:-}" ] && echo 'int main() {}' | clang++ -fsanitize="$FLAGS" -x c++ - -o "$OUT/probe" 2> /dev/null; then
    CC=clang; CXX=clang++; export CC CXX
fi
cmake -S "$ROOT" -B "$OUT" -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS=-g1 -DBLUESGLOW_SANITIZE="$FLAGS" \
      -DBLUESGLOW_GUI=OFF -DBLUESGLOW_TARGETS=clap > "$OUT/build.log" 2>&1 || { cat "$OUT/build.log"; exit 1; }
cmake --build "$OUT" -j "$JOBS" >> "$OUT/build.log" 2>&1 || { tail -30 "$OUT/build.log"; exit 1; }

export ASAN_OPTIONS=detect_leaks=1:strict_string_checks=1
export UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1
export TSAN_OPTIONS=halt_on_error=1
bad=0
run() {
    if "$@" > "$OUT/run.log" 2>&1; then echo "ok    $(basename "$1") $(basename "${2:-}"): $(tail -n 2 "$OUT/run.log" | head -n 1)"
    else echo "FAIL  $*"; tail -n 40 "$OUT/run.log"; bad=1; fi
}
[ "$KIND" = thread ] || run "$OUT/robustness_test" files
run "$OUT/robustness_test" settings
run "$OUT/robustness_test" threads
run "$OUT/session_test"
run "$OUT/state_test" "$OUT/bin/bluesglow.clap" "$ROOT/tests/projects"
if [ "$QUICK" = 0 ]; then
    run "$OUT/circuit_test"
    run sh "$ROOT/tests/run-tests.sh" "$OUT/bluesglow_test"
fi
if [ "$bad" = 0 ]; then echo "ALL OK"; else echo "FAILED"; fi
exit "$bad"
