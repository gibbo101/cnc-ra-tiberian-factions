#!/bin/sh
# Checks tf_hpath.cpp natively against brute-force shortest paths on open, maze and random 253x253 grids, and its
# incremental rebuild against a full one (docs/megamaps.md). Exits non-zero on any wrong answer.
set -e
here=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d)
cp "$here"/shim/*.h "$here/../../../redalert/tf_hpath.cpp" "$here/../../../redalert/tf_hpath.h" "$work/"
g++ -std=c++17 -O2 -I"$work" -o "$work/hpath_test" "$here/hpath_test.cpp" "$work/tf_hpath.cpp"
"$work/hpath_test"
