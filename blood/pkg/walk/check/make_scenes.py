"""Writes the walk check's scenes from the game's own files into a folder outside the repository.

usage: make_scenes.py <game folder> <output folder> [random walks [falls [meetings [crowds [ladders [corners]]]]]]
Each scene is a real place on gaza_2 with every placed object near it, and input typed below. Random walks
start beside any object, anywhere on the map or at the edges of its height maps, and press anything. Falls
start high in the air with a weapon in the hands. Meetings are two soldiers walking into each other: in every
second one the other soldier only follows recorded places, as everybody else's does on a client. Crowds are
five soldiers, one of them far away. Ladders are climbs up, down, half way and off, on the level's own ladders.
Corners are climbs with something in the way, or with a turn or a jump just before. The same numbers give the
same scenes. Angles are degrees, positions metres. Keys: 1 jump, 2 sprint, 4 crouch, 8 prone.
"""
import math, os, random, re, struct, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gaza import Game

SEA = 17.5
# The level's nine height maps in the order it loads them:
# (file, surface file or None, samples a side, metres between them, metres per unit, bits, place east, place north)
MAPS = [('heightmapprimary', 'heightmapprimary', 513, 2.0, 0.0025, 16, 0, 0)] + [
    ('heightmapsecondary_' + name, None, 257, 4.0, 0.64, 8, x, z) for name, x, z in (
        ('l1u1', -1, -1), ('u1', 0, -1), ('r1u1', 1, -1), ('l1', -1, 0), ('r1', 1, 0),
        ('l1d1', -1, 1), ('d1', 0, 1), ('r1d1', 1, 1))]
TILE = 1024.0
REACH, FAR_REACH = 60.0, 110.0
# Degrees a soldier turns in a tick for one unit of the mouse.
LOOK = 5.0
JUMP, SPRINT, CROUCH, PRONE = 1, 2, 4, 8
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


def height_at(maps, x, z):
    """The ground's height, close enough to start a scene on; nought outside the nine maps."""
    east, north = math.floor(x / TILE + 0.5), math.floor(z / TILE + 0.5)
    if (east, north) not in maps:
        return 0.0
    heights, size, step, rise = maps[east, north]
    gx, gz = (x - east * TILE) / step + size // 2, (z - north * TILE) / step + size // 2
    ix, iz = int(gx), int(gz)
    fx, fz = gx - ix, gz - iz
    h = lambda i, j: min(heights[min(i, size - 1) + min(j, size - 1) * size], 0xFF00) * rise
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


def pressing(rnd, left):
    runs = []
    while left > 0:
        keys = rnd.choice([0, 0, 0, SPRINT, SPRINT, JUMP, JUMP | SPRINT, CROUCH, PRONE, JUMP | CROUCH])
        ticks = min(left, rnd.randint(1, 6) if keys & (JUMP | PRONE) else rnd.randint(2, 60))
        left -= ticks
        runs.append((ticks, rnd.choice([1, 1, 1, 1, 0.5, -1, 0]), rnd.choice([0, 0, 0, 1, -1, 0.4]),
                     rnd.choice([0, 0, 0, 0.7, -0.7, 2.5]), rnd.choice([0, 0, 0.2, -0.2]), keys))
    return runs


def random_walk(rnd, number, solids, maps):
    x, z, floor = rnd.uniform(-INSIDE, INSIDE), rnd.uniform(-INSIDE, INSIDE), 0.0
    if rnd.random() < 0.85:
        _, at, _ = rnd.choice(solids)
        x, z, floor = at[0] + rnd.uniform(-8, 8), at[2] + rnd.uniform(-8, 8), at[1]
    x, z = max(-INSIDE, min(INSIDE, x)), max(-INSIDE, min(INSIDE, z))
    # Every fifth walk crosses a seam between two height maps, every twentieth the outer edge of all nine.
    if number % 5 == 0:
        seam = 1.5 * TILE if number % 20 == 0 else 0.5 * TILE
        x, z, floor = rnd.choice([seam, -seam]) + rnd.uniform(-6, 6), rnd.uniform(-700, 700), 0.0
        if rnd.random() < 0.5:
            x, z = z, x
    # Some walks begin with a fall of up to eight metres.
    feet = max(height_at(maps, x, z), floor) + rnd.choice([0, 0, 1, 3, 8]) * rnd.random()
    return x, z, feet, rnd.uniform(-180, 180), pressing(rnd, 600)


