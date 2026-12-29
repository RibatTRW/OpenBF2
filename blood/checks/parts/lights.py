"""Nearby lights: scene.Lights in Blood against the engine's LightManager, XpCoordinator and light sources in C++.

Both sides play one script: levels full of lights, twenty camera places on gaza_2, lights switched, moved and taken
out between them, and after each place the lists of lights. Every word either side answers is held against the other.
"""
import math
import random
import struct

import common
from parts.terrain import FLAGS

NAME = "lights"
DAMAGE = ("pkg/scene/lights.blood", "d < reach * reach && l.fits(required, forbidden)",
          "d < reach * l.reach() && l.fits(required, forbidden)")
ENGINE = common.REPO / "Code/BF2"
CLIENT = [*FLAGS, "-DBF2_GFX_DXVK=1", "-DBF2_IMAGE_RENDDX9=1", f"-include{ENGINE}/Core/BuildConfig.h",
          f"-include{ENGINE}/Core/PlatformCompat.h"]
INCLUDES = [ENGINE / "Platform/Gfx/MacInclude", ENGINE / "Platform/Gfx/Include", ENGINE]
LINK = ["-Wl,--gc-sections", "-Wl,--unresolved-symbols=ignore-all"]

# Where the camera stands on gaza_2, in metres, with its yaw and pitch in degrees.
PLACES = [
    (-396.0, 31.0, -118.0, 0, 0), (-396.0, 31.0, -118.0, 90, -10), (-310.5, 28.4, -60.25, 200, 5), (-120.0, 24.0, 40.0, 45, -5),
    (0.0, 30.0, 0.0, 0, -89), (12.5, 22.0, 180.0, 135, 0), (150.0, 26.0, 95.5, 270, 12), (301.0, 19.0, -212.0, 315, -3),
    (420.0, 18.2, -460.0, 180, 0), (480.0, 60.0, -500.0, 225, -30), (-505.0, 45.0, 505.0, 315, -20), (-250.0, 90.0, 300.0, 10, -60),
    (-81.0, 23.5, -333.0, 77, 2), (64.0, 21.0, -64.0, 1, 1), (230.0, 140.0, 230.0, 123, -45), (-444.0, 17.6, 12.0, 260, 0),
    (333.3, 25.0, 333.3, 33, 33), (-20.0, 22.0, 260.0, 181, -1), (510.0, 200.0, 0.0, 270, -15), (-1.0, 21.5, -140.0, 359, 60),
]


def words(*values):
    return b"".join(struct.pack("<f", v) if isinstance(v, float) else struct.pack("<I", v) for v in values)


def place(x, y, z, yaw, pitch, roll=0.0):
    """A camera's world matrix: rows are right, up, forward and place."""
    a, b, c = (math.radians(v) for v in (yaw, pitch, roll))
    forward = (math.sin(a) * math.cos(b), math.sin(b), math.cos(a) * math.cos(b))
    right = (math.cos(a), 0.0, -math.sin(a))
    up = tuple(forward[(i + 1) % 3] * right[(i + 2) % 3] - forward[(i + 2) % 3] * right[(i + 1) % 3] for i in range(3))
    turned = [tuple(math.cos(c) * r + math.sin(c) * u for r, u in zip(right, up)),
              tuple(math.cos(c) * u - math.sin(c) * r for r, u in zip(right, up)), forward]
    return [*(float(v) for row in turned for v in (*row, 0.0)), float(x), float(y), float(z), 1.0]


def light(r, kind=None):
    x, y, z, _, _ = r.choice(PLACES)
    has = r.getrandbits(12) & ~7 | (r.randrange(4) if kind is None else kind) | (4 if r.random() < 0.85 else 0)
    spread = r.choice([5.0, 30.0, 120.0])
    where = place(x + r.uniform(-spread, spread), y + r.uniform(-3.0, 12.0), z + r.uniform(-spread, spread),
                  r.uniform(0, 360), r.uniform(-90, 20))
    return words(has, r.uniform(0.2, 1.6), r.choice([2.0, 8.0, 15.5, 40.0, r.uniform(1.0, 90.0)]), *where,
                 r.choice([-1.0, -1.0, 0.0, 0.97, r.random()]))


