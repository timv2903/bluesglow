#!/bin/bash
# Installs, moves and uninstalls Bluesglow with the Windows installer under Wine, without its window.
#
#   installer_test.sh <Bluesglow-...-Windows-Setup.exe> [installer of an older version, also one from when it was called Bluesface]
#
# In a Windows of its own in a temporary folder, about a minute.
set -u
SETUP="$(realpath "$1")"
OLDER="${2:+$(realpath "$2")}"
DIR="$(mktemp -d /tmp/bluesglow-installer-XXXXXX)"
trap 'inWine wineserver -k; rm -rf "$DIR"' EXIT
FAILED=0

inWine() { env -i HOME="$DIR" PATH=/usr/bin:/bin WINEDEBUG=-all WINEPREFIX="$DIR/prefix" LANG=C.UTF-8 LC_ALL=C.UTF-8 WINEDLLOVERRIDES="mscoree,mshtml=" "$@" 2>/dev/null; }
check() {   # <what> <command ...>
    local what="$1"; shift
    if "$@"; then echo "   $what: ok"; else echo "   $what: FAIL"; FAILED=1; fi
}
# through a file: so the quotes arrive as one types them
run() { printf '@echo off\r\n%s\r\nexit /b %%errorlevel%%\r\n' "$1" > "$C/run.bat"; inWine wine cmd /c 'C:\run.bat'; local code=$?; inWine wineserver -w; return $code; }
registered() { inWine wine reg query 'HKLM\Software\Microsoft\Windows\CurrentVersion\Uninstall\Bluesglow' /v "$1" /reg:64 | tr -d '\r' | sed -n 's/.*REG_SZ *//p'; }
both() { local n="${3:-bluesglow}"; [ -f "$1/$n.clap" ] && [ -n "$(find "$2/$n.vst3" -name '*.vst3' -type f 2>/dev/null)" ]; }
none() { local n="${3:-bluesglow}"; [ ! -e "$1/$n.clap" ] && [ ! -e "$2/$n.vst3" ]; }
others() { [ -f "$CLAP/other.clap" ] && [ -f "$VST3/other.vst3" ]; }

inWine wine wineboot -i; inWine wineserver -w
C="$DIR/prefix/drive_c"
[ -d "$C" ] || { echo "no Wine"; exit 1; }
CLAP="$C/Program Files/Common Files/CLAP"; VST3="$C/Program Files/Common Files/VST3"
mkdir -p "$CLAP" "$VST3"; touch "$CLAP/other.clap" "$VST3/other.vst3"
cp "$SETUP" "$C/setup.exe"

# up to 13.0.0 it was called Bluesface: a DAW would find the same plugin twice
case "$(basename "$OLDER")" in Bluesface-*)
    cp "$OLDER" "$C/before.exe"; OLDER=""
    nothing_of_before() {
        [ ! -e "$C/Program Files/Bluesface" ] && ! inWine wine reg query 'HKLM\Software\Microsoft\Windows\CurrentVersion\Uninstall\Bluesface' /reg:64 > /dev/null \
            && [ -z "$(find "$C/users" "$C/ProgramData" -name 'Bluesface*.lnk')" ]
    }
    before() {   # <heading> <folders for the old installer> <CLAP> <VST3>
        echo "== In place of Bluesface, $1"
        run "C:\\before.exe /S$2"
        check "Bluesface installed" both "$3" "$4" bluesface
        run 'C:\setup.exe /S'
        check "Bluesglow is in its folders" both "$3" "$4"
        check "Bluesface is gone" none "$3" "$4" bluesface
        check "its uninstaller and its entry in the list of programs, too" nothing_of_before
        check "other plugins are still there" others
        run '"C:\Program Files\Bluesglow\Uninstall.exe" /S'
        for _ in $(seq 40); do [ -e "$C/Program Files/Bluesglow" ] || break; sleep 0.25; done
        check "Bluesglow uninstalled" none "$3" "$4"
    }
    before "standard folders" "" "$CLAP" "$VST3"
    # its installer asked for the folders from 11.0 on
    [ "$(printf '%s\nBluesface-11.0\n' "$(basename "$2" | cut -d- -f1,2)" | sort -V | head -n 1)" = Bluesface-11.0 ] && before "other folders" ' /CLAPDIR="C:\Old one\CLAP" /VST3DIR="C:\Old Vst 3"' "$C/Old one/CLAP" "$C/Old Vst 3"
esac

echo "== Standard folders"
if [ -n "$OLDER" ]; then
    cp "$OLDER" "$C/older.exe"
    run 'C:\older.exe /S'
    check "older version installed" both "$CLAP" "$VST3"
else
    run 'C:\setup.exe /S'
    check "installed" both "$CLAP" "$VST3"
    # versions up to 10.0 did not write down where the plugins are
    for v in ClapDir Vst3Dir; do inWine wine reg delete 'HKLM\Software\Microsoft\Windows\CurrentVersion\Uninstall\Bluesglow' /v $v /f /reg:64 > /dev/null; done
fi

echo "== Other folders"
A="$C/My plugins/CLAP"; B="$C/Vst 3"
run 'C:\setup.exe /S /CLAPDIR="C:\My plugins\CLAP\" /VST3DIR="C:\Vst 3"'
check "both are there" both "$A" "$B"
check "and no longer in the standard folders" none "$CLAP" "$VST3"
check "the folders are written down" [ "$(registered ClapDir) $(registered Vst3Dir)" = 'C:\My plugins\CLAP C:\Vst 3' ]

echo "== Once more, as an update"
: > "$A/bluesglow.clap"; touch "$B/bluesglow.vst3/old-file"
run 'C:\setup.exe /S'
check "in the same folders" both "$A" "$B"
check "nothing in the standard folders" none "$CLAP" "$VST3"
check "with the new files" [ -s "$A/bluesglow.clap" ]
check "and without those of before" [ ! -e "$B/bluesglow.vst3/old-file" ]

echo "== The same folder, written in another way"
run 'C:\setup.exe /S /CLAPDIR="C:\My plugins\..\My plugins\CLAP" /VST3DIR="c:\VST 3\."'
check "both are there" both "$A" "$B"

echo "== Not a folder"
for bad in 'CLAP' 'C:' ''; do
    run "C:\\setup.exe /S /CLAPDIR=\"$bad\""
    code=$?
    check "'$bad' is refused (exit code $code)" [ $code -eq 2 ]
done
check "nothing has changed" both "$A" "$B"

echo "== Uninstalled"
run '"C:\Program Files\Bluesglow\Uninstall.exe" /S'
for _ in $(seq 40); do [ -e "$C/Program Files/Bluesglow" ] || break; sleep 0.25; done
check "both are gone" none "$A" "$B"
check "the folder of the uninstaller, too" [ ! -e "$C/Program Files/Bluesglow" ]
check "and the entry in the list of programs" [ -z "$(registered DisplayName)" ]
check "other plugins are still there" others

[ $FAILED -eq 0 ] && echo "ALL OK" || echo "FAILED"
exit $FAILED
