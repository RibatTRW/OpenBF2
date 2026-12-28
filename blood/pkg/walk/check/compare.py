"""Compares two printed walks of one scene and states the largest difference between them.

usage: compare.py <name> <engine path> <Blood path> [largest distance allowed in metres]
Each line is: tick x y z vx vy vz facing pose on_ground. The engine path may leave ticks out; those it
has are compared. Without a distance every number has to be the same. Ends with status 3 when the walks
differ by more than allowed, or in pose, ground contact or the last tick; a crash ends with Python's 1.
"""
import math, struct, sys


def read(path):
    single = lambda s: struct.unpack('<f', struct.pack('<f', float(s)))[0]
    with open(path) as f:
        rows = [line.split() for line in f if line.strip()]
    return {int(r[0]): ([single(v) for v in r[1:8]], r[8], r[9]) for r in rows}


def compare(name, engine, blood, allowed=None):
    a, b = read(engine), read(blood)
    if not a or not b or max(a) != max(b) or not a.keys() <= b.keys():
        print('%s: the engine path ends at tick %d, the Blood path at %d'
              % (name, max(a, default=0), max(b, default=0)))
        return False
    worst = {'place': (0.0, 0), 'speed': (0.0, 0), 'facing': (0.0, 0)}
    first, states = None, []
    for tick in sorted(a):
        (p, pose, on), (q, pose2, on2) = a[tick], b[tick]
        for what, d in (('place', math.dist(p[:3], q[:3])), ('speed', math.dist(p[3:6], q[3:6])),
                        ('facing', abs(p[6] - q[6]))):
            d = math.inf if math.isnan(d) else d
            if d > worst[what][0]:
                worst[what] = (d, tick)
        if first is None and p != q:
            first = tick
        if (pose, on) != (pose2, on2):
            states.append(tick)
    walked = sum(math.dist(b[t][0][:3], b[t - 1][0][:3]) for t in b if t - 1 in b)
    print('%-7s %4d of %d ticks compared, %6.2f m walked: largest difference %.6g m (tick %d), %.6g m/s, '
          '%.6g degrees; pose or ground contact differs on %d; %s'
          % (name, len(a), max(b), walked, *worst['place'], worst['speed'][0], worst['facing'][0], len(states),
             'every number the same' if first is None else 'first differs at tick %d' % first))
    return not states and (first is None or allowed is not None and worst['place'][0] <= allowed)


if __name__ == '__main__':
    ok = compare(*sys.argv[1:4], *(float(v) for v in sys.argv[4:5]))
    sys.exit(0 if ok else 3)