def question(r, x, y, z):
    kind = r.randrange(4)
    # What the engine asks for the lights of meshes, terrain and undergrowth and for lamps, then any mask at all.
    required, forbidden = r.choice([(0x909, 0), (0xB09, 0), (0x1809, 0x4), (0x11, 0), (0x7FFFFFFF, 0), (0, 0),
                                    (1 << r.randrange(17), 0), (r.getrandbits(17) & r.getrandbits(17), 1 << r.randrange(17))])
    if kind < 2:
        return words(kind, required, forbidden)
    return words(kind, required, forbidden, x + r.uniform(-20, 20), y + r.uniform(-4, 4), z + r.uniform(-20, 20),
                 r.choice([0.0, 1.5, 12.0, 90.5]), r.choice([1, 2, 4, 8]))


def script(seed=4155, levels=6, lights=70):
    r = random.Random(seed)
    out = [words(levels)]
    for level in range(levels):
        out.append(words(level % 2, lights))
        # Every second level has mostly point and spot lights, so that more than three want to cast at once.
        out += [light(r, r.choice([1, 2]) if level > 1 else None) for _ in range(lights)]
        out.append(words(30))
        for _ in range(30):
            x, y, z, _, _ = r.choice(PLACES)
            out.append(words(x + r.uniform(-40, 40), y + r.uniform(-5, 5), z + r.uniform(-40, 40), r.uniform(0.3, 25.0)))
        out.append(words(len(PLACES)))
        gone = set()
        for x, y, z, yaw, pitch in PLACES:
            changes = []
            for _ in range(r.randrange(5)):
                which, what = r.randrange(lights), r.randrange(4)
                if which in gone:
                    continue
                if what == 2:
                    gone.add(which)
                changes.append(words(what, which))
                if what == 3:
                    changes[-1] += words(x + r.uniform(-9, 9), y + r.uniform(-2, 2), z + r.uniform(-9, 9))
            out += [words(len(changes)), *changes]
            out.append(words(r.choice([300.0, 300.0, 80.0, 0.0]), r.choice([1.0, 0.9, 1.2217305]), r.choice([1.7777778, 1.3333334, 0.75]),
                             0.1, r.choice([600.0, 1000.0, 1500.0]), *place(x, y, z, yaw, pitch, r.choice([0.0, 0.0, 7.0]))))
            asked = [question(r, x, y, z) for _ in range(12)]
            out += [words(len(asked)), *asked]
    return b"".join(out)


def play(ctx, part, damaged, damage, sources, text, repeat, cases, note):
    """Builds cpp/<part>.cpp and programs/check_<part>, plays both the same script and compares every word."""
    folder = ctx.work / part
    folder.mkdir(parents=True, exist_ok=True)
    engine = folder / "cpp"
    if not engine.exists():
        ctx.cxx_compile([common.CHECKS / f"cpp/{part}.cpp", *sources], CLIENT, engine, includes=INCLUDES, link=LINK)
    tag = "damaged" if damaged else "clean"
    port = folder / f"blood-{tag}"
    if not port.exists():
        ws = ctx.workspace(f"{part}-{tag}", mutations=[damage] if damaged else [], programs=[f"check_{part}"])
        ctx.blood_build(ws, f"check_{part}.main", port)
    (folder / "script").write_bytes(text)
    answers, times = [], []
    for name, program in (("cpp", engine), (tag, port)):
        out = folder / f"{name}.out"
        printed = ctx.run([program, folder / "script", out, repeat]).stdout.split()
        answers.append(out.read_bytes())
        times.append(float(printed[1]))
        if len(answers[-1]) != int(printed[0]) * 4 or not answers[-1]:
            raise common.Failed(f"{part}: the {name} side wrote {len(answers[-1]) // 4} of {printed[0]} words")
    mine, theirs = answers[1], answers[0]
    # A list that came out longer or shorter moves every word behind it, so a different length counts as well.
    differ = sum(mine[i:i + 4] != theirs[i:i + 4] for i in range(0, min(map(len, answers)), 4)) + abs(len(mine) - len(theirs)) // 4
    return common.Row(part, "functions", cases, differ, times[0], times[1],
                      f"{len(theirs) // 4:,} words compared; {note}")


def sources():
    return [ENGINE / path for path in (
        "Geom/LightMerger.cpp", "Game/Objects/Visual/LightSource.cpp", "Game/Objects/Visual/LightSourceTemplate.cpp",
        "Game/Objects/ObjectTemplate.cpp", "Scene/Object/Object.cpp", "Math/Frustum.cpp", "Math/Mat4.cpp",
        "Platform/Gfx/Metal/D3DXMath.cpp")]


def check(ctx, damaged):
    return [play(ctx, NAME, damaged, DAMAGE, sources(), script(), 200, 6 * len(PLACES),
                 "camera volume, lights in view, casting lights and questions at 20 gaza_2 places on six sets of 70 "
                 "lights; the time is one look through all lights")]
