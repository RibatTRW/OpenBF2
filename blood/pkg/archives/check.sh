#!/bin/bash
# Checks pkg/archives against Project Reality's Gaza data using Python's zipfile and independent
# DDS/TGA decoders as the oracle. Usage: check.sh [game/pr-gaza2 folder]
set -u

DIR="$(cd "$(dirname "$0")" && pwd)"
BLOOD_ROOT="$(cd "$DIR/../.." && pwd)"
BLOOD_BIN="${BLOOD:-blood}"
DATA="${1:-${BF2_BLOOD_DATA:-$HOME/Games/openbf2-blood/game/pr-gaza2}}"
MOD="$DATA/mods/pr"

if ! command -v "$BLOOD_BIN" >/dev/null 2>&1; then
    echo "blood compiler not found; set BLOOD=/path/to/blood" >&2
    exit 2
fi
if [ ! -d "$MOD" ]; then
    echo "Project Reality mod folder not found: $MOD" >&2
    exit 2
fi

TMP="$(mktemp -d "${TMPDIR:-/tmp}/archives-check.XXXXXX")"
trap 'rm -rf "$TMP"' EXIT
fail=0

echo "== archives unit tests =="
if ! (cd "$BLOOD_ROOT" && "$BLOOD_BIN" test pkg/archives/archives_tests.blood); then
    echo "UNIT TESTS FAILED"
    fail=1
fi

echo "== build checker =="
if ! (cd "$BLOOD_ROOT" && "$BLOOD_BIN" build archives_check.main -o "$TMP/check"); then
    echo "BUILD FAILED"
    exit 1
fi

echo "== oracle (Python zipfile and independent picture readers) =="
if ! python3 "$DIR/oracle.py" manifest "$MOD" "$TMP/expected.tsv" "$TMP/tex_paths.txt" "$TMP/tex_expected.tsv" "$TMP/summary.json"; then
    echo "ORACLE FAILED"
    exit 1
fi

echo "== manifest from Blood =="
if ! "$TMP/check" manifest "$MOD" > "$TMP/actual.tsv" 2> "$TMP/manifest.err"; then
    echo "BLOOD MANIFEST FAILED"
    cat "$TMP/manifest.err"
    exit 1
fi
cat "$TMP/manifest.err"

echo "== compare every file's bytes =="
if cmp -s "$TMP/expected.tsv" "$TMP/actual.tsv"; then
    echo "manifest matches: $(wc -l < "$TMP/actual.tsv") files, all sizes and SHA-256 equal"
else
    echo "MANIFEST MISMATCH"
    python3 - "$TMP/expected.tsv" "$TMP/actual.tsv" <<'PY'
import sys
a = open(sys.argv[1], encoding="utf-8").read().splitlines()
b = open(sys.argv[2], encoding="utf-8").read().splitlines()
print("expected lines", len(a), "actual lines", len(b))
sa, sb = set(a), set(b)
only_a = sorted(sa - sb)[:10]
only_b = sorted(sb - sa)[:10]
print("only oracle:", len(sa - sb))
for x in only_a: print("  -", x)
print("only blood:", len(sb - sa))
for x in only_b: print("  +", x)
PY
    fail=1
fi

echo "== pictures used by gaza_2 =="
if ! "$TMP/check" textures "$MOD" "$TMP/tex_paths.txt" > "$TMP/tex_actual.tsv" 2> "$TMP/textures.err"; then
    echo "BLOOD TEXTURE CHECK FAILED"
    cat "$TMP/textures.err"
    exit 1
fi
cat "$TMP/textures.err"
if cmp -s "$TMP/tex_expected.tsv" "$TMP/tex_actual.tsv"; then
    echo "textures match: $(wc -l < "$TMP/tex_actual.tsv") pictures, sizes, formats, mip offsets and bytes equal"
else
    echo "TEXTURE MISMATCH"
    diff -u "$TMP/tex_expected.tsv" "$TMP/tex_actual.tsv" | head -40
    fail=1
fi

echo "== damaged archives =="
SRC="$MOD/levels/gaza_2/objects_client.zip"
for mode in truncate corrupt; do
    python3 "$DIR/oracle.py" damage-copy "$SRC" "$TMP/bad.zip" "$mode"
    out="$("$TMP/check" damage "$TMP/bad.zip" 2>&1)"
    rc=$?
    echo "$mode: rc=$rc $out"
    if [ "$rc" -ne 0 ] || ! printf '%s' "$out" | grep -q '^caught:'; then
        echo "DAMAGED INPUT NOT CAUGHT ($mode)"
        fail=1
    fi
done
out="$("$TMP/check" damage "$SRC" 2>&1)"
rc=$?
echo "intact control: rc=$rc $out"
if [ "$rc" -ne 1 ] || ! printf '%s' "$out" | grep -q '^not caught'; then
    echo "CONTROL ARCHIVE NOT READ CLEANLY"
    fail=1
fi

echo "== counts =="
python3 - "$TMP/summary.json" "$TMP/actual.tsv" "$TMP/tex_actual.tsv" <<'PY'
import json, sys
s = json.load(open(sys.argv[1]))
actual = sum(1 for _ in open(sys.argv[2], encoding="utf-8"))
tex = sum(1 for _ in open(sys.argv[3], encoding="utf-8"))
print(f"files: oracle {s['files']}, blood {actual}, bytes {s['bytes']}")
print(f"pictures: {s['textures']} (dds {s['dds']}, tga {s['tga']}), formats {s['texture_formats']}, blood lines {tex}")
if s["texture_errors"]:
    print("oracle texture errors:", s["texture_errors"][:5])
PY

if [ "$fail" -eq 0 ]; then
    echo "ALL CHECKS PASSED"
else
    echo "CHECKS FAILED"
fi
exit "$fail"
