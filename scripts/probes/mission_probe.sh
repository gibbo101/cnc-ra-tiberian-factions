#!/bin/bash
# Runs a mission in the built RedAlert.dll with no game, Steam or window, and prints what happens to its objects.
# usage: [TF_PROBE_STRUCTURES=1] mission_probe.sh <mod dir> <map.INI> <coop|USSR|GREECE> <seconds> <TYPE,..|*> [order ..]
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
WORK="${TF_PROBE_DIR:-/mnt/linux-data/tmp/tf-mission-probe}"
INSTALL="$(dirname "$(dirname "$(python3 "$ROOT/scripts/steam_library.py" path common/CnCRemastered/Data/CONFIG.MEG)")")"
EXE="$WORK/mission_probe.exe"
if [[ ! -f "$EXE" || "$ROOT/scripts/probes/mission_probe.cpp" -nt "$EXE" ]]; then
    mkdir -p "$WORK"
    i686-w64-mingw32-g++ -w -fpermissive -O1 -static -I"$ROOT/redalert" -I"$ROOT" -I"$ROOT/common" \
        "$ROOT/scripts/probes/mission_probe.cpp" -o "$EXE"
fi
win() { echo "Z:${1//\//\\}"; }
env -u DISPLAY -u WAYLAND_DISPLAY WINEPREFIX="$WORK/pfx" WINEDEBUG=-all WINEDLLOVERRIDES="mscoree,mshtml=" \
    wine "$EXE" "$(win "$INSTALL")" "$(win "$(realpath "$1")")" "${@:2}"
