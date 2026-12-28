#!/bin/bash
# Runs a mission in the built RedAlert.dll with no game, Steam or window, and prints what happens to its objects.
# TF_PROBE_DISC=CD1 or COUNTERSTRIKE reads another disc's missions than Aftermath's. TF_PROBE_MOVES=1 prints every
# watched object once a second, TF_PROBE_CELLS=cell,.. when each player sees a cell,
# TF_PROBE_SIDEBAR=1 what each can build, TF_PROBE_PIXELS=1 where each watched object is drawn, in what order and what
# it rides on, five times a second.
# usage: [TF_PROBE_STRUCTURES=1] mission_probe.sh <mod dir> <map.INI> <coop|USSR|GREECE> <seconds> <TYPE,..|*> [order ..]
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
WORK="${TF_PROBE_DIR:-${TMPDIR:-/tmp}/tf-mission-probe}"
INSTALL="$(dirname "$(dirname "$(python3 "$ROOT/scripts/steam_library.py" path common/CnCRemastered/Data/CONFIG.MEG)")")"
EXE="$WORK/mission_probe.exe"
if [[ ! -f "$EXE" || "$ROOT/scripts/probes/mission_probe.cpp" -nt "$EXE" ]]; then
    mkdir -p "$WORK"
    i686-w64-mingw32-g++ -w -fpermissive -O1 -static -I"$ROOT/redalert" -I"$ROOT" -I"$ROOT/common" \
        "$ROOT/scripts/probes/mission_probe.cpp" -o "$EXE"
fi
# The probe's own Documents, with the dev cheats off, so no player's settings or test flags reach the DLL.
DOCS="$WORK/pfx/drive_c/users/$USER/Documents"
if [[ ! -e "$DOCS" || -L "$DOCS" ]]; then
    env -u DISPLAY -u WAYLAND_DISPLAY WINEPREFIX="$WORK/pfx" WINEDEBUG=-all WINEDLLOVERRIDES="mscoree,mshtml=" wineboot -i
    [[ ! -L "$DOCS" ]] || unlink "$DOCS"
    mkdir -p "$DOCS/CnCRemastered"
    touch "$DOCS/CnCRemastered/tf_dev_off.flag"
fi
win() { echo "Z:${1//\//\\}"; }
env -u DISPLAY -u WAYLAND_DISPLAY WINEPREFIX="$WORK/pfx" WINEDEBUG=-all WINEDLLOVERRIDES="mscoree,mshtml=" \
    wine "$EXE" "$(win "$INSTALL")" "$(win "$(realpath "$1")")" "${@:2}"
