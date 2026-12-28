"""Compares two printed walks of one scene and states the largest difference between them.

usage: compare.py <name> <engine path> <Blood path> [largest distance allowed in metres]
Each line is a tick, then for every soldier: x y z vx vy vz facing pose on_ground. The engine path may leave
ticks out; those it has are compared. Without a distance every number has to be the same. Ends with status 3
when the walks differ by more than allowed, or in pose, ground contact, the last tick or the number of
soldiers; a crash ends with Python's 1.
"""
import math, struct, sys

EACH = 9


def read(path):
    single = lambda s: struct.unpack('<f', struct.pack('<f', float(s)))[0]
    with open(path) as f:
        rows = [line.split() for line in f if line.strip()]
    for r in rows:
        if len(r) < 1 + EACH or (len(r) - 1) % EACH:
            raise SystemExit('%s: tick %s has %d numbers' % (path, r[0], len(r) - 1))
    return {int(r[0]): [([single(v) for v in r[i:i + 7]], r[i + 7], r[i + 8])
                        for i in range(1, len(r), EACH)] for r in rows}


def compare(name, engine, blood, allowed=None):
    a, b = read(engine), read(blood)
    if not a or not b or max(a) != max(b) or not a.keys() <= b.keys():
        print('%s: the engine path ends at tick %d, the Blood path at %d'
              % (name, max(a, default=0), max(b, default=0)))
        return False
    worst = {'place': (0.0, 0), 'speed': (0.0, 0), 'facing': (0.0, 0)}
    first, states = None, []
    for tick in sorted(a):
        if len(a[tick]) != len(b[tick]):
            print('%s: tick %d has %d soldiers in the engine and %d in Blood'
                  % (name, tick, len(a[tick]), len(b[tick])))
            return False
        for (p, pose, on), (q, pose2, on2) in zip(a[tick], b[tick]):
            for what, d in (('place', math.dist(p[:3], q[:3])), ('speed', math.dist(p[3:6], q[3:6])),
                            ('facing', abs(p[6] - q[6]))):
                d = math.inf if math.isnan(d) else d
                if d > worst[what][0]:
                    worst[what] = (d, tick)
            if first is None and p != q:
                first = tick
            if (pose, on) != (pose2, on2) and tick not in states:
                states.append(tick)
    walked = sum(math.dist(b[t][0][0][:3], b[t - 1][0][0][:3]) for t in b if t - 1 in b)
    print('%-9s %4d of %d ticks compared, %6.2f m walked: largest difference %.6g m (tick %d), %.6g m/s, '
          '%.6g degrees; pose or ground contact differs on %d; %s'
          % (name, len(a), max(b), walked, *worst['place'], worst['speed'][0], worst['facing'][0], len(states),
             'every number the same' if first is None else 'first differs at tick %d' % first))
    return not states and (first is None or allowed is not None and worst['place'][0] <= allowed)


if __name__ == '__main__':
    ok = compare(*sys.argv[1:4], *(float(v) for v in sys.argv[4:5]))
    sys.exit(0 if ok else 3)
