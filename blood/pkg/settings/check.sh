#!/bin/bash
# Checks pkg/settings against the C++ client's own settings classes and console bindings.
# Usage: check.sh [profiles-dir] [pr-game-dir] [bf2-game-dir]
set -u

DIR="$(cd "$(dirname "$0")" && pwd)"
BLOOD_ROOT="$(cd "$DIR/../.." && pwd)"
BLOOD_BIN="${BLOOD:-blood}"
PROFILES="${1:-${BF2_BLOOD_PROFILES:-$HOME/Games/openbf2-blood/cpp-client/state/OpenBF2/Profiles}}"
PR_GAME="${2:-${BF2_BLOOD_DATA:-$HOME/Games/openbf2-blood/game/pr-gaza2}}"
BF2_GAME="${3:-$HOME/Games/openbf2-blood/game/bf2-demo-150}"

if ! command -v "$BLOOD_BIN" >/dev/null 2>&1; then
    echo "blood compiler not found; set BLOOD=/path/to/blood" >&2
    exit 2
fi
if [ ! -d "$PROFILES" ]; then
    echo "profiles folder not found: $PROFILES" >&2
    exit 2
fi

TMP="$(mktemp -d "${TMPDIR:-/tmp}/settings-check.XXXXXX")"
trap 'rm -rf "$TMP"' EXIT
fail=0

echo "== settings unit tests =="
if ! (cd "$BLOOD_ROOT" && "$BLOOD_BIN" test pkg/settings/settings_tests.blood); then
    echo "UNIT TESTS FAILED"
    fail=1
fi

echo "== build oracle (C++ client settings classes) =="
if ! make -C "$DIR/check" -f engine.mk WORK="$TMP/oracle-build" >"$TMP/oracle-build.log" 2>&1; then
    echo "ORACLE BUILD FAILED"
    tail -30 "$TMP/oracle-build.log"
    exit 1
fi

echo "== build Blood checker =="
if ! (cd "$BLOOD_ROOT" && "$BLOOD_BIN" build settings.main -o "$TMP/settings-check"); then
    echo "BLOOD CHECKER BUILD FAILED"
    exit 1
fi

echo "== profile and controls parity =="
ARGS=(
    --oracle "$TMP/oracle-build/oracle"
    --blood-bin "$TMP/settings-check"
    --profiles "$PROFILES"
    --work "$TMP/compare"
)
if [ -f "$BF2_GAME/mods/bf2/Settings/controls.con" ]; then
    ARGS+=(--controls "$BF2_GAME/mods/bf2/Settings/controls.con")
fi
if [ -f "$PR_GAME/mods/pr/settings/controls.con" ]; then
    ARGS+=(--controls "$PR_GAME/mods/pr/settings/controls.con")
fi
if ! python3 "$DIR/check/compare.py" "${ARGS[@]}"; then
    fail=1
fi

if [ "$fail" -eq 0 ]; then
    echo "ALL SETTINGS CHECKS PASSED"
else
    echo "SETTINGS CHECKS FAILED"
fi
exit "$fail"
