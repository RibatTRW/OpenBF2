"""Water: scene.Water in Blood against the engine's Terrain water functions in C++.

Both sides play one script: water like gaza_2's and others on six levels, twenty camera places on each, at any time
of play and with soldiers' shadows about. They answer with the wave time, colour, shore value and every cell of the
sheet: its place, shader and lightmap. Every word is held against the other.
"""
import random
import struct

from parts import lights
from parts.lights import ENGINE, PLACES, place, words

NAME = "water"
DAMAGE = ("pkg/scene/water.blood", "near(low, high, eye) && touched(shadows, low, high)", "near(low, high, eye)")


def sources():
    return [*lights.sources(), *(ENGINE / path for path in ("Geom/Terrain.cpp", "Geom/TerrainDraw.cpp", "Geom/QuadPatch.cpp"))]


def level(r, quality, own):
    """gaza_2's own numbers, or any others."""
    if own:
        numbers = [17.5, 75.0, -0.5, -0.5, 0.184314, 0.247059, 0.333333, 0.0, 0.32, 0.0]
        size, wide, deep, count = 128, 2.0, 2.0, 4
    else:
        numbers = [r.uniform(-5, 40), r.uniform(5, 200), r.uniform(-1, 1), r.uniform(-1, 1), r.random(), r.random(), r.random(),
                   r.choice([0.0, r.uniform(-0.5, 0.5)]), r.uniform(0, 1), r.choice([0.0, r.uniform(-3, 3)])]
        size, wide, deep, count = r.choice([(64, 1.0, 1.0, 8), (32, 1.3, 0.9, 16), (16, 0.7, 0.7, 5), (128, 4.0, 2.0, 4)])
    lowest = [numbers[0] + r.uniform(-12, 6) for _ in range(count * count)]
    return numbers[0], [words(quality, r.choice([8, 8, 5]), *numbers, size, wide, deep, count, *lowest)]


def frame(r, sea, x, y, z, yaw, pitch):
    if r.random() < 0.2:
        y = sea + r.uniform(-4, 1)
    out = [struct.pack("<d", r.choice([0.0, r.uniform(0, 60), r.uniform(0, 7200), r.uniform(0, 2e6)])),
           words(r.choice([1.0, 0.9, 1.2217305]), r.choice([0.5625, 0.75, 0.625]), 0.1, r.choice([600.0, 1000.0, 1800.0]),
                 *place(x, y, z, yaw, pitch, r.choice([0.0, 0.0, 6.0])))]
    count = r.choice([0, 1, 2, 6, 12])
    # Some lie past the 40 metres within which the water takes them.
    away = r.choice([40, 120])
    out.append(words(int(r.random() < 0.85), count))
    for _ in range(count):
        size = r.choice([2.0, 9.0, 30.0])
        out.append(words(size, size, 0.0, r.uniform(30.0, 90.0), *place(
            x + r.uniform(-away, away), max(sea, y - 30) + r.uniform(5, 40), z + r.uniform(-away, away), r.uniform(0, 360), r.uniform(-90, -20))))
    return b"".join(out)


def script(seed=4157):
    r = random.Random(seed)
    out = [words(8)]
    for number, quality in enumerate([3, 3, 0, 1, 2, 4, 3, 0]):
        sea, text = level(r, quality, number in (0, 2))
        out += [*text, words(len(PLACES)), *(frame(r, sea, *at) for at in PLACES)]
    return b"".join(out)


def check(ctx, damaged):
    return [lights.play(ctx, NAME, damaged, DAMAGE, sources(), script(), 50, 8 * len(PLACES),
                        "wave time and frames, colour, shore value and each cell's place, shader and lightmap at 20 gaza_2 "
                        "places on eight levels; the time is one choice of cells")]
