"""The messages between the C++ server and the Blood client, checked from both sides.

The Blood tests read made-up messages laid out as Code/BloodBridge/README.md says; the C++ test reads
the same thirty input bytes that the Blood tests pin. A third program writes made-up soldiers through
the server's own Wire.h, and Blood reads their kits, weapons, aim and zoom back. None of them shows
that a running server fills the messages in rightly: the live run of Code/BloodBridge/check.sh does.
"""
import re

import common
from parts import tests

NAME = "bridge"
DAMAGE = ("pkg/bridge/wire.blood", "let tickets: [u16; 2] = [take_u16(b, mut r)?, take_u16(b, mut r)?]",
          "let tickets: [u16; 2] = [take_u16(b, mut r)? + 1, take_u16(b, mut r)?]")
SERVER_DAMAGE = ("in.forward = readF32(p + 10);", "in.forward = readF32(p + 14);")

SOLDIER_DAMAGE = ("pkg/bridge/wire.blood", "aim: take_f32(b, mut r)?", "aim: 0.0 - take_f32(b, mut r)?")


def client_reads_soldiers(ctx, damaged):
    out = ctx.work / "bridge" / ("soldiers-damaged" if damaged else "soldiers")
    out.mkdir(parents=True, exist_ok=True)
    ctx.cxx_compile([common.REPO / "Code/BloodBridge/tests/soldiers_test.cpp"], ["-std=gnu++14", "-O2"], out / "writes")
    ws = ctx.workspace(out.name, mutations=[SOLDIER_DAMAGE] if damaged else [])
    bridge = ctx.blood_build(ws, "bridge_check.main", out / "bridge")
    ctx.run([out / "writes", out / "made-up.bin", out / "server.txt"])
    ctx.run([bridge, "soldiers", out / "made-up.bin", out / "client.txt"])
    r = ctx.run([bridge, "compare", out / "server.txt", out / "client.txt"], ok=(0, 1))
    found = re.search(r"(\d+) soldiers equal .*; (\d+) differ or are missing, (\d+) are not", r.stdout + r.stderr)
    if not found:
        raise common.Failed(f"no comparison of soldiers: {(r.stdout + r.stderr).strip()[-300:]}")
    same, missing, extra = map(int, found.groups())
    return common.Row(NAME, "client reads soldiers", same + missing, missing + extra,
                      note="place, kit, kit number, weapon, aim and zoom, as the server's own Wire.h writes them")


def server_reads(ctx, damaged):
    out = ctx.work / "bridge" / ("damaged" if damaged else "clean")
    (out / "tests").mkdir(parents=True, exist_ok=True)
    header = (common.REPO / "Code/BloodBridge/Wire.h").read_text()
    if damaged:
        if header.count(SERVER_DAMAGE[0]) != 1:
            raise common.Failed("the damage for Wire.h no longer applies")
        header = header.replace(*SERVER_DAMAGE)
    (out / "Wire.h").write_text(header)
    (out / "tests/wire_test.cpp").write_text((common.REPO / "Code/BloodBridge/tests/wire_test.cpp").read_text())
    ctx.cxx_compile([out / "tests/wire_test.cpp"], ["-std=gnu++14", "-O2"], out / "wire_test")
    r = ctx.run([out / "wire_test"], ok=(0, 1))
    return common.Row(NAME, "server reads input", 1, r.returncode,
                      note="the C++ server's reading of the player's message; a whole test program is one case")


def check(ctx, damaged):
    client = tests.run(ctx, NAME, "pkg/bridge", DAMAGE if damaged else None,
                       "the client's message tests, on made-up messages", kind="client reads state")
    return [client, server_reads(ctx, damaged), client_reads_soldiers(ctx, damaged)]
