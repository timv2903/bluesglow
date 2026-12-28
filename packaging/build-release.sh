#!/usr/bin/env bash
# Bluesglow - builds the release packages for Linux and Windows.
#
#   packaging/build-release.sh [linux] [windows]     (default: both)
#
# Results in dist/:
#   Bluesglow-<version>-Linux-x86_64.tar.gz      CLAP + LV2 + VST3, install.sh / uninstall.sh
#   Bluesglow-<version>-Windows-Setup.exe        installer (CLAP + VST3, with uninstaller)
#   Bluesglow-<version>-Windows-x64.zip          the same plugins without installer
#   SHA256SUMS.txt
#
# Needs (Debian/Ubuntu):
#   sudo apt install build-essential cmake libgl-dev libx11-dev libxext-dev libxrandr-dev \
#                    libxcursor-dev libdbus-1-dev g++-mingw-w64-x86-64-posix nsis zip
# For the tests of the interface: sudo apt install xvfb xdotool
# Optional: wine (runs the Windows test suite, set BLUESGLOW_WINE_TESTS=0 to skip).
set -euo pipefail

ROOT="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
PKG="$ROOT/packaging"
BUILD="$ROOT/build/release"
DIST="$ROOT/dist"
JOBS="$(nproc 2>/dev/null || echo 4)"
VERSION="$(sed -n 's/^project(bluesglow VERSION \([0-9.]*\).*/\1/p' "$ROOT/CMakeLists.txt")"
[ -n "$VERSION" ] || { echo "cannot read the version from CMakeLists.txt" >&2; exit 1; }

PROBLEMS="FAIL|CLICK|NaN|MISMATCH|too loud|Failed"   # what the tests print when something is wrong

DO_LINUX=0; DO_WINDOWS=0
[ $# -eq 0 ] && { DO_LINUX=1; DO_WINDOWS=1; }
for a in "$@"; do
    case "$a" in
        linux)   DO_LINUX=1 ;;
        windows) DO_WINDOWS=1 ;;
        *) echo "usage: $0 [linux] [windows]" >&2; exit 2 ;;
    esac
done

step() { printf '\n=== %s\n' "$*"; }
need() { command -v "$1" >/dev/null 2>&1 || { echo "missing tool: $1 ($2)" >&2; exit 1; }; }
subst() { sed "s/@VERSION@/$VERSION/g" "$1"; }
crlf() { sed 's/\r\{0,1\}$/\r/'; }

need cmake "apt install cmake"
mkdir -p "$DIST"

# the licences of Bluesglow and of everything that is compiled into it. The list belongs to
# one revision of DPF: a new one has to be checked before anything is released
DPF_REVISION="$(sed -n 's/.*GIT_TAG \([0-9a-f]*\)).*/\1/p' "$ROOT/CMakeLists.txt")"
if [ -e "$ROOT/dpf/.git" ]; then DPF_REVISION="$DPF_REVISION $(git -C "$ROOT/dpf" rev-parse HEAD)"; fi
for r in ${DPF_REVISION:-unknown}; do
    grep -q "$r" "$ROOT/THIRD-PARTY-LICENSES.txt" \
        || { echo "THIRD-PARTY-LICENSES.txt was not checked for DPF revision $r" >&2; exit 1; }
done
write_licenses() {
    { cat "$ROOT/LICENSE"; printf '\n\n'; cat "$ROOT/THIRD-PARTY-LICENSES.txt"; } > "$1"
}

# ---------------------------------------------------------------- Linux
if [ "$DO_LINUX" -eq 1 ]; then
    step "Linux: configure + build"
    cmake -S "$ROOT" -B "$BUILD/linux" -DCMAKE_BUILD_TYPE=Release \
          -DBLUESGLOW_STATIC_RUNTIME=ON -DBLUESGLOW_TESTS=ON >/dev/null
    cmake --build "$BUILD/linux" -j "$JOBS"
    grep -q '^BLUESGLOW_GUI:BOOL=ON' "$BUILD/linux/CMakeCache.txt" \
        || { echo "GUI was disabled (missing OpenGL/X11 dev packages) - refusing to package" >&2; exit 1; }

    step "Linux: tests"
    TESTS="$(ctest --test-dir "$BUILD/linux" -N)"
    for t in dsp circuit fingerprint files settings threads realtime pedal-order-sound pedal-order-any pedal-order-moving session state gui; do   # a test that is missing must not go unnoticed
        grep -q " $t\$" <<< "$TESTS" \
            || { echo "test '$t' is missing (the test 'gui' needs xvfb and xdotool)" >&2; exit 1; }
    done
    ctest --test-dir "$BUILD/linux" --output-on-failure > "$BUILD/linux-test.log" 2>&1 \
        || { grep -E "$PROBLEMS" "$BUILD/linux-test.log"; echo "Linux tests failed, see $BUILD/linux-test.log" >&2; exit 1; }
    tail -n 3 "$BUILD/linux-test.log"

    step "Linux: package"
    NAME="Bluesglow-$VERSION-Linux-x86_64"
    STAGE="$BUILD/stage/$NAME"
    rm -rf "$BUILD/stage"; mkdir -p "$STAGE/plugins"
    cp -R "$BUILD/linux/bin/bluesglow.clap" "$BUILD/linux/bin/bluesglow.lv2" "$BUILD/linux/bin/bluesglow.vst3" "$STAGE/plugins/"
    find "$STAGE/plugins" -type f \( -name '*.so' -o -name '*.clap' \) -exec strip --strip-unneeded {} +
    for s in install.sh uninstall.sh; do subst "$PKG/linux/$s" > "$STAGE/$s"; chmod 755 "$STAGE/$s"; done
    subst "$PKG/linux/README.txt" > "$STAGE/README.txt"
    write_licenses "$STAGE/LICENSE.txt"
    # verify: no dynamic libstdc++ any more, only common system libraries
    for f in "$STAGE/plugins/bluesglow.clap" "$STAGE/plugins/bluesglow.lv2/"*.so "$STAGE/plugins/bluesglow.vst3/Contents/x86_64-linux/"*.so; do
        if objdump -p "$f" | grep -q 'NEEDED.*libstdc++'; then echo "$f still needs libstdc++" >&2; exit 1; fi
    done
    tar -C "$BUILD/stage" --owner=0 --group=0 --numeric-owner -czf "$DIST/$NAME.tar.gz" "$NAME"
    echo "-> dist/$NAME.tar.gz"
