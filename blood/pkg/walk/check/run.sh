#!/bin/sh
# Walks a soldier over gaza_2 in Blood and compares the path with the C++ engine's.
#
# usage: check/run.sh [engine | record]
#   (nothing)  compares with the engine paths kept in check/paths, every tenth tick
#   engine     builds the C++ engine's own soldier and compares every tick, and 200 random walks, 20 falls,
#              20 meetings of soldiers, 20 crowds and 70 ladder climbs too
#   record     as engine, and writes check/paths again
#
# Needs blood 0.0.26 and python3 on PATH, and BF2_BLOOD_DATA, the game folder. Unpacked game files, the
# built programs and the full paths go to WALK_WORK, a folder outside the repository (default: a new
# temporary folder, removed at the end). A C++ build takes several minutes and up to 8 GB.
set -eu
mode=${1:-recorded}
check=$(cd "$(dirname "$0")" && pwd)
: "${BF2_BLOOD_DATA:?set it to the game folder}"
if [ -z "${WALK_WORK:-}" ]; then
    WALK_WORK=$(mktemp -d)
    trap 'rm -rf "$WALK_WORK"' EXIT
fi
mkdir -p "$WALK_WORK/used" "$WALK_WORK/scenes" "$WALK_WORK/engine"
py="python3 -B -I"
failed=0

(cd "$check/../../.." && blood build walk_check.main -o "$WALK_WORK/walk")
walk=$WALK_WORK/walk

# Every collision mesh gaza_2 uses has to open.
wanted=$($py "$check/unpack_meshes.py" "$BF2_BLOOD_DATA" "$WALK_WORK/used")
opened=$("$walk" open "$WALK_WORK/used" | tail -1)
echo "gaza_2 uses $wanted meshes: $opened"
case $opened in "opened $wanted, refused 0;"*) ;; *) failed=1 ;; esac

# A mesh cut off in the middle has to be refused.
mkdir -p "$WALK_WORK/damaged"
whole=$WALK_WORK/used/gaza_wall_block.collisionmesh
head -c $(($(wc -c < "$whole") / 2)) "$whole" > "$WALK_WORK/damaged/half.collisionmesh"
damaged=$("$walk" open "$WALK_WORK/damaged")
echo "half a mesh: $(echo "$damaged" | head -1)"
case $damaged in *"opened 0, refused 1;"*) ;; *) failed=1 ;; esac

counts=0
if [ "$mode" != recorded ]; then
    counts="200 20 20 20 45 25"
    make -s -j"${JOBS:-8}" -C "$WALK_WORK/engine" -f "$check/engine.mk"
fi
rm -f "$WALK_WORK"/scenes/*.scene
$py "$check/make_scenes.py" "$BF2_BLOOD_DATA" "$WALK_WORK/scenes" $counts
: > "$WALK_WORK/same.txt"
for scene in "$WALK_WORK"/scenes/*.scene; do
    name=$(basename "$scene" .scene)
    "$walk" replay "$scene" > "$WALK_WORK/$name.blood.txt"
    path=$check/paths/$name.txt
    if [ "$mode" != recorded ]; then
        path=$WALK_WORK/$name.engine.txt
        "$WALK_WORK/engine/engine" "$scene" > "$path"
        case $name in *[0-9])
            if $py "$check/compare.py" "$name" "$path" "$WALK_WORK/$name.blood.txt" > "$WALK_WORK/answer.txt"; then
                echo "$name" >> "$WALK_WORK/same.txt"
            else
                cat "$WALK_WORK/answer.txt"
                failed=1
            fi
            continue ;;
        esac
        if [ "$mode" = record ]; then
            mkdir -p "$check/paths"
            awk '$1 % 10 == 0 { print } { last = $0; n = $1 } END { if (n % 10) print last }' "$path" > "$check/paths/$name.txt"
        fi
    fi
    if [ "$name" = wall ]; then wall=$path; fi
    $py "$check/compare.py" "$name" "$path" "$WALK_WORK/$name.blood.txt" || failed=1
done

if [ "$mode" != recorded ]; then
    for kind in random fall meeting crowd ladder corner; do
        all=$(ls "$WALK_WORK/scenes" | grep -c "^$kind[0-9]*\.scene$" || true)
        same=$(grep -c "^$kind[0-9]*$" "$WALK_WORK/same.txt" || true)
        echo "$kind: $same of $all the same on every number"
        if [ "$all" = 0 ]; then failed=1; fi
    done
fi

# With the walls taken out of the scene the path has to differ.
grep -v '^solid' "$WALK_WORK/scenes/wall.scene" > "$WALK_WORK/no_wall.scene"
"$walk" replay "$WALK_WORK/no_wall.scene" > "$WALK_WORK/no_wall.blood.txt"
answer=0
$py "$check/compare.py" no_wall "$wall" "$WALK_WORK/no_wall.blood.txt" || answer=$?
if [ $answer != 3 ]; then
    echo "the comparison missed the missing wall"
    failed=1
fi
if [ $failed = 0 ]; then echo "walk check passed"; else echo "walk check FAILED"; fi
exit $failed
