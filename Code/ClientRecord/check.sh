#!/bin/bash
# The checks of the client's recordings.
#
#   Code/ClientRecord/check.sh          what the client writes, the reader reads back, in seconds
#   Code/ClientRecord/check.sh FOLDER   also reads what play.py --record left in FOLDER: the whole
#                                       recording, its packets against the network's, and one damaged byte
set -u
here=$(cd "$(dirname "$0")" && pwd)
failed=0
step() { local name=$1; shift; if "$@"; then echo "ok      $name"; else echo "FAILED  $name"; failed=1; fi; }

step "the reader gives back what the client's code writes" python3 -m unittest discover "$here/tests"
if [ $# -gt 0 ]; then
    record=$1/client.record
    step "the recording reads to its end" "$here/read.py" check "$record"
    step "its packets are the bytes on the network" "$here/read.py" packets "$record" "$1/server.packets"

    # One damaged byte in the middle of the file.
    names_the_damage() {
        local copy at byte
        copy=$(mktemp) && cp "$record" "$copy" || return 1
        at=$(($(stat -c %s "$record") / 2))
        byte=$(od -An -tu1 -j$at -N1 "$record")
        printf "\\$(printf %03o $((byte ^ 1)))" | dd of="$copy" bs=1 seek=$at conv=notrunc status=none
        ! "$here/read.py" check "$copy" && ! "$here/read.py" compare "$record" "$copy"
        local status=$?
        rm -f "$copy"
        return $status
    }
    step "a damaged byte is named by its tick and its field" names_the_damage
fi
[ $failed = 0 ] && echo passed
exit $failed