fi

# ---------------------------------------------------------------- Windows
if [ "$DO_WINDOWS" -eq 1 ]; then
    need x86_64-w64-mingw32-g++-posix "apt install g++-mingw-w64-x86-64-posix"
    need makensis "apt install nsis"
    need zip "apt install zip"

    step "Windows: configure + build (MinGW-w64 cross compile)"
    cmake -S "$ROOT" -B "$BUILD/windows" -DCMAKE_BUILD_TYPE=Release \
          -DCMAKE_TOOLCHAIN_FILE="$ROOT/cmake/mingw-w64-x86_64.cmake" -DBLUESGLOW_TESTS=ON >/dev/null
    cmake --build "$BUILD/windows" -j "$JOBS"

    if [ "${BLUESGLOW_WINE_TESTS:-1}" = 1 ] && command -v wine >/dev/null 2>&1; then
        step "Windows: tests under wine"
        # a clean environment and a UTF-8 locale make wine reliable (umlauts in file names)
        cp "$ROOT/tests/fingerprint.txt" "$BUILD/windows/"
        ( cd "$BUILD/windows" && env -i HOME="$HOME" PATH=/usr/bin:/bin WINEDEBUG=-all \
              WINEPREFIX="$BUILD/wineprefix" LANG=C.UTF-8 LC_ALL=C.UTF-8 RUNNER=wine sh -ec '
                  wine ./circuit_test.exe
                  wine ./fingerprint_test.exe fingerprint.txt
                  for t in files settings threads; do wine ./robustness_test.exe $t; done
                  for t in sound any moving; do wine ./pedal_order_test.exe $t; done
                  wine ./session_test.exe
                  sh "$1/tests/run-tests.sh" ./bluesglow_test.exe "$2"' tests "$ROOT" "$JOBS" ) > "$BUILD/wine-test.log" 2>&1 \
            || { grep -E "$PROBLEMS" "$BUILD/wine-test.log"; echo "Windows tests failed, see $BUILD/wine-test.log" >&2; exit 1; }
        tail -n 3 "$BUILD/wine-test.log"

        step "Windows: the window under wine"
        WINEPREFIX="$BUILD/wineprefix" python3 "$ROOT/tests/gui_test.py" "$BUILD/windows/clap_gui_test.exe" "$BUILD/windows/bin/bluesglow.clap" \
            first_start other_sizes typing undo_and_mouse project_and_preset favourites pedalboard shelf wheel_in_the_chain auto_input
    fi

    step "Windows: package"
    STAGE="$BUILD/stage-win"
    rm -rf "$STAGE"; mkdir -p "$STAGE"
    cp "$BUILD/windows/bin/bluesglow.clap" "$STAGE/"
    cp -R "$BUILD/windows/bin/bluesglow.vst3" "$STAGE/"
    x86_64-w64-mingw32-strip --strip-unneeded "$STAGE/bluesglow.clap" "$STAGE/bluesglow.vst3/Contents/x86_64-win/bluesglow.vst3"
    subst "$PKG/windows/README.txt" | crlf > "$STAGE/README.txt"
    write_licenses "$BUILD/LICENSE.tmp"; crlf < "$BUILD/LICENSE.tmp" > "$STAGE/LICENSE.txt"; rm -f "$BUILD/LICENSE.tmp"

    SETUP="Bluesglow-$VERSION-Windows-Setup.exe"
    makensis -V2 -DVERSION="$VERSION" -DSRCDIR="$STAGE" -DOUTFILE="$DIST/$SETUP" "$PKG/windows/bluesglow.nsi"
    echo "-> dist/$SETUP"

    if [ "${BLUESGLOW_WINE_TESTS:-1}" = 1 ] && command -v wine >/dev/null 2>&1; then
        step "Windows: the installer under wine"
        "$ROOT/tests/installer_test.sh" "$DIST/$SETUP"
    fi

    ZIPNAME="Bluesglow-$VERSION-Windows-x64"
    rm -rf "$BUILD/zip"; mkdir -p "$BUILD/zip/$ZIPNAME"
    cp -R "$STAGE/." "$BUILD/zip/$ZIPNAME/"
    rm -f "$DIST/$ZIPNAME.zip"
    ( cd "$BUILD/zip" && zip -qr -X "$DIST/$ZIPNAME.zip" "$ZIPNAME" )
    echo "-> dist/$ZIPNAME.zip"
fi

step "Checksums"
( cd "$DIST" && sha256sum Bluesglow-"$VERSION"-* > SHA256SUMS.txt && cat SHA256SUMS.txt )