def fall(rnd, solids, maps):
    _, at, _ = rnd.choice(solids)
    x, z = at[0] + rnd.uniform(-6, 6), at[2] + rnd.uniform(-6, 6)
    feet = max(height_at(maps, x, z), at[1]) + rnd.uniform(12, 90)
    return x, z, feet, rnd.uniform(-180, 180), pressing(rnd, 400)


def followed(maps, x, z, turn, away, speed, ticks):
    """Places as the network sends them: two seconds towards (x, z) and past it, two seconds back."""
    lines = []
    for tick in range(ticks):
        back, second = tick // 60 % 2, tick % 60 / 30.0
        along = away - speed * (2.0 - second if back else second)
        px, pz = x + math.sin(turn) * along, z + math.cos(turn) * along
        way = speed if back else -speed
        lines.append('track %r %.6f %r %r 0 %r' % (px, height_at(maps, px, pz) + 1.02, pz,
                                                  math.sin(turn) * way, math.cos(turn) * way))
    return lines


def meeting(rnd, solids, maps, ghost):
    """The player's scene and the other soldier's lines, whose paths cross after a second or two."""
    _, at, _ = rnd.choice(solids)
    x, z, yaw = at[0] + rnd.uniform(-12, 12), at[2] + rnd.uniform(-12, 12), rnd.uniform(-180, 180)
    away, turn = rnd.uniform(1.0, 7.0), math.radians(yaw)
    x2 = x + math.sin(turn) * away + rnd.uniform(-0.3, 0.3)
    z2 = z + math.cos(turn) * away + rnd.uniform(-0.3, 0.3)
    lines = ['other %r %.6f %r %r' % (x2, height_at(maps, x2, z2) + 1.02, z2, yaw + 180)]
    runs = [(rnd.randint(60, 150), 1, 0, 0, 0, rnd.choice([0, SPRINT, CROUCH]))] + pressing(rnd, 300)
    if ghost:
        lines += followed(maps, x, z, turn, away, rnd.choice([0.0, 1.5, 3.9, 7.0]), sum(r[0] for r in runs))
    else:
        lines += ['run %d %g %g %g %g %d' % r
                  for r in [(rnd.randint(60, 150), 1, 0, 0, 0, rnd.choice([0, SPRINT]))] + pressing(rnd, 400)]
    return (x, z, height_at(maps, x, z), yaw, runs), lines


def crowd(rnd, solids, maps):
    """The player's scene and four other soldiers' lines: three close by, of whom one follows, and one far away."""
    _, at, _ = rnd.choice(solids)
    x, z, yaw = at[0] + rnd.uniform(-12, 12), at[2] + rnd.uniform(-12, 12), rnd.uniform(-180, 180)
    runs, lines = [(rnd.randint(30, 90), 1, 0, 0, 0, 0)] + pressing(rnd, 300), []
    for number in range(4):
        turn, away = rnd.uniform(-math.pi, math.pi), rnd.uniform(50, 75) if number == 3 else rnd.uniform(0.8, 4)
        x2, z2 = x + math.sin(turn) * away, z + math.cos(turn) * away
        lines.append('other %r %.6f %r %r' % (x2, height_at(maps, x2, z2) + 1.02, z2, math.degrees(turn) + 180))
        if number == 1:
            lines += followed(maps, x, z, turn, away, rnd.choice([1.5, 3.9]), sum(r[0] for r in runs))
        else:
            lines += ['run %d %g %g %g %g %d' % r for r in [(rnd.randint(30, 90), 1, 0, 0, 0, 0)] + pressing(rnd, 400)]
    return (x, z, height_at(maps, x, z), yaw, runs), lines


class Ladder:
    def __init__(self, placed):
        self.template, self.at, self.turn = placed
        self.length = float(re.search(r'_(\d+(_\d+)?)m', self.template).group(1).replace('_', '.'))
        self.whole = min(int(self.length / 0.045) + 90, 760)

    def beside(self, away, aside, up=0.0):
        """A place so far behind the ladder, to its side and above its middle."""
        east, north = math.sin(math.radians(self.turn[0])), math.cos(math.radians(self.turn[0]))
        return (self.at[0] + east * away + north * aside, self.at[1] + up, self.at[2] + north * away - east * aside)

    def foot(self, maps):
        return max(height_at(maps, self.at[0], self.at[2]), self.at[1] - self.length / 2)


def looking(degrees, aside=0.0):
    return (12, 0, 0, aside / 12 / LOOK, degrees / 12 / LOOK, 0)


