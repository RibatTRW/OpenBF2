#!/bin/bash
# The bridge's checks. The client is in Blood; the server and its bots are in C++.
#
#   Code/BloodBridge/check.sh                       message layout on both sides, in seconds
#   Code/BloodBridge/check.sh --live SERVER [SECS]  also plays on a real server (90 seconds)
#
# SERVER is a server folder outside the repository that holds bf2 and mods/pr. BLOOD names the Blood
# compiler. OUT keeps the logs and the recording; it must be outside the repository too.
# The server runs in a network of its own, so no port of this computer is used.
set -u
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
blood=${BLOOD:-blood}
out=${OUT:-$(mktemp -d)}
mkdir -p "$out"
failed=0
step() { local name=$1; shift; if "$@"; then echo "ok      $name"; else echo "FAILED  $name"; failed=1; fi; }

step "C++ reads the client's message" bash -c '"${CXX:-g++}" -std=gnu++14 -o "$1/wire_test" "$2/tests/wire_test.cpp" && "$1/wire_test"' _ "$out" "$here"
cd "$repo/blood" || exit 1
step "Blood: types and ownership" "$blood" check pkg/bridge
step "Blood: messages and recordings" "$blood" test pkg/bridge
step "Blood: the test player builds" "$blood" build bridge_check.main -o "$out/bridge"
step "Blood reads the soldiers that the server's own code writes" bash -c '"${CXX:-g++}" -std=gnu++14 -o "$1/soldiers_test" "$2/tests/soldiers_test.cpp" &&
    "$1/soldiers_test" "$1/made-up.bin" "$1/made-up.server" && "$1/bridge" soldiers "$1/made-up.bin" "$1/made-up.client" &&
    "$1/bridge" compare "$1/made-up.server" "$1/made-up.client"' _ "$out" "$here"
[ "${1:-}" = --live ] || { [ $failed = 0 ] && echo passed; exit $failed; }

server=$(cd "$2" && pwd) || exit 1
seconds=${3:-90}
export BF2_BLOOD_BRIDGE=$out/bridge.sock
rm -f "$out"/{bridge.sock,server.soldiers,client.soldiers,session.bin}
(
    cd "$server" && export BF2_BLOOD_BRIDGE_LOG=$out/server.soldiers TERM=xterm BF2_ROUND_TRACE=1 &&
    exec unshare -rn sh -c 'ip link set lo up; exec setpriv --pdeathsig KILL timeout -k 5 "$0" script -qec "exec ./bf2 +modPath mods/pr +ai 1 +config ${CONFIG:-mods/pr/settings/ssbots.con} +mapList ${MAPLIST:-mods/pr/settings/ml.con} 2>\"$1\"" /dev/null' \
        $((seconds + 200)) "$out/server.err" </dev/null >"$out/server.out" 2>&1
) &
job=$!
trap 'kill $job 2>/dev/null; wait $job 2>/dev/null' EXIT

step "play: spawn, turn, walk, fire, die, respawn" \
    "$out/bridge" play "$seconds" --record "$out/session.bin" --soldiers "$out/client.soldiers"
step "the server is still running" kill -0 $job
step "soldiers received equal the server's: place, kit, weapon, aim and zoom" "$out/bridge" compare "$out/server.soldiers" "$out/client.soldiers"
step "the recording reads back" "$out/bridge" check "$out/session.bin"

# One damaged byte in the middle: the version byte of a message.
refuses_damage() {
    cp "$out/session.bin" "$out/damaged.bin" && printf '\377' | dd of="$out/damaged.bin" bs=1 seek=20 conv=notrunc status=none &&
        ! "$out/bridge" check "$out/damaged.bin"
}
step "a recording with one damaged byte is refused" refuses_damage
[ $failed = 0 ] && echo passed
exit $failed
