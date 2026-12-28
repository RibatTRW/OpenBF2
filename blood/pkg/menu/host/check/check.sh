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

echo "== menu unit tests =="
if ! (cd "$BLOOD_ROOT" && "$BLOOD_BIN" test pkg/menu/menu_tests.blood); then
    echo "UNIT TESTS FAILED"
    exit 1
fi

echo "== build C++ oracle =="
if ! make -C "$DIR" -f engine.mk WORK="$TMP/oracle-build" >"$TMP/oracle-build.log" 2>&1; then
    echo "ORACLE BUILD FAILED"
    tail -30 "$TMP/oracle-build.log"
    exit 1
fi

echo "== build Blood checker =="
if ! (cd "$BLOOD_ROOT" && "$BLOOD_BIN" build menu.host.main -o "$TMP/host-check") >"$TMP/blood-build.log" 2>&1; then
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