def climb(rnd, number, ladders, maps):
    """A walk to a ladder, from its foot or its top, and a climb; every fifth ladder leans."""
    ladder = Ladder(ladders[(number - 1) % len(ladders)])
    if number % 5 == 0:
        ladder.turn = (ladder.turn[0], rnd.uniform(-12, 12), rnd.uniform(-8, 8))
    whole = ladder.whole
    if number % 3:
        away, aside, feet = -rnd.uniform(0.7, 1.4), rnd.uniform(-0.1, 0.1), ladder.foot(maps)
        yaw, runs = ladder.turn[0] + rnd.uniform(-20, 20), [looking(-rnd.uniform(5, 50))]
    else:
        away, aside, feet = rnd.uniform(0.9, 1.6), rnd.uniform(-0.2, 0.2), ladder.at[1] + ladder.length / 2 + 0.3
        yaw, runs = ladder.turn[0] + 180 + rnd.uniform(-25, 25), [looking(rnd.uniform(40, 80))]
    side = rnd.choice([0, 0, 1, -1])
    runs += [
        [(whole, 1, 0, 0, 0, 0)],
        [(whole // 2, 1, 0, 0, 0, 0), (whole, -1, 0, 0, 0, 0)],
        [(whole // 2, 1, 0, 0, 0, 0), (30, 0, side, rnd.uniform(-1, 1), 0, 0), looking(90),
         (whole, 1, 0, 0, 0, SPRINT)],
        [(whole // 3, 1, 0, 0, 0, 0), (3, 0, side, 0.4, 0, JUMP), (whole // 3, 1, 0, 0, 0, 0)],
        [(whole // 2, 1, side, rnd.uniform(-1, 1), 0.05, 0), looking(-40), (whole // 2, 0.6, 0, 0, 0, SPRINT)],
    ][number % 5]
    x, _, z = ladder.beside(away, aside)
    return (x, z, feet, yaw, runs + pressing(rnd, 120)), [(ladder.template, ladder.at, ladder.turn)]


def corner(rnd, number, ladders, maps):
    """A climb where something is in the way. What stands in the way is a second ladder that cannot be climbed."""
    ladder = Ladder(ladders[(number - 1) % len(ladders)])
    away, feet, yaw = -rnd.uniform(0.7, 1.0), ladder.foot(maps), ladder.turn[0] + rnd.uniform(-10, 10)
    up, climbing, in_the_way = looking(-20), (ladder.whole, 1, 0, 0, 0, 0), []
    if number % 5 in (0, 1):
        # From the top: without looking down enough, or with no room in front of the ladder.
        away, feet, yaw = rnd.uniform(0.9, 1.4), ladder.at[1] + ladder.length / 2 + 0.3, yaw + 180
        runs = [looking(rnd.uniform(-10, 34) if number % 5 == 0 else 60), climbing]
        if number % 5 == 1:
            in_the_way = [ladder.beside(-0.75, 0, ladder.length / 2)]
    elif number % 5 == 2:
        # No room at the top, nor beside the upper half when jumping off.
        runs = [up, climbing, (3, 0, 0, 0, 0, JUMP), looking(80), climbing]
        in_the_way = [ladder.beside(0.75, 0, ladder.length), ladder.beside(-0.75, 0, ladder.length / 2 + 1)]
    elif number % 5 == 3:
        # The body still turns after the eyes when the soldier gets on; then quick looks down and up again.
        aside, away = rnd.choice([-1, 1]) * rnd.uniform(25, 38), away * 0.8
        yaw -= aside
        runs = [looking(-20, aside), (60, 1, 0, 0, 0, 0), (40, 1, 0, 0, 2.1, 0), (10, 1, 0, 0, -2.1, 0), climbing]
    else:
        # A leaning ladder: a run-up, a jump onto it, off again at once, and a sprint until out of breath.
        ladder.turn = (ladder.turn[0], rnd.uniform(-12, 12), rnd.uniform(-8, 8))
        away, yaw = -rnd.uniform(4, 5.5), ladder.turn[0]
        runs = [up, (24, 1, 0, 0, 0, SPRINT), (2, 1, 0, 0, 0, JUMP), (14, 1, 0, 0, 0, 0), (2, 0, 0, 0, 0, JUMP)]
        runs += [(4, 0, 0, 180 / 4 / LOOK, 0, 0), (760, 1, 0, 0, 0, SPRINT)]
    x, _, z = ladder.beside(away, rnd.uniform(-0.1, 0.1))
    near = [(ladder.template, ladder.at, ladder.turn)] + [(ladder.template, p, ladder.turn, 'solid') for p in in_the_way]
    return (x, z, feet, yaw, runs + pressing(rnd, 60)), near


def main(data, out, walks='0', falls='0', meetings='0', crowds='0', climbs='0', corners='0'):
    game = Game(data)
    os.makedirs(os.path.join(out, 'meshes'), exist_ok=True)
    maps, ground = {}, []
    for file, surfaces, size, step, rise, bits, east, north in MAPS:
        raw = game.level.read(file + '.raw')
        maps[east, north] = (struct.unpack('<%d%s' % (size * size, 'H' if bits == 16 else 'B'), raw), size, step, rise)
        paths = [os.path.join(out, file + '.raw'), '-']
        with open(paths[0], 'wb') as f:
            f.write(raw)
        if surfaces:
            paths[1] = os.path.join(out, surfaces + '.mat')
            with open(paths[1], 'wb') as f:
                f.write(game.level.read(surfaces + '.mat'))
        ground.append('field %s %s %d %r %r %d %d %d' % (*paths, size, step, rise, bits, east, north))
    materials = game.materials()
    placed = [p for p in game.placed() if game.templates[p[0]]['mesh']]
    is_ladder = lambda p: game.templates[p[0]]['kind'] == 'ladder'
    ladders, solids = [p for p in placed if is_ladder(p)], [p for p in placed if not is_ladder(p)]
    scenes = {name: (scene, REACH, [], solids) for name, scene in SCENES.items()}
    rnd = random.Random(1)
    for i in range(1, int(walks) + 1):
        scenes['random%03d' % i] = (random_walk(rnd, i, solids, maps), FAR_REACH, [], solids)
    rnd = random.Random(2)
    for i in range(1, int(falls) + 1):
        scenes['fall%02d' % i] = (fall(rnd, solids, maps), FAR_REACH, ['armed'], solids)
    rnd = random.Random(3)
    for i in range(1, int(meetings) + 1):
        scene, lines = meeting(rnd, solids, maps, i % 2 == 0)
        scenes['meeting%02d' % i] = (scene, FAR_REACH, lines, solids)
    rnd = random.Random(5)
    for i in range(1, int(crowds) + 1):
        scene, lines = crowd(rnd, solids, maps)
        scenes['crowd%02d' % i] = (scene, FAR_REACH, lines, solids)
    for name, make, count, seed in (('ladder', climb, climbs, 4), ('corner', corner, corners, 6)):
        rnd = random.Random(seed)
        for i in range(1, int(count) + 1):
            scene, mine = make(rnd, i, ladders, maps)
            near = [mine[0] if p[:2] == mine[0][:2] else p for p in placed] + mine[1:]
            scenes['%s%02d' % (name, i)] = (scene, REACH, [], near)
    for name, ((x, z, feet, yaw, runs), reach, more, things) in scenes.items():
        lines = ground + ['water %r' % SEA]
        for number, m in sorted(materials.items()):
            lines.append('material %d %r %r %r %d'
                         % (number, m['friction'], m['elasticity'], m['resistance'], m['barbed']))
        # The heights of a soldier's eyes standing, crouched, prone and swimming, from the soldier template.
        lines += ['eye 0 0.47', 'eye 1 -0.05', 'eye 2 -0.63', 'eye 3 0.3']
        meshes, near = {}, []
        for template, at, turn, *solid in things:
            t = game.templates[template]
            if math.hypot(at[0] - x, at[2] - z) > reach:
                continue
            if t['mesh'] not in meshes:
                path = game.unpack_mesh(t['mesh'], os.path.join(out, 'meshes'))
                surfaces = [t['materials'].get(i, 0) for i in range(max(t['materials'], default=-1) + 1)]
                meshes[t['mesh']] = len(meshes)
                lines.append(' '.join(['mesh', path] + [str(s) for s in surfaces]))
            near.append('solid %d %d %s' % (meshes[t['mesh']], t['kind'] == 'ladder' and not solid,
                                            ' '.join('%.9g' % v for v in matrix(at, turn))))
        y = (height_at(maps, x, z) if feet is None else feet) + 1.02
        lines += near + ['start %r %.6f %r %r' % (x, y, z, yaw)]
        lines += ['run %d %g %g %g %g %d' % r for r in runs] + more
        with open(os.path.join(out, name + '.scene'), 'w') as f:
            f.write('\n'.join(lines) + '\n')
        if name in SCENES:
            print('%s: %d objects, %d meshes, %d ticks' % (name, len(near), len(meshes), sum(r[0] for r in runs)))


if __name__ == '__main__':
    main(*sys.argv[1:9])
