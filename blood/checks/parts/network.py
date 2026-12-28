"""The Blood client on the C++ server: every soldier position it receives against the server's own log.

The game's own network protocol is not ported; the two talk over the local bridge (Code/BloodBridge).
"""
import re

import common
from live import server

NAME = "network"
DAMAGE = ("pkg/bridge/wire.blood", "z: take_f32(b, mut r)? }", "z: take_f32(b, mut r)? + 0.001 }")


def check(ctx, damaged):
    client = "Blood client, C++ server"
    reverse = common.Row(NAME, "C++ client, Blood server", note="there is no Blood server yet")
    if not ctx.live:
        return [common.Row(NAME, client, note="needs a running C++ server; run with --live"), reverse]
    _, printed = server.play(ctx, "damaged" if damaged else "first", [DAMAGE] if damaged else [])
    found = re.search(r"(\d+) soldier positions equal the server's, of (\d+) soldiers on (\d+) ticks; "
                      r"(\d+) differ or are missing, (\d+) are not the server's", printed)
    if not found:
        raise common.Failed(f"the round gave no position comparison: {printed.strip()[-400:]}")
    same, soldiers, ticks, missing, extra = (int(v) for v in found.groups())
    note = f"soldier positions over the local bridge: {soldiers} soldiers, {ticks} ticks, {server.SECONDS} s of play"
    return [common.Row(NAME, client, same + missing, missing + extra, note=note), reverse]
