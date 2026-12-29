#!/bin/bash
# Checks the Blood menu host against the C++ client SwiffHost on a scripted walk.
# Usage: check.sh [--mutate]
set -u

DIR="$(cd "$(dirname "$0")" && pwd)"
BLOOD_ROOT="$(cd "$DIR/../../../.." && pwd)"
BLOOD_BIN="${BLOOD:-blood}"

if ! command -v "$BLOOD_BIN" >/dev/null 2>&1; then
    echo "blood compiler not found; set BLOOD=/path/to/blood" >&2
    exit 2
fi

TMP="$(mktemp -d "${TMPDIR:-/tmp}/menu-host-check.XXXXXX")"
trap 'rm -rf "$TMP"' EXIT
mkdir -p "$TMP/blood-tmp"
export TMPDIR="$TMP/blood-tmp"

echo "== blood check =="
if ! (cd "$BLOOD_ROOT" && "$BLOOD_BIN" check pkg/menu); then
    echo "BLOOD CHECK FAILED"
    exit 1
fi

echo "== menu and host unit tests, ten runs each without cache =="
for run in 1 2 3 4 5 6 7 8 9 10; do
    if ! (cd "$BLOOD_ROOT" && BLOOD_NO_VERDICT_CACHE=1 "$BLOOD_BIN" test pkg/menu/menu_tests.blood pkg/menu/host/host_tests.blood) >/dev/null; then
        echo "UNIT TESTS FAILED on run $run"
        exit 1
    fi
done
echo "10 runs passed"

echo "== build C++ oracle =="
if ! make -C "$DIR" -f engine.mk WORK="$TMP/oracle-build" >"$TMP/oracle-build.log" 2>&1; then
    echo "ORACLE BUILD FAILED"
    tail -30 "$TMP/oracle-build.log"
    exit 1
fi

echo "== build Blood checker =="
if ! (cd "$BLOOD_ROOT" && "$BLOOD_BIN" build --dev menu.host.main -o "$TMP/host-check") >"$TMP/blood-build.log" 2>&1; then
    echo "BLOOD CHECKER BUILD FAILED"
    tail -30 "$TMP/blood-build.log"
    exit 1
fi

if [ "${1:-}" = "--mutate" ]; then
    python3 "$DIR/compare.py" --oracle "$TMP/oracle-build/oracle" --blood-bin "$TMP/host-check" \
        --work "$TMP/compare" --mutate --blood-build "$BLOOD_BIN"
else
    python3 "$DIR/compare.py" --oracle "$TMP/oracle-build/oracle" --blood-bin "$TMP/host-check" \
        --work "$TMP/compare"
fi
