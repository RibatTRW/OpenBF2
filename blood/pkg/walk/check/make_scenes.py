"""Writes the walk check's scenes from the game's own files into a folder outside the repository.

usage: make_scenes.py <game folder> <output folder> [number of random walks]
Each scene is a real place on gaza_2 with every placed object near it, and input typed below. Random walks
start beside any object, or anywhere on the map, and press anything; the same number gives the same walks.
Angles are degrees, positions metres. Keys: 1 jump, 2 sprint, 4 crouch, 8 prone.
"""
import math, os, random, struct, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gaza import Game

SIZE, STEP, RISE, SEA = 513, 2.0, 0.0025, 17.5
REACH, FAR_REACH = 60.0, 110.0
JUMP, SPRINT, CROUCH, PRONE = 1, 2, 4, 8
# Random walks start at most this far from the middle of the map, so none leaves the central heightmap
# (512 m), the only one either side reads here. Past its edge the engine then has no water, and Blood has.
INSIDE = 380.0

# name: (x, z, height of the feet or None for the ground, yaw, [(ticks, forward, strafe, look x, look y, keys)])
SCENES = {
    'flat': (-106.0, -82.0, None, 0.0, [
        (10, 0, 0, 0, 0, 0), (60, 1, 0, 0, 0, 0), (45, 1, 0, 0, 0, SPRINT), (30, 0, 1, 0, 0, 0),
        (40, 1, 0, 0.3, 0.05, 0), (30, -1, -0.5, 0, 0, 0), (40, 1, 0, 0, 0, CROUCH), (20, 0, 0, 0, 0, 0),
        (2, 0, 0, 0, 0, PRONE), (60, 1, 0, 0, 0, 0), (2, 0, 0, 0, 0, PRONE), (60, 0, 0, 0, 0, 0)]),
    'slope': (402.0, 336.0, None, 180.0, [
        (10, 0, 0, 0, 0, 0), (90, 1, 0, 0, 0, 0), (60, 1, 0, 0, 0, SPRINT), (30, 0, 0, 0, 0, 0),
        (60, -1, 0, 0, 0, 0), (60, 0, 1, 0, 0, 0), (40, 1, 0, 0.5, 0, 0)]),
    'wall': (178.0, -80.7, None, 90.0, [
        (10, 0, 0, 0, 0, 0), (60, 1, 0, 0, 0, 0), (60, 1, 0.6, 0, 0, 0), (30, 1, 0, -0.2, 0, SPRINT),
        (60, 1, -0.8, 0, 0, 0), (30, 1, 0, 0, 0, JUMP), (40, 1, 0, 0, 0, 0)]),
    'stairs': (331.9, -259.1, 22.4, 90.0, [
        (10, 0, 0, 0, 0, 0), (120, 1, 0, 0, 0, 0), (20, 0, 0, 0, 0, 0), (60, -1, 0, 0, 0, 0),
        (60, 1, 0, 0, 0, SPRINT), (40, 0.5, 1, 0, 0, 0)]),
    'jump': (-106.0, -82.0, None, 45.0, [
        (10, 0, 0, 0, 0, 0), (2, 0, 0, 0, 0, JUMP), (50, 0, 0, 0, 0, 0), (40, 1, 0, 0, 0, 0),
        (2, 1, 0, 0, 0, JUMP), (50, 1, 0, 0, 0, 0), (30, 1, 0, 0, 0, SPRINT), (2, 1, 0, 0, 0, SPRINT | JUMP),
        (50, 0, 1, 0, 0, 0), (30, 0, 0, 0, 0, 0)]),
}


def height_at(heights, x, z):
    gx, gz = x / STEP + SIZE // 2, z / STEP + SIZE // 2
    ix, iz = int(gx), int(gz)
    fx, fz = gx - ix, gz - iz
    h = lambda i, j: min(heights[i + j * SIZE], 0xFF00) * RISE
    if fx + fz < 1:
        return h(ix, iz) + fx * (h(ix + 1, iz) - h(ix, iz)) + fz * (h(ix, iz + 1) - h(ix, iz))
    far = h(ix + 1, iz + 1)
    return far + (1 - fx) * (h(ix, iz + 1) - far) + (1 - fz) * (h(ix + 1, iz) - far)


def times(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(3)) for j in range(3)] for i in range(3)]


def matrix(at, turn):
    """Yaw, pitch and roll in degrees to 16 numbers, right, up, forward, position."""
    (sy, cy), (sx, cx), (sz, cz) = [(math.sin(math.radians(a)), math.cos(math.radians(a))) for a in turn]
    m = times(times([[cz, sz, 0], [-sz, cz, 0], [0, 0, 1]], [[1, 0, 0], [0, cx, sx], [0, -sx, cx]]),
              [[cy, 0, -sy], [0, 1, 0], [sy, 0, cy]])
    return [v for row in m for v in row + [0.0]] + list(at) + [1.0]


