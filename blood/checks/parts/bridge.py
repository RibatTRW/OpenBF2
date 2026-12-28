"""The messages between the C++ server and the Blood client, checked from both sides.

The Blood tests read made-up messages laid out as Code/BloodBridge/README.md says; the C++ test reads
the same thirty input bytes that the Blood tests pin. Neither shows that a running server writes that
layout: the live run of Code/BloodBridge/check.sh does.
"""
import common
from parts import tests

NAME = "bridge"
DAMAGE = ("pkg/bridge/wire.blood", "let tickets: [u16; 2] = [take_u16(b, mut r)?, take_u16(b, mut r)?]",
          "let tickets: [u16; 2] = [take_u16(b, mut r)? + 1, take_u16(b, mut r)?]")
SERVER_DAMAGE = ("in.forward = readF32(p + 10);", "in.forward = readF32(p + 14);")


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
    return [client, server_reads(ctx, damaged)]
