#!/usr/bin/env python3
"""Writes a small soldier of our own (no game data) and the tests' recorded numbers.

make_small.py files <folder>             writes the soldier's files and calls.txt into <folder>
make_small.py blood <folder> <recorded>  prints small.blood; <recorded> is what the C++ program
                                         wrote for calls.txt
"""
import math
import os
import struct
import sys

LYING = "objects/soldiers/common/animations/3p/3p_reviveonback.baf"


def turn(axis, degrees):
    half = math.radians(degrees) / 2
    x, y, z = axis
    s = math.sin(half)
    return (x * s, y * s, z * s, math.cos(half))


def skeleton(bones):
    out = struct.pack("<II", 2, len(bones))
    for name, parent, q, at in bones:
        raw = name.encode() + b"\0"
        out += struct.pack("<H", len(raw)) + raw + struct.pack("<h7f", parent, *q, *at)
    return out


def animation(tracks, frames, bits=14):
    """tracks: bone -> frame number -> (rotation, place in metres)."""
    out = struct.pack("<IH", 4, len(tracks)) + b"".join(struct.pack("<H", b) for b in tracks)
    out += struct.pack("<IB", frames, bits)
    for at in tracks.values():
        body = b""
        words = 0
        for c in range(7):
            v = []
            for f in range(frames):
                q, p = at(f)
                v.append(round(q[c] * 32767) if c < 4 else round(p[c - 4] * ((1 << bits) - 1)))
            # Two run blocks where the channel moves, so a reader must follow the block chain.
            if len(set(v)) == 1:
                block = struct.pack("<BBh", 128 | frames, 0, v[0])
            else:
                a, b = v[: frames // 2], v[frames // 2 :]
                block = struct.pack("<BB%dh" % len(a), len(a), len(a) + 1, *a)
                block += struct.pack("<BB%dh" % len(b), len(b), 0, *b)
            body += struct.pack("<H", len(block) // 2) + block
            words += len(block) // 2
        out += struct.pack("<H", words) + body
    return out


X = (1, 0, 0)


def legs(hip, swing, frames, lean=0.0):
    def bend(sign):
        return lambda f: swing * sign * math.sin(2 * math.pi * f / frames)

    return {
        1: lambda f: (turn(X, lean), (0.0, hip + 0.02 * math.sin(2 * math.pi * f / frames) * (swing > 0), 0.0)),
        2: lambda f: (turn(X, bend(1)(f)), (0.1, -0.45, 0.0)),
        3: lambda f: (turn(X, bend(-0.5)(f)), (0.0, -0.44, 0.02)),
    }


def arm(height, swing=0.0, frames=1):
    return {4: lambda f: (turn((0, 0, 1), swing * f), (0.2, height, 0.1 + 0.03 * f * (swing > 0)))}


def mesh():
    """One triangle: a corner on bone 1, one half on bones 1 and 2, one on bone 2."""
    out = struct.pack("<II13x", 0, 11) + struct.pack("<II", 1, 1)
    layout = [(0, 2, 0), (12, 0, 1), (16, 4, 2), (20, 2, 3), (32, 1, 5), (40, 2, 6)]
    out += struct.pack("<I", len(layout) + 1)
    for offset, kind, what in layout:
        out += struct.pack("<4H", 0, offset, kind, what)
    out += struct.pack("<4H", 255, 0, 17, 0)
    corners = [((0.0, 1.0, 0.0), 1.0, 0, 1), ((0.0, 0.5, 0.0), 0.5, 0, 1), ((0.1, 0.5, 0.0), 0.0, 0, 1)]
    out += struct.pack("<III", 4, 52, 3)
    for at, weight, a, b in corners:
        out += struct.pack("<3ff4B3f2f3f", *at, weight, a, b, 0, 0, 0.0, 0.0, 1.0, 0.25, 0.75, 1.0, 0.0, 0.0)
    out += struct.pack("<I3H", 3, 0, 1, 2)
    out += struct.pack("<6f", 0.0, 0.5, 0.0, 0.1, 1.0, 0.0)
    out += struct.pack("<II", 1, 2)
    for bone, place in ((1, (0.0, -1.0, 0.0)), (2, (-0.1, -0.5, 0.0))):
        bind = [1.0, 0, 0, 0, 0, 1.0, 0, 0, 0, 0, 1.0, 0, *place, 1.0]
        out += struct.pack("<I16f", bone, *bind)

    def text(s):
        return struct.pack("<I", len(s)) + s.encode()

    out += struct.pack("<I", 1) + text("skinnedmesh.fx") + text("Skin")
    out += struct.pack("<I", 1) + text("small\\cloth.dds")
    return out + struct.pack("<4I8x", 0, 0, 3, 3)


# Names and numbers are made up. "root", "face_dead" and the path of the lying animation are the ones the code
# asks for; a PoseTrigger's children are the standing, crouching and lying stances, in that order.
BODY = """
animationSystem.createAnimation small/stand.baf
animationSystem.createAnimation small/run.baf
animationSystem.createAnimation small/sprint.baf
animationSystem.createAnimation small/crouch.baf
animationSystem.createAnimation small/prone.baf
animationSystem.createAnimation %s
animationSystem.createAnimation small/jaw.baf

animationSystem.createBundle toy_idle
animationBundle.fadeInTime 0.25
animationBundle.fadeOutTime 0.15
animationBundle.addAnimation small/stand.baf

animationSystem.createBundle toy_jog
animationBundle.fadeInTime 0.35
animationBundle.fadeOutTime 0.15
animationBundle.addAnimation small/run.baf

animationSystem.createBundle toy_dash
animationBundle.fadeInTime 0.45
animationBundle.addAnimation small/sprint.baf

animationSystem.createBundle toy_low
animationBundle.addAnimation small/crouch.baf

animationSystem.createBundle toy_flat
animationBundle.addAnimation small/prone.baf

animationSystem.createTrigger Trigger toy_halt
animationTrigger.addBundle toy_idle

animationSystem.createTrigger MovementTrigger toy_moving
animationTrigger.addBundle toy_jog
animationTrigger.valueHolder toy_jog_speeds

animationSystem.createTrigger ForwardTrigger toy_rushing
animationTrigger.addBundle toy_dash
animationTrigger.valueHolder toy_dash_speeds

animationSystem.createTrigger Trigger toy_upright
animationTrigger.fadeInTime 0.35
animationTrigger.addChild toy_halt
animationTrigger.addChild toy_moving
animationTrigger.addChild toy_rushing

animationSystem.createTrigger Trigger toy_crouching
animationTrigger.fadeInTime 0.35
animationTrigger.addBundle toy_low

animationSystem.createTrigger Trigger toy_lying
animationTrigger.fadeInTime 0.35
animationTrigger.addBundle toy_flat

animationSystem.createTrigger PoseTrigger toy_stance
animationTrigger.addChild toy_upright
animationTrigger.addChild toy_crouching
animationTrigger.addChild toy_lying

animationSystem.createTrigger Trigger root
animationTrigger.addChild toy_stance

animationSystem.createBundle toy_limp_jaw
animationBundle.isLooping 0
animationBundle.addAnimation small/jaw.baf

animationSystem.createTrigger Trigger face_dead
animationTrigger.addBundle toy_limp_jaw

animationSystem.createTrigger Trigger toy_everything
animationTrigger.addChild root
animationTrigger.addChild face_dead
""" % LYING

ITEM = """
animationSystem.createAnimation small/hold.baf
animationSystem.createAnimation small/fire.baf
animationSystem.createAnimation small/reload.baf

animationSystem.createBundle toy_grip
animationBundle.addAnimation small/hold.baf

animationSystem.createBundle toy_shot
animationBundle.fadeInTime 0
animationBundle.isLooping 0
animationBundle.fadeOutTime 0.15
animationBundle.abruptPlayback 1
animationBundle.addAnimation small/fire.baf

animationSystem.createBundle toy_refill
animationBundle.fadeInTime 0.15
animationBundle.isLooping 0
animationBundle.fadeOutTime 0.15
animationBundle.addAnimation small/reload.baf

animationSystem.createTrigger Trigger toy_rest
animationTrigger.addBundle toy_grip

animationSystem.createTrigger MessageTrigger toy_shooting
animationTrigger.addBundle toy_shot
animationTrigger.message 1

animationSystem.createTrigger MessageTrigger toy_refilling
animationTrigger.addBundle toy_refill
animationTrigger.message 2

animationSystem.createTrigger Trigger root
animationTrigger.addChild toy_rest
animationTrigger.addChild toy_shooting
animationTrigger.addChild toy_refilling

animationSystem.createTrigger Trigger toy_everything
animationTrigger.addChild root
"""

HOLDERS = """
AnimationSystem.createValueHolder toy_jog_speeds
AnimationValueHolder.values 0.2 3.4 5.5
AnimationSystem.createValueHolder toy_dash_speeds
AnimationValueHolder.values 4.5 6.8 90
"""

SKELETON = [
    ("root", -1, (0, 0, 0, 1), (0, 0, 0)),
    ("hip", 0, (0, 0, 0, 1), (0, 1.0, 0)),
    ("knee", 1, turn(X, 5), (0.1, -0.45, 0)),
    ("foot", 2, (0, 0, 0, 1), (0, -0.44, 0.02)),
    ("arm", 1, turn((0, 1, 0), 30), (0.2, 0.5, 0.1)),
    ("jaw", 1, (0, 0, 0, 1), (0, 0.6, 0.08)),
]

FILES = {
    "small/setup.ske": skeleton(SKELETON),
    "small/stand.baf": animation(legs(0.95, 0, 4), 4),
    "small/run.baf": animation(legs(0.9, 35, 8, 12), 8),
    "small/sprint.baf": animation(legs(0.8, 60, 6, 20), 6),
    "small/crouch.baf": animation(legs(0.55, 0, 4), 4),
    "small/prone.baf": animation(legs(0.2, 0, 4, 80), 4),
    LYING: animation(legs(0.1, 0, 2, -85), 2),
    "small/jaw.baf": animation({5: lambda f: (turn(X, 20), (0.0, 0.58, 0.08))}, 2),
    "small/hold.baf": animation(arm(0.45), 4),
    "small/fire.baf": animation(arm(0.6, 2, 8), 8),
    "small/reload.baf": animation(arm(0.3, 1, 36), 36),
    "small/cloth.skinnedmesh": mesh(),
    "small/body.inc": BODY.encode(),
    "small/item.inc": ITEM.encode(),
    "small/holders.inc": HOLDERS.encode(),
}

STAGES = """ske small/setup.ske
anim small/stand.baf 1 -1 0
anim small/run.baf 1 -1 0
anim small/sprint.baf 0 -1 0
anim small/reload.baf 1 -1 0
anim small/run.baf 1 2 0
"""
for time in (0.0, 0.05, 0.13, 0.31):
    STAGES += f"rest\nstage 1 1 {time} 0 1 -1 0\nsettle 1\nout\n"
STAGES += "rest\nstage 1 1 0.07 0.3 1 2 0.11\nstage 0.5 3 0.1 0 1 -1 0\nsettle 1\nout\n"
STAGES += "stage 1 2 0.2 0 0.6 -1 0\nsettle 0.5\nout\n"
# Seven part-weight stages on the same bones: only the last five count.
STAGES += "rest\n" + "".join(f"stage 0.4 {k % 3} {0.03 * k} 0 1 -1 0\n" for k in range(7)) + "settle 1\nout\n"
STAGES += "rest\nstage 1 0 0 0 1 -1 0\nstage 0.7 4 0.1 0 1 -1 0\nsettle 1\nout\n"

ACTS = "ske small/setup.ske\nholders small/holders.inc\nsystem small/body.inc\nsystem small/item.inc\nready\n"


def steps(count, speed, out):
    text = ""
    for _ in range(count):
        text += f"move 0 0.05 0 0 1 {speed} 0 0 0\nlead 0 1 1\nsync 1 0\nstep 1 0.05\nstep 0 0.05\napply 0 0\napply 1 0\napply 0 1\n"
        text += "out\n" if out else ""
    return text


ACTS += steps(3, 0, True) + steps(4, 3.5, True) + "hold 1 1\n" + steps(3, 3.5, True) + "release 1 1\nonce 1 2\n"
ACTS += steps(4, 6.5, True) + "pose 0 1\n" + steps(3, 0, True)

CALLS = {"stages.txt": STAGES, "acts.txt": ACTS}


def main():
    folder = sys.argv[2]
    if sys.argv[1] == "files":
        for name, data in FILES.items():
            path = os.path.join(folder, name)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "wb") as f:
                f.write(data)
        for name, text in CALLS.items():
            with open(os.path.join(folder, name), "w") as f:
                f.write(text)
        return
    print("namespace soldiers\n")
    print("/// Written by check/make_small.py: a small soldier of our own, and the bone matrices the C++")
    print("/// client's code gives for the calls beside them. Every file is written out in hex.")
    print("pub fn small_files() -> Vec<(str, str)> {\n    [")
    for name, data in FILES.items():
        print(f'        ("{name}", "{data.hex()}"),')
    print("    ]\n}\n")
    for name in CALLS:
        with open(os.path.join(sys.argv[3], name + ".bin"), "rb") as f:
            recorded = f.read()
        key = name.split(".")[0].upper()
        print(f'const {key}: str = "{CALLS[name].encode().hex()}"')
        print(f'const {key}_RECORDED: str = "{recorded.hex()}"')


main()
