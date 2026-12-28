#!/bin/sh
# Terrain package check: extract the level's height maps and roads, build the C++
# reference oracle, and run the Blood tests against the same 100,000 points.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
BLOOD=${BLOOD:-blood}
GAME=${BF2_BLOOD_DATA:-$HOME/Games/openbf2-blood/game/pr-gaza2}
CXX=${CXX:-c++}
level="$GAME/mods/pr/levels/gaza_2"
work=$(mktemp -d "${TMPDIR:-/tmp}/terrain-check.XXXXXX")
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/data"
unzip -qo "$level/server.zip" heightmapprimary.raw heightmapprimary.mat 'heightmapsecondary_*.raw' -d "$work/data"
unzip -qo "$level/client.zip" 'roads/*_compiled.mesh' -d "$work/data"
"$CXX" -O2 -std=c++17 "$here/oracle.cpp" -o "$work/oracle"
"$work/oracle" "$work/data" "$work/expected.bin"
cd "$here/../.."
BF2_TERRAIN_DATA="$work/data" BF2_TERRAIN_EXPECTED="$work/expected.bin" "$BLOOD" check
BF2_TERRAIN_DATA="$work/data" BF2_TERRAIN_EXPECTED="$work/expected.bin" "$BLOOD" test --show-output
