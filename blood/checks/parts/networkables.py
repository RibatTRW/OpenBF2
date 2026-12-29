"""Vehicle, projectile and rest networkable receive and predict behavior.

The same random scripts are played by the real C++ Networkables (cpp/networkables.cpp) and by the
Blood readers and predictors (programs/check_n2), and every field is printed after every call.
"""
import random

import common
from parts import objects

NAME = "networkables"
SOURCES = [
    "Game/Objects/Networkables/ControlPointNetworkable.cpp",
    "Game/Objects/Networkables/DestroyableObjectNetworkable.cpp",
    "Game/Objects/Networkables/EngineNetworkable.cpp",
    "Game/Objects/Networkables/GenericProjectileNetworkable.cpp",
    "Game/Objects/Networkables/ItemNetworkable.cpp",
    "Game/Objects/Networkables/PlayerControlObjectNetworkable.cpp",
    "Game/Objects/Networkables/RotationalBundleNetworkable.cpp",
    "Game/Objects/Networkables/SpringNetworkable.cpp",
    "Game/Objects/Networkables/TargetObjectNetworkable.cpp",
    "Game/Objects/Networkables/TriggerableTargetNetworkable.cpp",
    "Game/Objects/Networkables/KitNetworkable.cpp",
    "IO/Network/NetworkableBase.cpp",
    "IO/BitStream.cpp",
    "Math/Quat.cpp",
    "Math/Mat4.cpp",
    "Math/Vec3.cpp",
]
DAMAGE = ("pkg/game/network/rest/control_point.blood", "bits.take(7)", "bits.take(6)")
FLOAT = [0.0, 1.0, -1.0, 0.5, -0.25, 2.5, -3.75, 10.0, 100.0, 250.0, 1000.0, -1000.0, 0.001, 41.0]
FLOAT_BITS = [0x3dcccccd, 0x3f800000, 0xbf800000, 0x3f000000, 0xbe800000, 0x40200000, 0xc0700000, 0x41200000, 0x42c80000, 0x437a0000, 0x447a0000, 0xc47a0000, 0x3a83126f, 0x42240000]


def fb(v):
    import struct
    return str(struct.unpack("<I", struct.pack("<f", v))[0])


def rf(r):
    return fb(r.choice(FLOAT))


def ri(r, vals):
    return str(r.choice(vals))


