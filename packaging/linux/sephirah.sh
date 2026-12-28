#!/bin/sh
# Starts Sephirah on Linux with Wine, or with Proton through umu-launcher. Keep this file beside sephirah.exe.
#   ./sephirah.sh             Wine if it is installed, else umu-run
#   ./sephirah.sh --proton    umu-run
# Everything Wine needs is kept in ~/.local/share/sephirah. Set WINEPREFIX for another place, WINE for another Wine.

here=$(dirname "$(readlink -f "$0")")
data="${XDG_DATA_HOME:-$HOME/.local/share}/sephirah"

say() {
    echo "$1" >&2
    if [ ! -t 2 ]; then                     # started from a file manager: nobody sees the line above
        if command -v zenity >/dev/null 2>&1; then zenity --error --title=Sephirah --text="$1" 2>/dev/null
        elif command -v kdialog >/dev/null 2>&1; then kdialog --title Sephirah --error "$1" 2>/dev/null
        elif command -v xmessage >/dev/null 2>&1; then xmessage "$1" 2>/dev/null
        fi
    fi
}

cd "$here" || exit 1
if [ ! -f sephirah.exe ]; then
    say "sephirah.exe not found. Keep sephirah.sh in the same folder."
    exit 1
fi

with=wine
if [ "$1" = --proton ]; then
    with=proton
    shift
elif ! command -v "${WINE:-wine}" >/dev/null 2>&1; then
    with=proton
fi

if [ $with = proton ]; then
    if ! command -v umu-run >/dev/null 2>&1; then
        say "Wine not found. Install Wine, or umu-launcher, or add sephirah.exe to Steam as a non-Steam game and turn on Proton. See README.md, Linux and Steam Deck."
        exit 1
    fi
    export WINEPREFIX="${WINEPREFIX:-$data/proton}" GAMEID="${GAMEID:-umu-default}"
    mkdir -p "$WINEPREFIX"
    exec umu-run "$here/sephirah.exe" "$@"
fi

wine="$data/wine"
if grep -q -m1 '^#arch=win32' "$wine/system.reg" 2>/dev/null; then wine="$data/wine64"; fi          # made by a Wine of 32 bits, for Sephirah before 0.9.2
export WINEPREFIX="${WINEPREFIX:-$wine}"
export WINEDEBUG="${WINEDEBUG:--all}"
export WINEDLLOVERRIDES="${WINEDLLOVERRIDES:-mscoree,mshtml=;winemenubuilder.exe=d}"        # no questions about Mono and Gecko, no entries in the desktop's menu
mkdir -p "$WINEPREFIX"
before=$(stat -c %Y sephirah.log 2>/dev/null || echo 0)
start=$(date +%s)
"${WINE:-wine}" sephirah.exe "$@"
result=$?
after=$(stat -c %Y sephirah.log 2>/dev/null || echo 0)
if [ $result -ne 0 ] && [ "$after" -lt "$start" ] && [ "$after" = "$before" ]; then        # it never got as far as its log
    say "Wine could not start Sephirah. It is a 64-bit program and needs 64-bit Wine (often called wine64). See README.md, Linux and Steam Deck."
fi
exit $result
