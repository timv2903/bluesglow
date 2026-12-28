#!/usr/bin/env bash
# Bluesglow - installation on Linux
#
#   ./install.sh            installs for the current user (~/.clap, ~/.lv2, ~/.vst3)
#   ./install.sh --system   installs for all users (/usr/lib/clap, /usr/lib/lv2, /usr/lib/vst3, asks for the password)
#
# Older versions are replaced, also those up to 13.0.0, when the plugin was called Bluesface. Your own presets stay.
set -euo pipefail

SELF="$(readlink -f "$0")"
cd "$(dirname "$SELF")"
SRC="$PWD/plugins"

say()  { printf '%s\n' "$*"; }
fail() { printf '\nERROR: %s\n' "$*" >&2; exit 1; }

MODE=user
case "${1:-}" in
    "")                  ;;
    --system)            MODE=system ;;
    -h|--help)           awk 'NR > 1 && /^#/ { sub(/^# ?/, ""); print; next } NR > 1 { exit }' "$SELF"; exit 0 ;;
    *)                   fail "unknown option '$1' (allowed: --system, --help)" ;;
esac

say "Bluesglow @VERSION@ - installation"
say ""

# --- requirements ------------------------------------------------------------
[ -d "$SRC/bluesglow.lv2" ] && [ -f "$SRC/bluesglow.clap" ] && [ -d "$SRC/bluesglow.vst3" ] \
    || fail "The folder 'plugins' is missing or incomplete. Please unpack the whole archive."

ARCH="$(uname -m)"
[ "$ARCH" = "x86_64" ] || fail "This package is for 64-bit PCs (x86_64), your system is '$ARCH'. Please build from source (see the README in the repository)."

GLIBC="$(getconf GNU_LIBC_VERSION 2>/dev/null | awk '{print $2}')"
if [ -n "$GLIBC" ]; then
    if [ "$(printf '%s\n2.38\n' "$GLIBC" | sort -V | head -n1)" != "2.38" ]; then
        fail "Your glibc is version $GLIBC, at least 2.38 is needed
       (e.g. Ubuntu/Kubuntu 24.04 or newer, Debian 13, Fedora 39, current Arch/Manjaro).
       On older systems please build from source (see the README in the repository)."
    fi
fi

# find missing system libraries (OpenGL/X11 for the user interface)
MISSING="$(ldd "$SRC/bluesglow.clap" 2>/dev/null | awk '/not found/ {print $1}' | tr '\n' ' ' || true)"
if [ -n "$MISSING" ]; then
    say "WARNING: system libraries are missing: $MISSING"
    say "  Ubuntu/Debian: sudo apt install libgl1 libx11-6 libxext6 libxrandr2 libxcursor1 libdbus-1-3"
    say "  Fedora:        sudo dnf install mesa-libGL libX11 libXext libXrandr libXcursor dbus-libs"
    say "  Arch:          sudo pacman -S libglvnd libx11 libxext libxrandr libxcursor dbus"
    say "The installation continues, but the plugin will only start once these packages are installed."
    say ""
fi

# --- target folders ----------------------------------------------------------
if [ "$MODE" = system ]; then
    if [ "$(id -u)" -ne 0 ]; then
        command -v sudo >/dev/null 2>&1 || fail "--system needs root rights (sudo not found)."
        say "Installing for all users needs administrator rights:"
        exec sudo "$SELF" --system
    fi
    CLAP_DIR=/usr/lib/clap; LV2_DIR=/usr/lib/lv2; VST3_DIR=/usr/lib/vst3
else
    [ "$(id -u)" -ne 0 ] || say "Note: you are installing as root into root's home folder. For all users: ./install.sh --system"
    CLAP_DIR="$HOME/.clap"; LV2_DIR="$HOME/.lv2"; VST3_DIR="$HOME/.vst3"
fi

install_bundle() {   # $1 = source, $2 = target folder
    local name; name="$(basename "$1")"
    mkdir -p "$2"
    rm -rf "${2:?}/$name.tmp"
    cp -R "$1" "$2/$name.tmp"           # copy everything first ...
    rm -rf "${2:?}/$name"
    mv "$2/$name.tmp" "$2/$name"        # ... then replace the old version
    say "  ✓ $2/$name"
}

say "Installing to:"
install_bundle "$SRC/bluesglow.clap" "$CLAP_DIR"
install_bundle "$SRC/bluesglow.lv2"  "$LV2_DIR"
install_bundle "$SRC/bluesglow.vst3" "$VST3_DIR"

# the plugin under its old name: a DAW takes both for the same one and would find it twice
for old in "$CLAP_DIR/bluesface.clap" "$LV2_DIR/bluesface.lv2" "$VST3_DIR/bluesface.vst3"; do
    if [ -e "$old" ]; then rm -rf "$old"; say "  ✓ removed the older version: $old"; fi
done
for old in "$HOME/.clap/bluesface.clap" "$HOME/.lv2/bluesface.lv2" "$HOME/.vst3/bluesface.vst3" \
           /usr/lib/clap/bluesface.clap /usr/lib/lv2/bluesface.lv2 /usr/lib/vst3/bluesface.vst3; do
    if [ -e "$old" ]; then say "  NOTE: please remove this older version of the plugin, or your DAW finds it twice: $old"; fi
done

say ""
say "Done! Bluesglow @VERSION@ is installed (CLAP, LV2 and VST3)."
say ""
say "Next steps:"
say "  Restart your DAW if it is running: until then it may go on using the old version."
say "  Reaper:  search for 'Bluesglow' in the FX browser. The CLAP version is recommended."
say "           If it is not there: Options -> Preferences -> Plug-ins -> CLAP -> 'Re-scan'."
say "  Other DAWs (Ardour, Bitwig, Carla, Qtractor, ...): scan for plugins again if it is not there."
say ""
say "Your own presets are stored in: ${XDG_CONFIG_HOME:-$HOME/.config}/Bluesglow/presets"
say "Uninstall: ./uninstall.sh"