def make_setup(r, kind):
    if kind == "cp":
        return [ri(r, [0, 1, 2]), ri(r, [0, 1]), rf(r), rf(r), ri(r, [0, 1]), ri(r, [0, 1]), ri(r, [0, 1, 2]), ri(r, [-2, -1, 0, 1, 2])]
    if kind == "target":
        return [ri(r, [0, 1]), ri(r, [0, 1, 2, 255]), rf(r), rf(r), rf(r), ri(r, [0, 1])]
    if kind == "item":
        return [ri(r, [-1, 0, 1, 7]), ri(r, [0, 1, 2, 100]), ri(r, [0, 1]), ri(r, [-1, 0, 1, 2]), rf(r), rf(r), rf(r), ri(r, [0, 1])]
    if kind == "destroyable":
        return [rf(r), fb(r.choice([10.0, 100.0, 1000.0])), fb(r.choice([0.0, 5.0, 20.0])), rf(r), rf(r), rf(r)]
    if kind == "trigger":
        return [ri(r, [-1, 0, 1, 2]), ri(r, [-1, 0, 1, 5]), rf(r), rf(r), rf(r), ri(r, [0, 1])]
    if kind == "rot":
        vals = [rf(r) for _ in range(3)] + [rf(r) for _ in range(3)] + [rf(r) for _ in range(3)] + [rf(r)]
        vals += [fb(r.choice([1.0, 2.0, 10.0])) for _ in range(3)]
        vals += [ri(r, [0, 1]), ri(r, [0, 1, 2, 64]), ri(r, [0, 1, 2, 64]), ri(r, [0, 1, 2, 64]), ri(r, [0, 1])]
        return vals
    if kind == "engine":
        vals = [rf(r) for _ in range(3)] + [rf(r) for _ in range(3)]
        vals += [ri(r, [-1, 0, 1, 5]), ri(r, [0, 1]), ri(r, [0, 1])]
        vals += [rf(r) for _ in range(8)]
        vals += [ri(r, [0, 1, 16, 20, 32, 36, 128, 160, 200, 255])]
        vals += [ri(r, [0, 1]), ri(r, [1, 2, 4])]
        vals += [fb(r.choice([0.25, 0.5, 2.0])) for _ in range(2)]
        vals += [rf(r) for _ in range(3)]
        vals += [rf(r) for _ in range(3)]
        vals += [rf(r) for _ in range(3)]
        vals += [fb(r.choice([500.0, 1000.0])), fb(r.choice([3000.0, 4000.0]))]
        vals += [rf(r)]
        return vals
    if kind == "spring":
        return [rf(r), rf(r), rf(r), ri(r, [0, 1]), ri(r, [0, 8, 15]), ri(r, [0, 0x80, 0x81, 0xff])]
    if kind == "seat":
        return [ri(r, [0, 1]), ri(r, [0]), ri(r, [0, 1]), ri(r, [0, 1]), ri(r, [0, 1, 2, 3]), ri(r, [-1, 0, 1, 2]), ri(r, [0, 1, 2]), ri(r, [-1, 0, 1]), ri(r, [0, 1, 3]), ri(r, [-1, 0, 1, 2]), ri(r, [0, 1])]
    if kind == "proj":
        return [rf(r), rf(r), rf(r), ri(r, [0, 1]), ri(r, [0, 1]), ri(r, [-32768, -1, 0, 1, 1234, 32767]), rf(r), rf(r), rf(r), ri(r, [0, 1, 7, 100]), fb(r.choice([0.0, 10.0, 100.0, 1000.0])), fb(r.choice([10.0, 100.0, 1000.0])), fb(r.choice([0.0, 5.0, 20.0])), ri(r, [0, 1])]
    return []


KINDS = ["cp", "target", "item", "destroyable", "trigger", "rot", "engine", "spring", "seat", "proj", "kit"]


def script(seed, scenarios, calls):
    r = random.Random(seed)
    lines = []
    for _ in range(scenarios):
        for kind in KINDS:
            lines.append(f"new {kind}")
            args = make_setup(r, kind)
            if args:
                lines.append(f"setup {kind} " + " ".join(args))
            lines.append(f"init {kind}")
            t = 0.0
            for _ in range(calls):
                if r.random() < 0.8:
                    t += r.choice([1.0, 10.0, 33.0, 100.0, 250.0])
                hexbits = bytes(r.getrandbits(8) for _ in range(64)).hex()
                if r.random() < 0.15:
                    hexbits = "ff" * 64
                precision = ri(r, [2, 3]) if kind in ("rot", "engine", "seat") else "3"
                ghost = ri(r, [0, 1]) if r.random() < 0.2 else "0"
                mode = ri(r, [0, 1, 2])
                interp = fb(r.choice([0.0, 50.0, 100.0, 300.0]))
                extrap = fb(r.choice([0.0, 100.0, 1200.0]))
                tick = str(r.choice([0, 1, 10, 1000]))
                comp = [rf(r), rf(r), rf(r)]
                lines.append(f"read {kind} {fb(t)} {ghost} {hexbits} {precision} {tick} {mode} {interp} {extrap} " + " ".join(comp))
                if r.random() < 0.45:
                    now = t + r.choice([0.0, 10.0, 50.0, 100.0, 300.0, 600.0])
                    lines.append(f"predict {kind} {fb(now)} {mode} {interp} {extrap} {tick}")
    return "\n".join(lines) + "\n"


def check(ctx, damaged):
    return [objects.compare(ctx, NAME, "networkables", SOURCES, "check_n2", [DAMAGE] if damaged else [], [()],
                            script(771, 6, 14), "reading and predicting vehicles, projectiles and the remaining networkables, every field after every call")]
