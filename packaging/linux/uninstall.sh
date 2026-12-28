#!/usr/bin/env bash
# Bluesglow - uninstall on Linux
#
#   ./uninstall.sh            removes the plugins of the current user (and asks about an installation for all users)
#   ./uninstall.sh --purge    also removes your own presets and favourites (~/.config/Bluesglow)
set -euo pipefail

PURGE=0
case "${1:-}" in
    "")        ;;
    --purge)   PURGE=1 ;;
    -h|--help) awk 'NR > 1 && /^#/ { sub(/^# ?/, ""); print; next } NR > 1 { exit }' "$0"; exit 0 ;;
    *)         printf 'ERROR: unknown option %s (allowed: --purge, --help)\n' "$1" >&2; exit 1 ;;
esac

removed=0
remove() {   # $1 = path, $2 = optional "sudo"
    if [ -e "$1" ]; then
        ${2:-} rm -rf "$1" && printf '  ✓ removed: %s\n' "$1" && removed=1
    fi
}

echo "Bluesglow - uninstall"
remove "$HOME/.clap/bluesglow.clap"
remove "$HOME/.lv2/bluesglow.lv2"
remove "$HOME/.vst3/bluesglow.vst3"

SYS=(/usr/lib/clap/bluesglow.clap /usr/lib/lv2/bluesglow.lv2 /usr/lib/vst3/bluesglow.vst3)
found=()
for p in "${SYS[@]}"; do [ -e "$p" ] && found+=("$p"); done
if [ "${#found[@]}" -gt 0 ]; then
    echo "Found an installation for all users (${found[*]})."
    if [ "$(id -u)" -eq 0 ]; then
        for p in "${found[@]}"; do remove "$p"; done
    elif command -v sudo >/dev/null 2>&1; then
        read -r -p "Remove it too? This needs administrator rights. [y/N] " a || a=""
        if [[ "$a" =~ ^[yY] ]]; then
            for p in "${found[@]}"; do remove "$p" sudo; done
        fi
    else
        echo "  (run as root to remove it)"
    fi
fi

PRESETS="${XDG_CONFIG_HOME:-$HOME/.config}/Bluesglow"
if [ "$PURGE" -eq 1 ]; then
    remove "$PRESETS"
elif [ -d "$PRESETS" ]; then
    echo "Your own presets stay: $PRESETS  (delete them with: ./uninstall.sh --purge)"
fi

[ "$removed" -eq 1 ] && echo "Done." || echo "There was nothing to remove."