def random_walk(rnd, solids, heights):
    x, z, floor = rnd.uniform(-INSIDE, INSIDE), rnd.uniform(-INSIDE, INSIDE), 0.0
    if rnd.random() < 0.85:
        _, at, _ = rnd.choice(solids)
        x, z, floor = at[0] + rnd.uniform(-8, 8), at[2] + rnd.uniform(-8, 8), at[1]
    x, z = max(-INSIDE, min(INSIDE, x)), max(-INSIDE, min(INSIDE, z))
    # Some walks begin with a fall of up to eight metres.
    feet = max(height_at(heights, x, z), floor) + rnd.choice([0, 0, 1, 3, 8]) * rnd.random()
    runs, left = [], 600
    while left > 0:
        keys = rnd.choice([0, 0, 0, SPRINT, SPRINT, JUMP, JUMP | SPRINT, CROUCH, PRONE, JUMP | CROUCH])
        ticks = min(left, rnd.randint(1, 6) if keys & (JUMP | PRONE) else rnd.randint(2, 60))
        left -= ticks
        runs.append((ticks, rnd.choice([1, 1, 1, 1, 0.5, -1, 0]), rnd.choice([0, 0, 0, 1, -1, 0.4]),
                     rnd.choice([0, 0, 0, 0.7, -0.7, 2.5]), rnd.choice([0, 0, 0.2, -0.2]), keys))
    return x, z, feet, rnd.uniform(-180, 180), runs


def main(data, out, walks='0'):
    game = Game(data)
    os.makedirs(os.path.join(out, 'meshes'), exist_ok=True)
    raw = game.level.read('heightmapprimary.raw')
    heights = struct.unpack('<%dH' % (SIZE * SIZE), raw)
    for name, body in (('heights.raw', raw), ('surfaces.mat', game.level.read('heightmapprimary.mat'))):
        with open(os.path.join(out, name), 'wb') as f:
            f.write(body)
    materials = game.materials()
    placed = [p for p in game.placed() if game.templates[p[0]]['mesh']]
    scenes = {name: scene + (REACH, placed) for name, scene in SCENES.items()}
    # engine.cpp has no ladders, so the random walks leave them out on both sides.
    solids = [p for p in placed if game.templates[p[0]]['kind'] != 'ladder']
    rnd = random.Random(1)
    for i in range(int(walks)):
        scenes['random%02d' % (i + 1)] = random_walk(rnd, solids, heights) + (FAR_REACH, solids)
    for name, (x, z, feet, yaw, runs, reach, objects) in scenes.items():
        lines = ['field %s/heights.raw %s/surfaces.mat %d %r %r' % (out, out, SIZE, STEP, RISE), 'water %r' % SEA]
        for number, m in sorted(materials.items()):
            lines.append('material %d %r %r %r %d'
                         % (number, m['friction'], m['elasticity'], m['resistance'], m['barbed']))
        # The heights of a soldier's eyes standing, crouched, prone and swimming, from the soldier template.
        lines += ['eye 0 0.47', 'eye 1 -0.05', 'eye 2 -0.63', 'eye 3 0.3']
        meshes, near = {}, []
        for template, at, turn in objects:
            t = game.templates[template]
            if math.hypot(at[0] - x, at[2] - z) > reach:
                continue
            if t['mesh'] not in meshes:
                path = game.unpack_mesh(t['mesh'], os.path.join(out, 'meshes'))
                surfaces = [t['materials'].get(i, 0) for i in range(max(t['materials'], default=-1) + 1)]
                meshes[t['mesh']] = len(meshes)
                lines.append(' '.join(['mesh', path] + [str(s) for s in surfaces]))
            near.append('solid %d %d %s' % (meshes[t['mesh']], t['kind'] == 'ladder',
                                            ' '.join('%.9g' % v for v in matrix(at, turn))))
        y = (height_at(heights, x, z) if feet is None else feet) + 1.02
        lines += near + ['start %r %.6f %r %r' % (x, y, z, yaw)]
        lines += ['run %d %g %g %g %g %d' % r for r in runs]
        with open(os.path.join(out, name + '.scene'), 'w') as f:
            f.write('\n'.join(lines) + '\n')
        if name in SCENES:
            print('%s: %d objects, %d meshes, %d ticks' % (name, len(near), len(meshes), sum(r[0] for r in runs)))


if __name__ == '__main__':
    main(*sys.argv[1:4])
