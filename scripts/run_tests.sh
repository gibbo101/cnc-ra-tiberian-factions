#!/bin/bash
# Builds and runs TF's tests (docs/testing.md): unit tests, scenes and missions, then AI matches, each played twice.
# Usage: run_tests.sh [--unit | --matches] [--no-build] [--save FILE | --compare FILE]
set -uo pipefail
caller=$PWD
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
    --save) save=$(cd "$caller" && realpath -m "$2"); shift ;;
    --compare) compare=$(cd "$caller" && realpath -e "$2") || exit 2; shift ;;
    *) sed -n '2,3p' "$0"; exit 2 ;;
    esac
    shift
done
[ $matches = 0 ] && [ -n "$save$compare" ] && { echo "--save and --compare need the matches"; exit 2; }
mkdir -p "$BUILD"

# Map, frames, seed and sides of each match.
MATCHES="
scm02ea.ini 40000 11 gdi nod
scm03ea.ini 40000 12 allies soviets
scm02ea.ini 40000 13 tsgdi tsnod
scm04ea.ini 30000 14 nod soviets tsnod
scm06ea.ini 30000 15 gdi tsgdi allies soviets nod tsnod
scm06ea.ini 30000 16 tsnod allies gdi
"

# Map, frames and computer house of each mission, whose harvest is boosted; plain keeps to the map's own keys.
MISSIONS="
TFTC4003.INI 12000 BadGuy
TFTC4003.INI 12000 BadGuy plain
TFTC4003.INI 12000 BadGuy solo
TFTC4017.INI 12000 GoodGuy
TFBA3001.INI 12000 USSR
TFBA3017.INI 12000 Greece
ts_harvest.ini 12000 Germany plain
ts_harvest.ini 12000 France plain
ts_harvest.ini 12000 France
"

if [ $build = 1 ]; then
    export CMAKE_TOOLCHAIN_FILE=cmake/i686-mingw-w64-toolchain.cmake
    export VC_CXX_FLAGS="-w;-fpermissive;-DTF_DEV_BUILD=0"
    {
        cmake --preset tf-tests &&
            cmake --build build/tf-tests --config RelWithDebInfo --target tf_tests tf_scenes tf_mission tf_match -j "$JOBS"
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

# Runs a program of checks. One that stops before its closing count has failed, whatever its exit code.
run_checks() {
    local said
    said=$(timeout 600 wine "$BIN/$1.exe" 2>/dev/null | tr -d '\r')
    echo "$said"
    grep -qE '^[0-9]+ tests, 0 failed$' <<<"$said" || { echo "FAIL  $1"; failed=1; }
}

if [ $unit = 1 ]; then
    run_checks tf_tests
fi

if [ ! -d "$data" ]; then
    echo "scenes and matches skipped: the Remastered Collection isn't installed"
    [ $unit = 1 ] && [ -z "$save$compare" ] || failed=1
    exit $failed
fi
export TF_TEST_INSTALL="Z:${data//\//\\}"

# Reads what a program printed and tells where in the source it crashed or hung, if it did.
locate() {
    local where
    where=$(grep -oE 'at [0-9a-f]{8} base .*') || return 0
    set -- "$1" $where
    i686-w64-mingw32-addr2line -Cfpe "$BIN/$1.exe" "$3" "${@:6}" | sed 's/^/    /'
}
export -f locate
export BIN

# Plays one mission and tells how it went; one that stops before its closing line has failed.
mission() {
    local said
    said=$(timeout 300 wine "$BIN/tf_mission.exe" "$@" 2>/dev/null </dev/null | tr -d '\r')
    if grep -q '^mission .* ok$' <<<"$said"; then
        echo "ok    $*: $(tail -1 <<<"$said")"
    else
        echo "FAIL  $*"
        sort <<<"$said" | uniq -c | head -12
        locate tf_mission <<<"$said"
    fi
}
export -f mission

if [ $unit = 1 ]; then
    run_checks tf_scenes
    results=$(echo "$MISSIONS" | grep -v '^$' | xargs -P "$JOBS" -I{} bash -c 'mission {}') || failed=1
    echo "$results"
    grep -q '^FAIL' <<<"$results" && failed=1
fi

# Plays one match and writes what it printed, then where a crash was in the source.
play() {
    local out=$1; shift
    timeout 1200 wine "$BIN/tf_match.exe" "$@" 2>/dev/null | tr -d '\r' >"$out"
    local where
    where=$(locate tf_match <"$out")
    [ -z "$where" ] || echo "$where" >>"$out"
}
export -f play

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
            grep -v '^frame' "$out/$name.1" | head -30
        elif ! cmp -s "$out/$name.1" "$out/$name.2"; then
            echo "FAIL  $line: two runs differ from $(diff "$out/$name.1" "$out/$name.2" | sed -n 2p)"
        else
            echo "ok    $line: $(grep '^frame' "$out/$name.1" | tail -1)"
        fi
        sed -n 's/^side/      side/p' "$out/$name.1"
    done)
    echo "$results"
    grep -q '^FAIL' <<<"$results" && failed=1
    sums="$out/sums"
    echo "$MATCHES" | grep -v '^$' | while read -r line; do
        sed -n "s/^frame/$line: frame/p" "$out/$(echo "$line" | tr ' ' '-').1"
    done >"$sums"
    if [ -n "$save" ]; then
        if [ $failed = 0 ]; then cp "$sums" "$save" && echo "saved to $save"; else echo "not saved: a test failed"; fi
    fi
    if [ -n "$compare" ]; then
        if [ -s "$sums" ] && cmp -s "$compare" "$sums"; then
            echo "ok    the matches play as in $compare"
        else
            echo "FAIL  the matches play differently from $compare, first here:"
            diff "$compare" "$sums" | grep -m4 '^[<>]'
            failed=1
        fi
    fi
fi
exit $failed
