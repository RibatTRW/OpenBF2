"""Moving shadows: scene.shadow_pass in Blood against the shadow pass of the engine's LightManager in C++.

Both sides play one script: twenty camera places on gaza_2 and other suns, with soldiers and vehicles around. They
answer with who casts, the box around all casters, each caster's own shadow box, the matrices of the shadow map
and what the shadows may fall on, and every word is held against the other.
"""
import random

from parts import lights
from parts.lights import ENGINE, PLACES, place, words

NAME = "shadows"
DAMAGE = ("pkg/scene/shadows.blood", "let far = SHADOW_DISTANCE + c.radius", "let far = SHADOW_DISTANCE + c.radius * 0.5")
CASTS, SEEN, OFF, MESH, SOLID, WATER, ROUND_IN_COVER, ROUND_IN_MATRIX, ROUND = (1 << i for i in range(9))
# gaza_2's own sun, then a low morning sun and one straight above.
SUNS = [(-0.501456, -0.611777, -0.611777), (0.93, -0.12, 0.35), (0.0, -1.0, 0.0), (-0.3, -0.9, 0.31)]


def sources():
    return [ENGINE / path for path in (
        "Game/Objects/Visual/LightSource.cpp", "Game/Objects/Visual/LightSourceTemplate.cpp", "Math/Mat4.cpp",
        "Platform/Gfx/Metal/D3DXMath.cpp", "Scene/Object/QuadTreeCuller.cpp", "Scene/Object/ObjectManager.cpp")]


def to_camera(m):
    """World to camera, for the rows and place of a camera's world matrix."""
    turned = [m[c * 4 + r] for r in range(3) for c in range(3)]
    moved = [-sum(m[12 + k] * m[c * 4 + k] for k in range(3)) for c in range(3)]
    return [*turned[0:3], 0.0, *turned[3:6], 0.0, *turned[6:9], 0.0, *moved, 1.0]


def body(r, has, where, size):
    wide, tall, deep = (s * r.uniform(0.8, 1.2) for s in size)
    low = (-wide * r.uniform(0.4, 0.6), -tall * r.uniform(0.0, 0.5), -deep * r.uniform(0.4, 0.6))
    high = (low[0] + wide, low[1] + tall, low[2] + deep)
    radius = max(sum(c * c for c in corner) ** 0.5 for corner in (low, high)) * r.uniform(1.0, 1.3)
    return words(has, radius, *where, *low, *high)


def mover(r, x, y, z):
    soldier = r.random() < 0.5
    size = (0.7, 1.8, 0.6) if soldier else r.choice([(2.4, 2.0, 5.2), (3.6, 2.9, 7.4), (9.0, 4.0, 14.0), (0.2, 0.2, 0.9)])
    away = r.choice([6.0, 25.0, 45.0, 70.0])
    at = (x + r.uniform(-away, away), y + r.uniform(-4, 3), z + r.uniform(-away, away))
    yaw = r.uniform(0, 360)
    has = CASTS | SEEN | MESH | SOLID
    if soldier and r.random() < 0.7:
        has |= ROUND
    for flag, chance in ((CASTS, 0.08), (SEEN, 0.05), (OFF, 0.03), (MESH, 0.06), (SOLID, 0.12), (WATER, 0.04),
                         (ROUND_IN_COVER, 0.1), (ROUND_IN_MATRIX, 0.1)):
        if r.random() < chance:
            has ^= flag
    out = [body(r, has, place(*at, yaw, r.uniform(-15, 15), r.uniform(-8, 8)), size)]
    parts = r.choice([0, 1, 3, 6])
    out.append(words(parts))
    for k in range(parts):
        has = SEEN | MESH | (SOLID if r.random() < 0.8 else 0) | (OFF if r.random() < 0.1 else 0)
        if r.random() < 0.1:
            has &= ~SEEN
        spot = [a + r.uniform(-s, s) * 0.6 for a, s in zip(at, size)]
        out += [words(r.randrange(k + 1)), body(r, has, place(*spot, yaw + r.uniform(-90, 90), r.uniform(-60, 60)), [s * 0.4 for s in size])]
    return b"".join(out)


def script(seed=4156, rounds=6):
    r = random.Random(seed)
    out = [words(rounds * len(PLACES))]
    for turn in range(rounds):
        for x, y, z, yaw, pitch in PLACES:
            sky = SUNS[turn % len(SUNS)] if turn else SUNS[0]
            # The engine keeps the sky light and the sun apart; on most levels they shine the same way.
            sun = sky if r.random() < 0.7 else r.choice(SUNS)
            camera = place(x, y, z, yaw, pitch, r.choice([0.0, 0.0, 5.0]))
            out.append(words(*sky, *sun, r.choice([1.0, 0.9, 1.2217305]), r.choice([1.7777778, 1.3333334, 0.75]), 0.1,
                             r.choice([600.0, 1000.0]), *camera, *to_camera(camera)))
            count = r.choice([0, 1, 5, 20, 40])
            out += [words(count), *(mover(r, x, y, z) for _ in range(count))]
            out.append(words(40))
            for _ in range(40):
                at = (x + r.uniform(-120, 120), y + r.uniform(-20, 10), z + r.uniform(-120, 120))
                out.append(body(r, SEEN | SOLID, place(*at, r.uniform(0, 360), 0), r.choice([(1.0, 3.0, 1.0), (12.0, 8.0, 16.0)])))
    return b"".join(out)


def check(ctx, damaged):
    return [lights.play(ctx, NAME, damaged, DAMAGE, sources(), script(), 50, 6 * len(PLACES),
                        "who casts, their boxes, the shadow map's matrices and what they fall on, at 20 gaza_2 places "
                        "with up to 40 soldiers and vehicles, six times; the time is one whole choice")]
