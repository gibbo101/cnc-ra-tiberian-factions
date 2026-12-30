#!/bin/bash
# Builds and runs TF's tests (docs/testing.md): unit tests, scenes, then AI matches, each played twice and compared.
# Usage: run_tests.sh [--unit | --matches] [--no-build] [--save FILE | --compare FILE]
set -uo pipefail
cd "$(dirname "$0")/.." || exit 1
BUILD="$PWD/build/tf-tests"
BIN="$BUILD/RelWithDebInfo"
JOBS=${TF_TEST_JOBS:-4}
# Low priority, so a run leaves the machine usable.
renice -n 15 -p $$ >/dev/null
unit=1 matches=1 build=1 save="" compare=""
while [ $# -gt 0 ]; do
    case $1 in
    --unit) matches=0 ;;
    --matches) unit=0 ;;
    --no-build) build=0 ;;
    --save) save=$2; shift ;;
    --compare) compare=$2; shift ;;
    *) sed -n '2,3p' "$0"; exit 2 ;;
    esac
    shift
done

# Map, frames, seed and sides of each match.
MATCHES="
scm02ea.ini 40000 11 gdi nod
scm03ea.ini 40000 12 allies soviets
scm02ea.ini 40000 13 tsgdi tsnod
scm04ea.ini 30000 14 nod soviets tsnod
scm06ea.ini 30000 15 gdi tsgdi allies soviets nod tsnod
scm06ea.ini 30000 16 tsnod allies gdi
"

if [ $build = 1 ]; then
    export CMAKE_TOOLCHAIN_FILE=cmake/i686-mingw-w64-toolchain.cmake
    export VC_CXX_FLAGS="-w;-fpermissive;-DTF_DEV_BUILD=0"
    {
        cmake --preset tf-tests &&
            cmake --build build/tf-tests --config RelWithDebInfo --target tf_tests tf_scenes tf_match -j "$JOBS"
    } >"$BUILD.log" 2>&1 || { echo "build failed: $BUILD.log"; grep -m5 'error' "$BUILD.log"; exit 1; }
fi

data="$(python3 scripts/steam_library.py path common/CnCRemastered)/Data/CNCDATA/RED_ALERT"

# Wine gets a home and a prefix of its own, no screen and no sound, so a run touches nothing of the player's.
export HOME="$BUILD/home" WINEPREFIX="$BUILD/wine" WINEDEBUG=-all WAYLAND_DISPLAY=none
export WINEDLLOVERRIDES="mscoree,mshtml=;winepulse.drv,winealsa.drv,wineoss.drv="
unset DISPLAY
mkdir -p "$HOME"
[ -d "$WINEPREFIX/drive_c" ] || wineboot -i >/dev/null 2>&1

failed=0
if [ $unit = 1 ]; then
    wine "$BIN/tf_tests.exe" | tr -d '\r' || failed=1
fi

if [ ! -d "$data" ]; then
    echo "scenes and matches skipped: the Remastered Collection isn't installed"
    exit $failed
fi
export TF_TEST_INSTALL="Z:${data//\//\\}"

if [ $unit = 1 ]; then
    timeout 600 wine "$BIN/tf_scenes.exe" | tr -d '\r' || failed=1
fi

# Plays one match and writes what it printed, then where a crash was in the source.
play() {
    local out=$1; shift
    timeout 1200 wine "$BIN/tf_match.exe" "$@" 2>/dev/null | tr -d '\r' >"$out"
    local where
    where=$(grep -oE 'at [0-9a-f]{8} base .*' "$out") || return 0
    set -- $where
    i686-w64-mingw32-addr2line -Cfpe "$BIN/tf_match.exe" "$2" "${@:5}" | sed 's/^/    /' >>"$out"
}
export -f play
export BIN

if [ $matches = 1 ]; then
    out="$BUILD/matches"
    mkdir -p "$out"
    echo "$MATCHES" | grep -v '^$' | while read -r line; do
        name=$(echo "$line" | tr ' ' '-')
        for run in 1 2; do echo "$out/$name.$run $line"; done
    done | xargs -P "$JOBS" -I{} bash -c 'play {}'
    results=$(echo "$MATCHES" | grep -v '^$' | while read -r line; do
        name=$(echo "$line" | tr ' ' '-')
        if ! grep -q '^side' "$out/$name.1"; then
            echo "FAIL  $line: didn't finish"
            grep -A12 -E 'CRASH|HANG|wouldn' "$out/$name.1"
        elif ! cmp -s "$out/$name.1" "$out/$name.2"; then
            echo "FAIL  $line: two runs differ from $(diff "$out/$name.1" "$out/$name.2" | sed -n 2p)"
        else
            echo "ok    $line: $(grep '^frame' "$out/$name.1" | tail -1)"
        fi
        sed -n 's/^side/      side/p' "$out/$name.1"
    done)
    echo "$results"
    echo "$results" | grep -q '^FAIL' && failed=1
    if [ -n "$save" ]; then
        (cd "$out" && grep -H '^frame' ./*.1) >"$save"
        echo "saved to $save"
    fi
    if [ -n "$compare" ]; then
        if (cd "$out" && grep -H '^frame' ./*.1) | diff "$compare" - | grep -m4 '^[<>]'; then
            echo "FAIL  the matches play differently from $compare"
            failed=1
        else
            echo "ok    the matches play as in $compare"
        fi
    fi
fi
exit $failed
